// flash-other.swift: flashes the other half over the split link, without moving the cable (5.14.0, rom_link.c,
// build-and-flash.md "Flashing the other half over the split link"). The half with usb must run 5.14.0 or later; the
// other half 5.13.0 or later (it's sent to its rom bootloader the way the probe does it), or already sitting in its rom
// bootloader after a failed try.
//
//   swift claude-tools/flash-other.swift UF2       stage UF2 on the usb half, flash the other half, check it
//   swift claude-tools/flash-other.swift --latest  the same with the newest build in the firmware archive
//   swift claude-tools/flash-other.swift --staged  flash what's already staged (after a failed try)
//   --dry-run                                      only read the image and print it, touching nothing
//   KEYBOARD_SERIAL=<usb serial or prefix>         which board, needed with more than one mk22 plugged in
//
// 1. reads the .uf2 (stm32f4 family, contiguous from 0x08010000) and its build's sidecar .json beside it (the image's
//    true length and crc: the .uf2 pads to 256-byte blocks), and stages it on the usb half's spi flash as
//    fw-other.bin (a 16-byte header, then the bytes) with keyboard-files.swift put (the fins show the upload)
// 2. asks the usb half to flash it (_FIRMWARE FW_FLASH_OTHER) and prints its progress. That half's keys stop and its
//    display shows DO NOT UNPLUG THE CABLE until it's done (~45 s)
// 3. waits for the other half to rejoin and checks it runs the image (its crc), then deletes fw-other.bin
//
// If it fails after the erase, the other half is left in its rom bootloader with no firmware: run it again (--staged),
// don't unplug. Unplugged, that half wakes in tinyuf2 and needs its own usb cable and drive.
//
// exit codes: 0 flashed and the other half runs the image, 1 bad arguments or image, 2 keyboard not found, a send or
// the upload failed, 3 no reply or progress stopped, 4 the flash failed (it says at which step), 5 the other half
// didn't come back on the image within 30 s

import Foundation
import IOKit.hid

setvbuf(stdout, nil, _IOLBF, 0) // line by line, so the output stays in order with keyboard-files.swift's

let vendorID = 0xFEED // keyboard.json
let productID = 0xF022
let typeFirmware: UInt8 = 0x11
let fwInfo: UInt8 = 0x01
let fwFlashOther: UInt8 = 0x08
let appBase: UInt32 = 0x08010000
let appEnd: UInt32 = 0x08080000
let stm32f4Family: UInt32 = 0x57755A57
let stagedName = "fw-other.bin"
let here = URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()
let filesTool = here.appendingPathComponent("keyboard-files.swift").path

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

func crc32(_ bytes: [UInt8]) -> UInt32 {
    var crc: UInt32 = 0xFFFF_FFFF
    for b in bytes {
        crc ^= UInt32(b)
        for _ in 0..<8 { crc = crc & 1 != 0 ? (crc >> 1) ^ 0xEDB8_8320 : crc >> 1 }
    }
    return crc ^ 0xFFFF_FFFF
}

func le32(_ d: [UInt8], _ i: Int) -> UInt32 { UInt32(d[i]) | UInt32(d[i + 1]) << 8 | UInt32(d[i + 2]) << 16 | UInt32(d[i + 3]) << 24 }
func be32(_ v: UInt32) -> [UInt8] { [UInt8(v >> 24), UInt8(v >> 16 & 0xFF), UInt8(v >> 8 & 0xFF), UInt8(v & 0xFF)] }
func u16(_ r: [UInt8], _ i: Int) -> Int { Int(r[i]) << 8 | Int(r[i + 1]) }
func u32(_ r: [UInt8], _ i: Int) -> UInt32 { UInt32(r[i]) << 24 | UInt32(r[i + 1]) << 16 | UInt32(r[i + 2]) << 8 | UInt32(r[i + 3]) }

