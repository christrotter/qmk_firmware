// pedal-layers.swift: talks _PEDAL_LAYERS (0x13) to the pedals' master, as qmk-hid-host will (layer_block.c,
// layers-on-pedals.md phase 3), to check the layer block before the host builds it.
//
//   swift claude-tools/pedal-layers.swift info    the block's status, crc, layout ids, the other foot's copy
//   swift claude-tools/pedal-layers.swift names   the pedals' custom keycodes, by number
//   swift claude-tools/pedal-layers.swift test    writes a test block (below), then shows info
//   swift claude-tools/pedal-layers.swift reset   deletes the block: the compiled layers again
//
// The test block: on _QWERTY the left foot's left, toe and right pedals type a, b, d and the right foot's e, f, h, all
// lit green; the ball pedals are left transparent, so they're the compiled _QWERTY's (hold _MGMT) and its leds. On _MGMT
// the left foot's toe types m, lit blue; the rest is transparent. So: each pedal types its letter, holding a ball and
// pressing the left toe types m, and `reset` puts the compiled layers back.
//
// It can run beside qmk-hid-host (both open the device). It asks _IDENT first, since the pedals answer only a host
// that has. exit codes: 0 done, 1 bad arguments, 2 pedals not found or a send failed, 3 no reply, 4 refused

import Foundation
import IOKit.hid

let vendorID = 0xFEED // keyboard.json
let productID = 0xF001
let typeIdent: UInt8 = 0x12
let typeLayers: UInt8 = 0x13
enum Sub: UInt8 { case info = 1, name, begin, chunk, commit, reset }
let chunkMax = 20

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

let usage = "usage: swift claude-tools/pedal-layers.swift info|names|test|reset"
guard CommandLine.arguments.count == 2 else { fail(usage, 1) }
let command = CommandLine.arguments[1]
guard ["info", "names", "test", "reset"].contains(command) else { fail(usage, 1) }

// MARK: device

let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerSetDeviceMatching(manager, [
    kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
    kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
] as CFDictionary)
IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
guard let devices = IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>, let device = devices.first else {
    fail("pedals not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid)", 2)
}
guard IOHIDDeviceOpen(device, IOOptionBits(kIOHIDOptionsTypeNone)) == kIOReturnSuccess else { fail("can't open the pedals", 2) }

var replies: [[UInt8]] = []
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)
IOHIDDeviceRegisterInputReportCallback(device, reportBuffer, 64, { _, _, _, _, _, report, length in
    let data = Array(UnsafeBufferPointer(start: report, count: length))
    if data.count >= 32, data[2] == typeLayers || data[2] == typeIdent { replies.append(data) }
}, nil)
IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)

var nextID: UInt16 = UInt16(truncatingIfNeeded: Int(Date().timeIntervalSince1970 * 10))

// sends a request with qmk-hid-host's source id and waits for its reply (matched by type, subtype and id)
func request(_ type: UInt8, _ sub: UInt8, _ payload: [UInt8], timeout: TimeInterval = 1.0) -> [UInt8]? {
    nextID &+= 1
    let id = nextID
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = 0xBA; p[1] = 0xCE
    p[2] = type; p[3] = sub
    p[4] = UInt8(id >> 8); p[5] = UInt8(id & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    let result = IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count)
    guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
    let deadline = Date().addingTimeInterval(timeout)
    while Date() < deadline {
        if let i = replies.firstIndex(where: { $0[2] == type && $0[3] == sub && (UInt16($0[4]) << 8 | UInt16($0[5])) == id }) {
            return replies.remove(at: i)
        }
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
    }
    return nil
}

func layers(_ sub: Sub, _ payload: [UInt8] = []) -> [UInt8] {
    guard let r = request(typeLayers, sub.rawValue, payload) else {
        fail("no reply to \(sub): pedals older than 1.5.0, or the slave foot has the usb cable", 3)
    }
    return r
}

func u16(_ r: [UInt8], _ i: Int) -> Int { Int(r[i]) << 8 | Int(r[i + 1]) }
func u32(_ r: [UInt8], _ i: Int) -> UInt32 { UInt32(r[i]) << 24 | UInt32(r[i + 1]) << 16 | UInt32(r[i + 2]) << 8 | UInt32(r[i + 3]) }
func be16(_ v: Int) -> [UInt8] { [UInt8(v >> 8 & 0xFF), UInt8(v & 0xFF)] }
func be32(_ v: UInt32) -> [UInt8] { [UInt8(v >> 24), UInt8(v >> 16 & 0xFF), UInt8(v >> 8 & 0xFF), UInt8(v & 0xFF)] }

