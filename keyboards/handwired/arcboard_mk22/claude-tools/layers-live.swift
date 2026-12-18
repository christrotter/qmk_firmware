// layers-live.swift: sends one live layer edit to the keyboard over raw hid, as qmk-hid-host will (live-layer-edits.md,
// phase 1), and prints the keyboard's replies and its LAYERS_INFO after. For checking the firmware's live edits before
// the host sends any.
//
//   swift claude-tools/layers-live.swift [options] CELL ...
//   swift claude-tools/layers-live.swift --info
//
//   CELL      LAYER.KIND.INDEX[.SUB]=VALUE, in layers.bin's terms (layers-overlay.md):
//             LAYER   the layer's number (0 _QWERTY, ...; layers.json's order)
//             KIND    key, led, dpad, encoder, encoderLed, colour, label, or a number
//             INDEX   key: LAYOUT's argument (0-73); led: LEDMAP's (0-57); dpad 0-7; encoder 0-5; colour 0;
//                     label: the pair (0-3)
//             SUB     encoder: 0 ccw, 1 cw; encoderLed: 0 own, 1 ccw, 2 cw; else 0
//             VALUE   key and encoder: a keycode (KC_B, 0x0005); led, dpad, encoderLed and colour: a colour name (RED,
//                     GREEN, CYAN, ...) or h,s; label: two characters
//
//   --info          only print LAYERS_INFO
//   --number N      the batch's number, 1-255 (default: random)
//   --target HEX    the crc of the layers.json the cells are from (default: random, so no file has it: the edit stays
//                   until the next layers.bin the keyboard applies, or a power cycle)
//   --base HEX      the crc of the layers.json they were compared with (default: the one the keyboard's layers.bin is
//                   from, from LAYERS_INFO, so a reload of that file keeps the edit)
//   --skip-entries  leave out the cells, to check that the commit answers "bad"
//   --dry-run       print the packets in hex instead of sending them
//
// example: two leds and one key on the base layer
//   swift claude-tools/layers-live.swift 0.led.0=RED 0.led.40=RED 0.key.1=KC_B
//
// exit codes: 0 ok, 1 bad arguments, 2 keyboard not found or a send failed, 3 no reply, 4 the keyboard refused the
// batch (the result is printed)

import Foundation
import IOKit.hid

let vendorID = 0xFEED // keyboard.json
let productID = 0xF022
let sourceID: UInt16 = 0xBACE // qmk-hid-host's
let typeLayers: UInt8 = 0x10
enum Request: UInt8 { case info = 0x01, begin = 0x03, entries = 0x04, commit = 0x05 }

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

func parseNumber(_ s: String) -> Int? {
    if s.lowercased().hasPrefix("0x") { return Int(s.dropFirst(2), radix: 16) }
    return Int(s)
}

// MARK: keycodes (as app-profile-push.swift: QMK's names, not the keymap's own)

let qmkRoot = URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()
    .appendingPathComponent("../../../..").standardized
var keycodeExprs: [String: String] = [:]

