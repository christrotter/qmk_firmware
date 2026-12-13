// rom-probe.swift: runs the rom bootloader spike (keymaps/christrotter/rom_link.c, build-and-flash.md "Flashing the
// other half over the split link") and prints what the master saw: the other half goes to the stm32's rom bootloader
// over the split link, answers sync, its chip id and commands, takes a stub in ram, reads it back, and is sent back
// to its firmware. Nothing in flash is written. Then it waits for the other half to rejoin the split link.
//
//   swift claude-tools/rom-probe.swift            run the probe
//   swift claude-tools/rom-probe.swift --info     only ask both halves who they are (_FIRMWARE INFO)
//
// The master's keys stall for the probe (up to ~3 s). If the other half doesn't come back, unplug and replug the usb
// cable: that powers both halves down, which clears the marker that sent it to the bootloader.
//
// exit codes: 0 probe passed and the other half is back, 1 bad arguments, 2 keyboard not found or a send failed,
// 3 no reply, 4 the probe failed (the reply says at which step), 5 the other half didn't rejoin within 15 s

import Foundation
import IOKit.hid

let vendorID = 0xFEED // keyboard.json
let productID = 0xF022
let typeFirmware: UInt8 = 0x11
let fwInfo: UInt8 = 0x01
let fwRomProbe: UInt8 = 0x07

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

var infoOnly = false
for arg in CommandLine.arguments.dropFirst() {
    switch arg {
    case "--info": infoOnly = true
    default: fail("usage: swift claude-tools/rom-probe.swift [--info]", 1)
    }
}

// MARK: device

let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerSetDeviceMatching(manager, [
    kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
    kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
] as CFDictionary)
IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
guard let devices = IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>, let device = devices.first else {
    fail("keyboard not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid)", 2)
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

// sends a _FIRMWARE request and waits for its reply (matched by request and id)
func request(_ type: UInt8, _ payload: [UInt8], timeout: TimeInterval) -> [UInt8]? {
    nextID &+= 1
    let id = nextID
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = 0xBA; p[1] = 0xCE // qmk-hid-host's source id
    p[2] = typeFirmware; p[3] = type
    p[4] = UInt8(id >> 8); p[5] = UInt8(id & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    let result = IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count)
    guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if let i = replies.firstIndex(where: { $0[3] == type && (UInt16($0[4]) << 8 | UInt16($0[5])) == id }) {
            return replies.remove(at: i)
        }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
    }
    return nil
}

func hex(_ b: [UInt8]) -> String { b.map { String(format: "%02x", $0) }.joined(separator: " ") }
func u16(_ r: [UInt8], _ i: Int) -> Int { Int(r[i]) << 8 | Int(r[i + 1]) }
func u32(_ r: [UInt8], _ i: Int) -> UInt32 { UInt32(r[i]) << 24 | UInt32(r[i + 1]) << 16 | UInt32(r[i + 2]) << 8 | UInt32(r[i + 3]) }

// INFO for a half (0 the connected one, 1 the other as last heard): nil if it isn't known
func info(_ which: UInt8) -> String? {
    guard let r = request(fwInfo, [which], timeout: 1.0) else { return nil }
    let flags = r[7]
    guard flags & 0x01 != 0 else { return nil }
    let side = flags & 0x08 != 0 ? "left" : "right"
    let crc = flags & 0x02 != 0 ? String(format: "%08x", u32(r, 15)) : "pending"
    return "\(side)\(flags & 0x04 != 0 ? " (master)" : ""): v\(r[8]).\(r[9]).\(r[10]), image crc \(crc), split \(String(format: "%08x", u32(r, 19)))"
}

func printHalves() {
    print("this half:  \(info(0) ?? "no answer")")
    print("other half: \(info(1) ?? "not heard from lately")")
}

if infoOnly {
    printHalves()
    exit(0)
}

// MARK: probe

printHalves()
print("probing the other half's rom bootloader (the master's keys stall for up to ~3 s)...")
guard let r = request(fwRomProbe, Array("ROMP".utf8), timeout: 8.0) else {
    fail("no reply within 8 s: firmware older than 5.13.0, or the master hung (unplug and replug)", 3)
}

let statuses = [0: "passed", 2: "bad key", 3: "this half isn't the master", 4: "the other half didn't answer the sync carrying ROMB",
                5: "no answer to 0x7f: the rom bootloader didn't come up, or isn't listening on usart1",
                6: "GET failed", 7: "GET ID failed", 8: "write to ram failed", 9: "read from ram failed",
                10: "read back differs from what was written", 11: "GO failed", 12: "a probe was already running"]
let steps = ["", "rpc", "sync", "get", "get id", "write", "read", "go", "done"]
let status = Int(r[6])
let step = Int(r[7])
print("result:     \(statuses[status] ?? "unknown status \(status)") (step \(step < steps.count ? steps[step] : String(step)))")
if step >= 2 {
    let syncReply = r[11] == 0x79 ? "ack" : r[11] == 0x1F ? "nack" : String(format: "0x%02x", r[11])
    print("sync:       \(r[8]) attempt(s), \(u16(r, 9)) ms, reply \(syncReply), \(r[16]) stray byte(s) before it")
}
if step >= 4 { print("bootloader: version \(r[14] >> 4).\(r[14] & 0x0F), \(r[15]) commands: \(hex(Array(r[21..<(21 + min(Int(r[15]), 11))])))") }
if step >= 5 {
    let pid = u16(r, 12)
    print(String(format: "chip id:    0x%04x%@", pid, pid == 0x0413 ? " (stm32f405/407)" : ""))
}
if step >= 7 { print("go:         \(["none", "to the stub (resets that half)", "to the stub, failed"][Int(min(r[20], 2))])") }
if r[17] != 0xFF && status != 0 { print(String(format: "last byte:  0x%02x", r[17])) }
print("time:       \(u16(r, 18)) ms in all")
if status != 0 { exit(4) }

// MARK: the other half rejoining

print("waiting for the other half to rejoin...")
let start = Date()
replies.removeAll()
while Date().timeIntervalSince(start) < 15 {
    // the master forgets the other half's identity 5 s after it last heard from it, so wait that out first
    if Date().timeIntervalSince(start) > 5.5, let other = info(1) {
        print(String(format: "other half back (heard from in the last 5 s, at %.1f s): %@", Date().timeIntervalSince(start), other))
        exit(0)
    }
    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.5, true)
}
fail("the other half didn't rejoin within 15 s: unplug and replug the usb cable", 5)