func crc32(_ bytes: [UInt8]) -> UInt32 {
    var crc: UInt32 = 0xFFFF_FFFF
    for b in bytes {
        crc ^= UInt32(b)
        for _ in 0..<8 { crc = (crc >> 1) ^ (0xEDB8_8320 & (0 &- (crc & 1))) }
    }
    return ~crc
}

guard let ident = request(typeIdent, 1, [], timeout: 1.0) else { fail("no _IDENT reply: pedals older than 1.2.0?", 3) }
let pedalLayersByte = ident[11] > 14 ? ident[12 + 14] : 0
print("pedals:  v\(ident[7]).\(ident[8]).\(ident[9]) \(ident[10] & 0x02 != 0 ? "left" : "right") foot has usb, pedal layers \(pedalLayersByte)")
if pedalLayersByte < 2 { fail("these pedals don't have the layer block (_IDENT byte 14 is \(pedalLayersByte), needs 2: 1.5.0)", 4) }

let statuses = [0: "none: the compiled layers", 1: "applied", 2: "pending: waiting for no pedal to be down", 3: "other firmware",
                4: "damaged", 6: "safe start: kept, not used until the next power-up"]
let results = [0: "ok", 1: "busy", 2: "too big", 3: "wrong offset", 4: "not begun", 5: "damaged", 6: "other firmware", 7: "incomplete"]

func showInfo() -> UInt32 {
    let r = layers(.info)
    let slave = ["not heard", "the same block", "a different block"][Int(min(r[20], 2))]
    print("format:  \(r[6])")
    print("status:  \(statuses[Int(r[7])] ?? "unknown \(r[7])")\(r[25] != 0 ? ", a new block pending" : "")")
    print(String(format: "ids:     the pedals' layout %08x, the keyboard's it was built for %08x", u32(r, 8), u32(r, 16)))
    print(String(format: "block:   crc %08x", u32(r, 12)))
    print(String(format: "other:   %@ (crc %08x)", slave, u32(r, 21)))
    return u32(r, 8)
}

switch command {
case "info":
    _ = showInfo()
case "names":
    var i = 0, count = 1
    while i < count {
        let r = layers(.name, [UInt8(i)])
        count = Int(r[7])
        if i < count {
            let name = String(decoding: r[10...].prefix(while: { $0 != 0 }), as: UTF8.self)
            print(String(format: "0x%04x  %@", u16(r, 8), name))
        }
        i += 1
    }
case "reset":
    let r = layers(.reset)
    print("reset:   \(results[Int(r[6])] ?? "\(r[6])")")
    _ = showInfo()
case "test":
    let layoutID = showInfo()
    let trns = 0x0001, a = 0x04
    let green: [UInt8] = [85, 255], blue: [UInt8] = [170, 255], see: [UInt8] = [255, 255]
    // _QWERTY: a b (ball) d, e f (ball) h; _MGMT (6): the left toe m
    let qwertyKeys = [a, a + 1, trns, a + 3, a + 4, a + 5, trns, a + 7]
    let qwertyLeds = [green, green, see, green, green, green, see, green]
    let mgmtKeys = [trns, 0x10, trns, trns, trns, trns, trns, trns]
    let mgmtLeds = [see, blue, see, see, see, see, see, see]
    let layerCount = 7
    var cells: [UInt8] = []
    for layer in 0..<layerCount {
        let keys = layer == 0 ? qwertyKeys : layer == 6 ? mgmtKeys : nil
        let leds = layer == 0 ? qwertyLeds : layer == 6 ? mgmtLeds : nil
        guard let keys, let leds else { cells.append(0); continue }
        cells.append(1)
        for k in keys { cells += be16(k) }
        for l in leds { cells += l }
    }
    var block: [UInt8] = Array("PL".utf8) + [1, UInt8(layerCount)] + be32(0) + be32(layoutID) + be32(crc32(cells))
    block += cells
    print("writing: \(block.count) bytes")
    var r = layers(.begin, be16(block.count) + be32(crc32(block)))
    guard r[6] == 0 else { fail("begin: \(results[Int(r[6])] ?? "\(r[6])")", 4) }
    var offset = 0
    while offset < block.count {
        let n = min(chunkMax, block.count - offset)
        r = layers(.chunk, be16(offset) + [UInt8(n)] + Array(block[offset..<offset + n]))
        guard r[6] == 0 else { fail("chunk at \(offset): \(results[Int(r[6])] ?? "\(r[6])"), the pedals expected \(u16(r, 7))", 4) }
        offset += n
    }
    r = layers(.commit)
    print("commit:  \(results[Int(r[6])] ?? "\(r[6])")")
    guard r[6] == 0 else { exit(4) }
    // the swap waits for no pedal down, and the other foot's copy for its next check (3 s)
    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 3.5, false)
    _ = showInfo()
default:
    fail(usage, 1)
}
