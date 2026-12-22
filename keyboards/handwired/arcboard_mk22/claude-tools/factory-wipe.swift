// factory-wipe.swift: tests the factory wipe (5.43.0, storage_wipe.c, bootloader.md step 3) on one board, both
// halves by default. It reads the usb half's settings, sends _FIRMWARE FW_FACTORY_WIPE (0x0A, key WIPE), waits for the
// half to come back, checks INFO's wipe flags for both halves, reads the settings again and prints which schema fields
// changed.
//
// It wipes only the board named with --serial (always needed with --yes or --touch), and never the board the host is
// using (usb-devices.json's active or chosen board, normally the daily one) unless --live-board is given as well.
//
//   swift claude-tools/factory-wipe.swift --schema            list the settings schema (index, name, offset, size)
//   swift claude-tools/factory-wipe.swift --yes               wipe the usb half, then compare
//   swift claude-tools/factory-wipe.swift --touch NAME --yes  first flip the low bit of field NAME's first byte and
//                                                             reboot, so the test shows a changed setting going back
//   swift claude-tools/factory-wipe.swift --touch NAME        only the touch: write, reboot, check it stuck
//   swift claude-tools/factory-wipe.swift --list              every mk22 plugged in: usb serial, side, version
//   --serial SERIAL                                           the board (its usb serial, or a prefix of 4 or more)
//   --this-half                                               wipe only the usb half (the split cable out)
//   --live-board                                              allow the board the host is using
//
// The settings bytes before the wipe are saved to a temp file (printed), for putting back by hand if wanted. The
// host's files and the boot count are keyboard-files.swift info's (run it before and after).
//
// exit codes: 0 done (and, with --yes, the wipe flags set and the touched field changed back), 1 bad arguments or a
// board this won't wipe,
// 2 keyboard not found or a send failed, 3 no reply or the half didn't come back in 20 s, 4 the keyboard refused or
// reported a failed wipe, 5 the wipe flag is set but a check after it failed

import Foundation
import IOKit.hid

let vendorID = 0xFEED // keyboard.json
let productID = 0xF022
let typeFirmware: UInt8 = 0x11
let fwInfo: UInt8 = 0x01, fwSchema: UInt8 = 0x02, fwRead: UInt8 = 0x03, fwWrite: UInt8 = 0x04, fwReboot: UInt8 = 0x05
let fwWipe: UInt8 = 0x0A
let readMax = 22

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

var listSchema = false, confirmed = false
var touchName: String?
var serialWanted: String?
var listBoards = false
var thisHalfOnly = false, liveBoardOK = false
var args = Array(CommandLine.arguments.dropFirst())
while !args.isEmpty {
    let a = args.removeFirst()
    switch a {
    case "--schema": listSchema = true
    case "--yes": confirmed = true
    case "--list": listBoards = true
    case "--this-half": thisHalfOnly = true
    case "--live-board": liveBoardOK = true
    case "--serial":
        guard !args.isEmpty else { fail("--serial needs a usb serial (see --list)", 1) }
        serialWanted = args.removeFirst().uppercased()
    case "--touch":
        guard !args.isEmpty else { fail("--touch needs a field name (see --schema)", 1) }
        touchName = args.removeFirst()
    default: fail("usage: swift claude-tools/factory-wipe.swift [--list] [--serial SERIAL] [--schema] [--touch NAME] [--yes] [--this-half] [--live-board]", 1)
    }
}
if !listSchema && !confirmed && touchName == nil && !listBoards {
    fail("nothing to do: --yes wipes a board's settings and files (see the header)", 1)
}
if (confirmed || touchName != nil) && (serialWanted?.count ?? 0) < 4 {
    fail("--yes and --touch change a board: name it with --serial (4 or more characters; --list shows them)", 1)
}

// the serials the host is using or was told to use, from usb-devices.json next to its config; nil if it can't be read
func hostBoards() -> [String]? {
    let url = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Documents/qmk-hid-host/usb-devices.json")
    guard let data = try? Data(contentsOf: url),
          let json = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
          let entries = json["entries"] as? [[String: Any]] else { return nil }
    return entries.flatMap { e in [e["active"], e["wanted"]].compactMap { ($0 as? String)?.uppercased() } }
}