// the image a .uf2 writes: its blocks' payloads, which must be contiguous from appBase
func readUF2(_ path: String) -> [UInt8] {
    guard let data = FileManager.default.contents(atPath: path) else { fail("can't read \(path)", 1) }
    let d = [UInt8](data)
    guard d.count % 512 == 0, d.count > 0 else { fail("\(path): not a .uf2 (size isn't a multiple of 512)", 1) }
    var image: [UInt8] = []
    for at in stride(from: 0, to: d.count, by: 512) {
        guard le32(d, at) == 0x0A32_4655, le32(d, at + 4) == 0x9E5D_5157, le32(d, at + 508) == 0x0AB1_6F30 else {
            fail("\(path): block \(at / 512) isn't a uf2 block", 1)
        }
        let flags = le32(d, at + 8), address = le32(d, at + 12), size = Int(le32(d, at + 16))
        if flags & 0x2000 != 0, le32(d, at + 28) != stm32f4Family { fail("\(path): not an stm32f4 image", 1) }
        guard address == appBase + UInt32(image.count), size <= 476 else {
            fail(String(format: "%@: block %d at 0x%08x, expected 0x%08x: not contiguous from 0x%08x", path, at / 512, address, appBase + UInt32(image.count), appBase), 1)
        }
        image += d[(at + 32)..<(at + 32 + size)]
    }
    guard appBase + UInt32(image.count) <= appEnd else { fail("\(path): \(image.count) bytes don't fit the app area", 1) }
    return image
}

func run(_ args: [String]) -> Int32 {
    let p = Process()
    p.executableURL = URL(fileURLWithPath: "/usr/bin/swift")
    p.arguments = [filesTool] + args
    do { try p.run() } catch { fail("can't run keyboard-files.swift: \(error)", 2) }
    p.waitUntilExit()
    return p.terminationStatus
}

// MARK: arguments

var uf2: String? = nil
var stagedOnly = false
var dryRun = false
for arg in CommandLine.arguments.dropFirst() {
    switch arg {
    case "--latest":
        let archive = ("~/git/keyboards/qmk_userspace/firmware-history" as NSString).expandingTildeInPath
        let builds = ((try? FileManager.default.contentsOfDirectory(atPath: archive)) ?? []).filter { $0.hasSuffix(".uf2") }.sorted()
        guard let newest = builds.last else { fail("no builds in \(archive)", 1) }
        uf2 = archive + "/" + newest
    case "--staged": stagedOnly = true
    case "--dry-run": dryRun = true
    default:
        if arg.hasPrefix("-") { fail("usage: swift claude-tools/flash-other.swift UF2 | --latest | --staged", 1) }
        uf2 = (arg as NSString).expandingTildeInPath
    }
}
guard stagedOnly != (uf2 != nil) else { fail("usage: swift claude-tools/flash-other.swift UF2 | --latest | --staged", 1) }

// with more than one mk22 plugged in, KEYBOARD_SERIAL (its usb serial, or a prefix) says which: the menu-bar app sets it
// to the board it's flashing, and keyboard-files.swift, which stages the image, reads it too (multiple-boards.md phase 3).
// checked before anything is staged, so nothing goes to the wrong board
let serialWanted = ProcessInfo.processInfo.environment["KEYBOARD_SERIAL"].map { $0.uppercased() }.flatMap { $0.isEmpty ? nil : $0 }
func serialOf(_ d: IOHIDDevice) -> String { ((IOHIDDeviceGetProperty(d, kIOHIDSerialNumberKey as CFString) as? String) ?? "").uppercased() }
if serialWanted == nil, !dryRun {
    let probe = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
    IOHIDManagerSetDeviceMatching(probe, [
        kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
        kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
    ] as CFDictionary)
    IOHIDManagerOpen(probe, IOOptionBits(kIOHIDOptionsTypeNone))
    let all = (IOHIDManagerCopyDevices(probe) as? Set<IOHIDDevice>) ?? []
    if all.count > 1 {
        fail("\(all.count) keyboards are plugged in: say which with KEYBOARD_SERIAL=<usb serial> (\(all.map(serialOf).sorted().joined(separator: ", ")))", 1)
    }
}

// MARK: staging