func loadKeycodes() {
    let enumLine = try! NSRegularExpression(pattern: #"^\s*(\w+)\s*=\s*(\w+)\s*,"#)
    let defineLine = try! NSRegularExpression(pattern: #"^#define\s+(KC_\w+)\s+([^/]+?)\s*(//.*)?$"#)
    for (file, regex) in [("quantum/keycodes.h", enumLine), ("quantum/keymap_extras/keymap_us.h", defineLine)] {
        guard let text = try? String(contentsOf: qmkRoot.appendingPathComponent(file), encoding: .utf8) else {
            fail("can't read \(file) under \(qmkRoot.path)", 2)
        }
        for line in text.components(separatedBy: "\n") {
            let range = NSRange(line.startIndex..., in: line)
            if let m = regex.firstMatch(in: line, range: range),
               let name = Range(m.range(at: 1), in: line), let expr = Range(m.range(at: 2), in: line) {
                keycodeExprs[String(line[name])] = String(line[expr])
            }
        }
    }
}

func keycode(_ raw: String, depth: Int = 0) -> Int? {
    let s = raw.trimmingCharacters(in: .whitespaces)
    if depth > 10 { return nil }
    if let n = parseNumber(s) { return n }
    if let expr = keycodeExprs[s] { return keycode(expr, depth: depth + 1) }
    return nil
}

let colourNames: [String: (UInt8, UInt8)] = [
    "RED": (0, 255), "ORANGE": (21, 255), "YELLOW": (43, 255), "GREEN": (85, 255), "CYAN": (128, 255),
    "BLUE": (170, 255), "PURPLE": (191, 255), "MAGENTA": (213, 255), "PINK": (234, 128), "WHITE": (0, 0),
]

func colour(_ s: String) -> (UInt8, UInt8)? {
    if let c = colourNames[s.uppercased()] { return c }
    let parts = s.split(separator: ",").compactMap { UInt8($0.trimmingCharacters(in: .whitespaces)) }
    return parts.count == 2 ? (parts[0], parts[1]) : nil
}

let kinds: [String: UInt8] = ["key": 1, "led": 2, "dpad": 3, "encoder": 4, "encoderled": 5, "colour": 6, "color": 6, "label": 7]

func cell(_ arg: String) -> [UInt8]? {
    guard let eq = arg.firstIndex(of: "=") else { return nil }
    let place = arg[..<eq].split(separator: ".").map(String.init)
    let value = String(arg[arg.index(after: eq)...])
    guard place.count == 3 || place.count == 4, let layer = UInt8(place[0]),
          let kind = kinds[place[1].lowercased()] ?? UInt8(place[1]), let index = UInt8(place[2]) else { return nil }
    let sub = place.count == 4 ? UInt8(place[3]) : 0
    guard let sub else { return nil }
    switch kind {
    case 1, 4:
        guard let kc = keycode(value), kc >= 0, kc <= 0xFFFF else { return nil }
        return [layer, kind, index, sub, UInt8(kc >> 8), UInt8(kc & 0xFF)]
    case 7:
        let bytes = Array(value.utf8)
        guard bytes.count <= 2 else { return nil }
        return [layer, kind, index, sub, bytes.count > 0 ? bytes[0] : 0, bytes.count > 1 ? bytes[1] : 0]
    default:
        guard let c = colour(value) else { return nil }
        return [layer, kind, index, sub, c.0, c.1]
    }
}

// MARK: arguments

var infoOnly = false, skipEntries = false, dryRun = false
var number = UInt8.random(in: 1...255)
var target: UInt32? = nil, base: UInt32? = nil
var cells: [[UInt8]] = []
loadKeycodes()

var args = CommandLine.arguments.dropFirst()
while let arg = args.popFirst() {
    switch arg {
    case "--info": infoOnly = true
    case "--skip-entries": skipEntries = true
    case "--dry-run": dryRun = true
    case "--number":
        guard let v = args.popFirst().flatMap(parseNumber), (1...255).contains(v) else { fail("--number needs 1-255", 1) }
        number = UInt8(v)
    case "--target", "--base":
        guard let v = args.popFirst(), let n = UInt32(v.lowercased().replacingOccurrences(of: "0x", with: ""), radix: 16) else {
            fail("\(arg) needs a crc in hex", 1)
        }
        if arg == "--target" { target = n } else { base = n }
    default:
        guard let c = cell(arg) else { fail("can't read the cell \(arg)", 1) }
        cells.append(c)
    }
}
if !infoOnly && cells.isEmpty { fail("no cells (or --info)", 1) }
guard cells.count <= 64 else { fail("at most 64 cells (LAYERS_LIVE_MAX_ENTRIES)", 1) }

// MARK: device

let requestID = UInt16.random(in: 1...0xFFFF)

func packet(_ request: Request, _ payload: [UInt8]) -> [UInt8] {
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = UInt8(sourceID >> 8); p[1] = UInt8(sourceID & 0xFF)
    p[2] = typeLayers; p[3] = request.rawValue
    p[4] = UInt8(requestID >> 8); p[5] = UInt8(requestID & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    return p
}

func be32(_ v: UInt32) -> [UInt8] { [UInt8(v >> 24), UInt8((v >> 16) & 0xFF), UInt8((v >> 8) & 0xFF), UInt8(v & 0xFF)] }
func get32(_ d: [UInt8], _ at: Int) -> UInt32 { d[at..<at + 4].reduce(0) { $0 << 8 | UInt32($1) } }
func hex(_ v: UInt32) -> String { String(format: "%08x", v) }

var managerKept: IOHIDManager? = nil // kept: released, it closes the device
var device: IOHIDDevice? = nil
var replies: [UInt8: [UInt8]] = [:]
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)

func open() {
    let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
    IOHIDManagerSetDeviceMatching(manager, [
        kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
        kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
    ] as CFDictionary)
    IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
    managerKept = manager
    guard let devices = IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>, let d = devices.first else {
        fail("keyboard not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid)", 2)
    }
    guard IOHIDDeviceOpen(d, IOOptionBits(kIOHIDOptionsTypeNone)) == kIOReturnSuccess else { fail("can't open the keyboard", 2) }
    IOHIDDeviceRegisterInputReportCallback(d, reportBuffer, 64, { _, _, _, _, _, report, length in
        let data = Array(UnsafeBufferPointer(start: report, count: length))
        if data.count >= 21, data[2] == typeLayers, UInt16(data[4]) << 8 | UInt16(data[5]) == requestID {
            replies[data[3]] = data
        }
    }, nil)
    IOHIDDeviceScheduleWithRunLoop(d, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)
    device = d
}

func send(_ p: [UInt8]) {
    if dryRun {
        print(p.map { String(format: "%02x", $0) }.joined(separator: " "))
        return
    }
    let result = IOHIDDeviceSetReport(device!, kIOHIDReportTypeOutput, 0, p, p.count)
    guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
}

func ask(_ request: Request, _ payload: [UInt8]) -> [UInt8] {
    replies[request.rawValue] = nil
    send(packet(request, payload))
    let deadline = Date().addingTimeInterval(0.5)
    while replies[request.rawValue] == nil && Date() < deadline {
        CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
    }
    guard let r = replies[request.rawValue] else { fail("no reply to \(request) within 500 ms", 3) }
    return r
}

let statuses = ["none", "applied", "pending", "other firmware", "damaged", "refused", "safe start", "stale"]
func printInfo(_ r: [UInt8]) {
    let status = Int(r[7]) < statuses.count ? statuses[Int(r[7])] : "status \(r[7])"
    print("info: \(status), layout \(hex(get32(r, 8))), \(r[12]) layers, \(Int(r[13]) << 8 | Int(r[14])) cells in the file, "
        + "live: \(r[15]) batches (newest \(r[16])), file from layers.json \(hex(get32(r, 17)))")
}

if dryRun {
    target = target ?? 0x5EED5EED; base = base ?? 0
} else {
    open()
}
var layoutID: UInt32 = 0
if !dryRun {
    let info = ask(.info, [])
    printInfo(info)
    if infoOnly { exit(0) }
    layoutID = get32(info, 8)
    base = base ?? get32(info, 17)
}
let t = target ?? UInt32.random(in: 1...UInt32.max)
let b = base ?? 0

// MARK: the batch

let results = ["ok", "full", "bad batch", "refused (no way out left, or safe start)", "other firmware"]
func result(_ r: [UInt8]) -> String { Int(r[6]) < results.count ? results[Int(r[6])] : "result \(r[6])" }

print("batch \(number): \(cells.count) cells, target \(hex(t)), base \(hex(b))")
let beginPayload = [number] + be32(t) + be32(b) + be32(layoutID) + [UInt8(cells.count)]
if dryRun {
    send(packet(.begin, beginPayload))
} else {
    let r = ask(.begin, beginPayload)
    print("begin: \(result(r))")
    if r[6] != 0 { exit(4) }
}
if !skipEntries {
    for first in stride(from: 0, to: cells.count, by: 4) {
        let chunk = cells[first..<min(first + 4, cells.count)]
        send(packet(.entries, [number, UInt8(first)] + chunk.flatMap { $0 }))
    }
}
if dryRun {
    send(packet(.commit, [number]))
    exit(0)
}
let r = ask(.commit, [number])
print("commit: \(result(r))")
CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.1, true)
printInfo(ask(.info, []))
exit(r[6] == 0 ? 0 : 4)