// MARK: device (reopened after each reset)

let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerSetDeviceMatching(manager, [
    kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
    kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
] as CFDictionary)
IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerScheduleWithRunLoop(manager, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)

var device: IOHIDDevice?
var replies: [[UInt8]] = []
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)

func serial(_ d: IOHIDDevice) -> String {
    (IOHIDDeviceGetProperty(d, kIOHIDSerialNumberKey as CFString) as? String ?? "").uppercased()
}

func boards() -> [IOHIDDevice] {
    ((IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>) ?? []).sorted { serial($0) < serial($1) }
}

// opens the wanted board: the one matching --serial, or the only one plugged in
func attach(_ d: IOHIDDevice? = nil) -> Bool {
    let all = boards()
    let pick: IOHIDDevice?
    if let d = d {
        pick = d
    } else if let want = serialWanted {
        pick = all.first { serial($0).hasPrefix(want) }
    } else {
        pick = all.count == 1 ? all.first : nil
    }
    guard let d = pick else { return false }
    guard IOHIDDeviceOpen(d, IOOptionBits(kIOHIDOptionsTypeNone)) == kIOReturnSuccess else { return false }
    IOHIDDeviceRegisterInputReportCallback(d, reportBuffer, 64, { _, _, _, _, _, report, length in
        let data = Array(UnsafeBufferPointer(start: report, count: length))
        if data.count >= 32, data[2] == typeFirmware { replies.append(data) }
    }, nil)
    IOHIDDeviceScheduleWithRunLoop(d, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)
    device = d
    replies.removeAll()
    return true
}

var nextID: UInt16 = UInt16(truncatingIfNeeded: Int(Date().timeIntervalSince1970 * 10))

// sends a _FIRMWARE request and waits for its reply (matched by request and id); nil on no reply or a failed send
func request(_ type: UInt8, _ payload: [UInt8], timeout: TimeInterval = 1.0) -> [UInt8]? {
    guard let device = device else { return nil }
    nextID &+= 1
    let id = nextID
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = 0xBA; p[1] = 0xCE // qmk-hid-host's source id
    p[2] = typeFirmware; p[3] = type
    p[4] = UInt8(id >> 8); p[5] = UInt8(id & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    guard IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count) == kIOReturnSuccess else { return nil }
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if let i = replies.firstIndex(where: { $0[3] == type && (UInt16($0[4]) << 8 | UInt16($0[5])) == id }) {
            return replies.remove(at: i)
        }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
    }
    return nil
}

func u16(_ r: [UInt8], _ i: Int) -> Int { Int(r[i]) << 8 | Int(r[i + 1]) }
func u32(_ r: [UInt8], _ i: Int) -> UInt32 { UInt32(r[i]) << 24 | UInt32(r[i + 1]) << 16 | UInt32(r[i + 2]) << 8 | UInt32(r[i + 3]) }

struct Info { let flags: UInt8; let version: String; let side: String; let settingsSize: Int; let schemaCount: Int }

func info() -> Info? {
    guard let r = request(fwInfo, [0]), r[7] & 0x01 != 0 else { return nil }
    return Info(flags: r[7], version: "\(r[8]).\(r[9]).\(r[10])", side: r[7] & 0x08 != 0 ? "left" : "right",
                settingsSize: u16(r, 29), schemaCount: Int(r[31]))
}

func describe(_ i: Info) -> String {
    var s = "\(i.side)\(i.flags & 0x04 != 0 ? " (master)" : ""), v\(i.version), \(i.settingsSize) settings bytes"
    if i.flags & 0x20 != 0 { s += ", WIPED this boot" }
    if i.flags & 0x40 != 0 { s += ", WIPE FAILED" }
    return s
}

struct Field { let name: String; let offset: Int; let size: Int; let block: Int; let format: UInt32 }