var expectedCRC: UInt32? = nil
if let path = uf2 {
    // the build's sidecar: the image's true length and crc, which the firmware's own crc covers
    let sidecar = (path as NSString).deletingPathExtension + ".json"
    guard let json = FileManager.default.contents(atPath: sidecar),
          let top = try? JSONSerialization.jsonObject(with: json) as? [String: Any], let built = top["image"] as? [String: Any],
          let length = built["length"] as? Int, let crcText = built["crc"] as? String, let sideCRC = UInt32(crcText.dropFirst(2), radix: 16)
    else { fail("no build sidecar with the image's length and crc at \(sidecar): give an archived build (firmware-history)", 1) }
    let padded = readUF2(path)
    guard length <= padded.count, padded[length...].allSatisfy({ $0 == 0xFF }) else {
        fail("\(path): the sidecar's length (\(length)) doesn't fit the .uf2 (\(padded.count) bytes, padded with 0xff)", 1)
    }
    let image = Array(padded[..<length])
    let crc = crc32(image)
    guard crc == sideCRC else { fail(String(format: "%@: crc %08x, but its sidecar says %08x", path, crc, sideCRC), 1) }
    expectedCRC = crc
    print(String(format: "image: %@, %d bytes, crc %08x", (path as NSString).lastPathComponent, image.count, crc))
    if dryRun { exit(0) }
    let staged = Array("ARFW".utf8) + be32(appBase) + be32(UInt32(image.count)) + be32(crc) + image
    let tmp = FileManager.default.temporaryDirectory.appendingPathComponent(stagedName)
    guard FileManager.default.createFile(atPath: tmp.path, contents: Data(staged)) else { fail("can't write \(tmp.path)", 1) }
    print("staging it on the usb half as \(stagedName)...")
    guard run(["put", tmp.path, stagedName]) == 0 else { fail("staging failed", 2) }
    try? FileManager.default.removeItem(at: tmp)
}

// MARK: device

let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerSetDeviceMatching(manager, [
    kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
    kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
] as CFDictionary)
IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
let found = (IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>) ?? []
guard let device = found.first(where: { serialWanted == nil || serialOf($0).hasPrefix(serialWanted!) }) else {
    fail("keyboard not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid\(serialWanted.map { ", serial \($0)" } ?? ""))", 2)
}
guard IOHIDDeviceOpen(device, IOOptionBits(kIOHIDOptionsTypeNone)) == kIOReturnSuccess else { fail("can't open the keyboard", 2) }

var replies: [[UInt8]] = []
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)
IOHIDDeviceRegisterInputReportCallback(device, reportBuffer, 64, { _, _, _, _, _, report, length in
    let data = Array(UnsafeBufferPointer(start: report, count: length))
    if data.count >= 32, data[2] == typeFirmware { replies.append(data) }
}, nil)
IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)

var nextID: UInt16 = UInt16(truncatingIfNeeded: Int(Date().timeIntervalSince1970 * 10))

func send(_ type: UInt8, _ payload: [UInt8]) -> UInt16 {
    nextID &+= 1
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = 0xBA; p[1] = 0xCE // qmk-hid-host's source id
    p[2] = typeFirmware; p[3] = type
    p[4] = UInt8(nextID >> 8); p[5] = UInt8(nextID & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    let result = IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count)
    guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
    return nextID
}

// the next reply to (type, id) within timeout
func next(_ type: UInt8, _ id: UInt16, timeout: TimeInterval) -> [UInt8]? {
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if let i = replies.firstIndex(where: { $0[3] == type && (UInt16($0[4]) << 8 | UInt16($0[5])) == id }) {
            return replies.remove(at: i)
        }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
    }
    return nil
}

// INFO for a half (0 the connected one, 1 the other as last heard): flags, version, crc, or nil with no answer
func info(_ which: UInt8) -> (flags: UInt8, version: String, crc: UInt32)? {
    guard let r = next(fwInfo, send(fwInfo, [which]), timeout: 1.0) else { return nil }
    return (r[7], "\(r[8]).\(r[9]).\(r[10])", u32(r, 15))
}

if let this = info(0) {
    let other = info(1)
    print("usb half: v\(this.version)\(this.flags & 0x08 != 0 ? " (left)" : " (right)"); other half: \(other.map { $0.flags & 1 != 0 ? "v\($0.version)" : "not heard from lately (maybe in its rom bootloader)" } ?? "no answer")")
} else {
    fail("the usb half didn't answer INFO", 3)
}