func schema(_ count: Int) -> [Field] {
    (0..<count).compactMap { i in
        guard let r = request(fwSchema, [UInt8(i)]) else { return nil }
        let nameBytes = r[16..<32].prefix { $0 != 0 }
        return Field(name: String(decoding: nameBytes, as: UTF8.self), offset: u16(r, 8), size: Int(r[10]),
                     block: Int(r[11]), format: u32(r, 12))
    }
}

func readSettings(_ size: Int) -> [UInt8]? {
    var out: [UInt8] = []
    var offset = 0
    while offset < size {
        let n = min(readMax, size - offset)
        guard let r = request(fwRead, [UInt8(offset >> 8), UInt8(offset & 0xFF), UInt8(n)]), r[9] == 0 else { return nil }
        out += r[10..<(10 + n)]
        offset += n
    }
    return out
}

// waits for the half to drop off usb and come back answering INFO
func waitForReturn(_ what: String) -> Info {
    print("waiting for the half to come back (\(what))...")
    let start = Date()
    device = nil
    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 1.5, false) // the reset, and macOS dropping the old device
    while Date().timeIntervalSince(start) < 20 {
        if device == nil { _ = attach() }
        if device != nil, let i = info() {
            print(String(format: "back after %.1f s: %@", Date().timeIntervalSince(start), describe(i)))
            return i
        }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.5, false)
    }
    fail("the half didn't come back within 20 s", 3)
}

func reboot() -> Info {
    guard let r = request(fwReboot, Array("RBOT".utf8)) else { fail("no reply to the reboot", 3) }
    guard r[6] == 0 else { fail("the keyboard refused the reboot: status \(r[6])", 4) }
    return waitForReturn("reboot")
}

// MARK: run

if listBoards || (serialWanted == nil && boards().count > 1) {
    let all = boards()
    if all.isEmpty { fail("no mk22 plugged in", 2) }
    for d in all {
        device = nil
        let line = attach(d) ? (info().map(describe) ?? "no INFO reply") : "can't open"
        print("\(serial(d)): \(line)")
        if device != nil, let o = request(fwInfo, [1]) {
            let f = o[7]
            print(f & 0x01 == 0 ? "    other half: not heard from lately"
                  : "    other half: \(f & 0x08 != 0 ? "left" : "right"), v\(o[8]).\(o[9]).\(o[10])\(f & 0x20 != 0 ? ", WIPED this boot" : "")\(f & 0x10 != 0 ? ", the halves differ" : "")")
        }
    }
    if listBoards { exit(0) }
    fail("more than one mk22 is plugged in: pick one with --serial", 1)
}

if confirmed || touchName != nil {
    guard let want = serialWanted, let d = boards().first(where: { serial($0).hasPrefix(want) }) else {
        fail("no mk22 with serial \(serialWanted ?? "") is plugged in (--list)", 2)
    }
    if boards().filter({ serial($0).hasPrefix(want) }).count > 1 { fail("--serial \(want) matches more than one board", 1) }
    if !liveBoardOK {
        guard let live = hostBoards() else {
            fail("can't read usb-devices.json, so can't tell which board the host uses: --live-board to go ahead anyway", 1)
        }
        if live.contains(serial(d)) {
            fail("\(serial(d)) is the board the host is using (the live one): refusing; --live-board if that's really meant", 1)
        }
    }
}

guard attach() else { fail("keyboard not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid)", 2) }
guard var before = info() else { fail("no INFO reply: firmware older than 5.12.0, or not the keyboard", 3) }
print("this half: \(describe(before))")
let fields = schema(before.schemaCount)
guard fields.count == before.schemaCount else { fail("the schema didn't read completely", 3) }

if listSchema {
    for (i, f) in fields.enumerated() {
        let name = f.name.padding(toLength: max(16, f.name.count), withPad: " ", startingAt: 0)
        print(String(format: "%3d  ", i) + name + String(format: " offset %4d  size %3d  block %d  format %08x", f.offset, f.size, f.block, f.format))
    }
    if !confirmed && touchName == nil { exit(0) }
}