// MARK: flash

let statuses = [0: "done", 2: "bad key", 3: "this half isn't the master", 5: "no answer to 0x7f: the other half isn't in its rom bootloader",
                6: "GET failed", 7: "GET ID failed", 8: "a write failed", 9: "a read back failed", 10: "a chunk read back different",
                11: "GO failed", 12: "a request was already running", 13: "no staged image (or no storage)", 14: "the staged image's header is wrong",
                15: "the staged image doesn't match its crc", 16: "wrong chip, or the bootloader lacks extended erase or write",
                17: "an erase failed", 18: "reading the staged image failed part way"]
let steps = ["", "header", "image crc", "sync", "identify", "erase", "write", "vector table", "go", "done"]
print("flashing the other half (the usb half's keys stop until it's done)...")
let id = send(fwFlashOther, Array("FLOT".utf8))
var final: [UInt8]? = nil
var lastLine = ""
while final == nil {
    guard let r = next(fwFlashOther, id, timeout: 30) else { fail("\nno progress for 30 s: the usb half may have hung (unplug and replug, then --staged)", 3) }
    let step = Int(r[7])
    let done = u32(r, 8), total = u32(r, 12)
    if r[6] == 0xFF && step == 10 {
        // what the other half sent while syncing (firmware 5.37.0, rom_link.c's flash_report_capture; issue 42)
        let entries = (0..<min(Int(r[16]), 5)).map { i in String(format: "0x%02x at %d ms", r[17 + 3 * i], u16(r, 18 + 3 * i)) }
        let reply = r[9] == 0x79 ? "ack" : r[9] == 0x1F ? "nack" : "none"
        print(String(format: "sync capture: rpc %@, first 0x7f %d ms after it, synced %@ after %d ms, %d byte(s) heard%@",
                     r[8] != 0 ? "taken" : "not taken", u16(r, 10), reply, u16(r, 12), u16(r, 14),
                     entries.isEmpty ? "" : ": " + entries.joined(separator: ", ") + (u16(r, 14) > 5 ? " (the first 4 and the last)" : "")))
        continue
    }
    if r[6] == 0xFF {
        let line = step == 5 ? "erasing: \(r[27]) sector(s)" : String(format: "%@: %d / %d bytes (%d%%), %.1f s", steps[min(step, 9)], done, total, total > 0 ? Int(done) * 100 / Int(total) : 0, Double(u32(r, 20)) / 1000)
        if line != lastLine { print(line); lastLine = line }
        continue
    }
    final = r
}
let r = final!
let status = Int(r[6]), step = Int(r[7])
print(String(format: "result: %@ (step %@), %d of %d bytes, %.1f s; chip 0x%04x, bootloader %d.%d, %d sector(s) erased, %d sync attempt(s)",
             statuses[status] ?? "unknown status \(status)", step < steps.count ? steps[step] : String(step), u32(r, 8), u32(r, 12),
             Double(u32(r, 20)) / 1000, u16(r, 24), r[26] >> 4, r[26] & 0x0F, r[27], r[29]))
if status != 0 {
    if r[28] != 0xFF { print(String(format: "last byte: 0x%02x", r[28])) }
    if step >= 5 { print("the other half is in its rom bootloader without firmware: try again with --staged, and don't unplug") }
    else if step >= 3 { print("nothing was written to the other half: unplug and replug the cable (trying again doesn't help: issue 42), then flash it again") }
    exit(4)
}
let crc = expectedCRC ?? u32(r, 16)

// MARK: the other half back on the image

print("waiting for the other half to rejoin...")
let start = Date()
while Date().timeIntervalSince(start) < 30 {
    if let other = info(1), other.flags & 0x03 == 0x03 { // known, and its crc done
        guard other.crc == crc else {
            fail(String(format: "the other half is back but its image crc is %08x, not %08x", other.crc, crc), 5)
        }
        print(String(format: "other half back after %.1f s on v%@, image crc %08x: matches", Date().timeIntervalSince(start), other.version, other.crc))
        _ = run(["rm", stagedName])
        exit(0)
    }
    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.5, true)
}
fail("the other half didn't come back on the image within 30 s", 5)