var touched: Field?
var touchedValue: UInt8 = 0
if let name = touchName {
    guard let f = fields.first(where: { $0.name == name }) else { fail("no field \(name) (see --schema)", 1) }
    guard let cur = readSettings(before.settingsSize) else { fail("settings read failed", 3) }
    touchedValue = cur[f.offset] ^ 0x01
    print(String(format: "touch: %@ byte 0 at offset %d, 0x%02x -> 0x%02x", f.name, f.offset, cur[f.offset], touchedValue))
    guard let r = request(fwWrite, [UInt8(f.offset >> 8), UInt8(f.offset & 0xFF), 1] + Array("SETW".utf8) + [touchedValue]) else { fail("no reply to the write", 3) }
    guard r[9] == 0 else { fail("the keyboard refused the write: status \(r[9])", 4) }
    before = reboot()
    guard let after = readSettings(before.settingsSize), after[f.offset] == touchedValue else { fail("the touched byte didn't survive the reboot", 5) }
    print("touch: kept over the reboot")
    touched = f
}
if !confirmed { exit(0) }

guard let settingsBefore = readSettings(before.settingsSize) else { fail("settings read failed", 3) }
let backup = FileManager.default.temporaryDirectory.appendingPathComponent("factory-wipe-\(Int(Date().timeIntervalSince1970)).bin")
try? Data(settingsBefore).write(to: backup)
print("settings before the wipe saved to \(backup.path)")

print(thisHalfOnly ? "sending the factory wipe, this half only..." : "sending the factory wipe, both halves...")
guard let r = request(fwWipe, Array("WIPE".utf8) + [thisHalfOnly ? 1 : 0], timeout: 2.0) else { fail("no reply: firmware older than 5.42.0?", 3) }
let wipeStatuses = [2: "bad key", 3: "not built in", 4: "the other half didn't answer (split cable out? --this-half wipes this one alone)",
                    5: "the other half answered but won't wipe: it needs 5.43.0"]
guard r[6] == 0 else { fail("the keyboard refused the wipe, nothing wiped: \(wipeStatuses[Int(r[6])] ?? "status \(r[6])")", 4) }
let after = waitForReturn("wipe")
if after.flags & 0x40 != 0 { fail("the keyboard reports the wipe failed", 4) }
guard after.flags & 0x20 != 0 else { fail("back, but INFO doesn't say it wiped this boot", 5) }
if !thisHalfOnly {
    // the master knows the other half once a sync has come through since both booted
    var otherFlags: UInt8?
    let start = Date()
    while Date().timeIntervalSince(start) < 15 {
        if let o = request(fwInfo, [1]), o[7] & 0x01 != 0 { otherFlags = o[7]; break }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.5, false)
    }
    guard let f = otherFlags else { fail("the other half didn't come back within 15 s", 3) }
    if f & 0x40 != 0 { fail("the other half reports its wipe failed", 4) }
    guard f & 0x20 != 0 else { fail("the other half is back, but doesn't say it wiped this boot", 5) }
    print(String(format: "other half back and wiped (after %.1f s)", Date().timeIntervalSince(start)))
}
guard let settingsAfter = readSettings(after.settingsSize) else { fail("settings read after the wipe failed", 3) }

var changed: [String] = []
for f in fields where f.offset + f.size <= min(settingsBefore.count, settingsAfter.count) {
    let a = settingsBefore[f.offset..<(f.offset + f.size)], b = settingsAfter[f.offset..<(f.offset + f.size)]
    if a != b { changed.append("\(f.name): \(a.map { String(format: "%02x", $0) }.joined()) -> \(b.map { String(format: "%02x", $0) }.joined())") }
}
print("fields changed by the wipe: \(changed.count) of \(fields.count)")
for c in changed { print("  \(c)") }
if let f = touched {
    if settingsAfter[f.offset] == touchedValue { fail("the touched field \(f.name) still has its touched value", 5) }
    print("touched field \(f.name) is back to 0x\(String(format: "%02x", settingsAfter[f.offset]))")
}
exit(0)
