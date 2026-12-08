// app-profile-push.swift: pushes one app profile to the keyboard over raw hid, as qmk-hid-host will, and prints the
// keyboard's ack. For testing the firmware's _APP layer before the host knows how (app-profiles.md, phase 1).
//
//   swift claude-tools/app-profile-push.swift [options] [SLOT=KEYCODE[@COLOUR]] ...
//
//   SLOT      a name from app-profiles.md's Formats table: L_DPAD_LEFT, R_DPAD_PRESS, L_RING.cw, R_TOP_UPPER.ccw, ...
//             or a raw slot id (0x3C)
//   KEYCODE   a QMK name with modifier wrappers (KC_A, LGUI(LSFT(KC_P)), KC_TILD), a number (0x0835), or empty for
//             KC_TRNS, which keeps the key's base function (LED only)
//   COLOUR    a name (PURPLE, ORANGE, CYAN, PINK, RED, GREEN, BLUE, YELLOW, MAGENTA, WHITE) or h,s
//
//   --label TEXT      up to 8 characters, shown in the display's layer cell
//   --colour COLOUR   the layer fin and wled
//   --clear           push an empty profile (turns _APP off); same as giving no label and no slots
//   --skip-entries    leave out the entry packets, to check that the keyboard answers "incomplete"
//   --dry-run         print the packets in hex instead of sending them
//
// examples:
//   swift claude-tools/app-profile-push.swift --label VSCODE --colour PURPLE 'L_DPAD_LEFT=LGUI(LALT(KC_LSFT))@PURPLE'
//   swift claude-tools/app-profile-push.swift --label TEST 'L_DPAD_UP=KC_A@RED' 'R_TOP_UPPER.cw=KC_B'
//   swift claude-tools/app-profile-push.swift --clear
//
// Keycode names are read from the QMK tree this script sits in (quantum/keycodes.h, keymap_extras/keymap_us.h).
// The keymap's custom keycodes aren't supported (their numbers move with the enum).
//
// exit codes: 0 applied or staged, 1 bad arguments, 2 keyboard not found or a send failed, 3 no ack, or the
// keyboard answered incomplete or unsupported

import Foundation
import IOKit.hid

let vendorID = 0xFEED   // keyboard.json
let productID = 0xF022
let sourceID: UInt16 = 0xBACE // qmk-hid-host's
let typeProfile: UInt8 = 0x0A
let protocolVersion: UInt8 = 1

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

// MARK: slots

var slots: [String: UInt8] = [
    "L_DPAD_UP": 61, "L_DPAD_RIGHT": 63, "L_DPAD_DOWN": 62, "L_DPAD_LEFT": 60, "L_DPAD_PRESS": 64,
    "R_DPAD_UP": 127, "R_DPAD_RIGHT": 129, "R_DPAD_DOWN": 128, "R_DPAD_LEFT": 126, "R_DPAD_PRESS": 130,
]
for (i, name) in ["L_TOP_LOWER", "L_TOP_UPPER", "L_RING", "R_TOP_LOWER", "R_TOP_UPPER", "R_RING"].enumerated() {
    slots[name + ".ccw"] = UInt8(0x90 + i * 2)
    slots[name + ".cw"] = UInt8(0x90 + i * 2 + 1)
}

func parseNumber(_ s: String) -> Int? {
    if s.lowercased().hasPrefix("0x") { return Int(s.dropFirst(2), radix: 16) }
    return Int(s)
}

// MARK: keycodes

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

let modWrappers: [String: Int] = [
    "LCTL": 0x0100, "C": 0x0100, "LSFT": 0x0200, "S": 0x0200, "LALT": 0x0400, "A": 0x0400, "LOPT": 0x0400,
    "LGUI": 0x0800, "G": 0x0800, "LCMD": 0x0800, "RCTL": 0x1100, "RSFT": 0x1200, "RALT": 0x1400, "RGUI": 0x1800,
    "MEH": 0x0700, "HYPR": 0x0F00,
]

func keycode(_ raw: String, depth: Int = 0) -> Int? {
    let s = raw.trimmingCharacters(in: .whitespaces)
    if depth > 10 { return nil }
    if s.isEmpty { return 0x0001 } // KC_TRNS
    if let n = parseNumber(s) { return n }
    if let open = s.firstIndex(of: "("), s.hasSuffix(")") {
        let wrapper = String(s[..<open])
        guard let mods = modWrappers[wrapper],
              let inner = keycode(String(s[s.index(after: open)..<s.index(before: s.endIndex)]), depth: depth + 1)
        else { return nil }
        return mods | inner
    }
    if let expr = keycodeExprs[s] { return keycode(expr, depth: depth + 1) }
    return nil
}

// MARK: colours

let colourNames: [String: (UInt8, UInt8)] = [
    "RED": (0, 255), "ORANGE": (21, 255), "YELLOW": (43, 255), "GREEN": (85, 255), "CYAN": (128, 255),
    "BLUE": (170, 255), "PURPLE": (191, 255), "MAGENTA": (213, 255), "PINK": (234, 128), "WHITE": (0, 0),
]
let noColour: (UInt8, UInt8) = (255, 255)

func colour(_ s: String) -> (UInt8, UInt8)? {
    if let c = colourNames[s.uppercased()] { return c }
    let parts = s.split(separator: ",").compactMap { UInt8($0.trimmingCharacters(in: .whitespaces)) }
    return parts.count == 2 ? (parts[0], parts[1]) : nil
}

// MARK: arguments

var label = ""
var profileColour = noColour
var skipEntries = false
var dryRun = false
var entries: [[UInt8]] = []
loadKeycodes()

var args = CommandLine.arguments.dropFirst()
while let arg = args.popFirst() {
    switch arg {
    case "--label":
        guard let v = args.popFirst(), v.utf8.count <= 8 else { fail("--label needs up to 8 characters", 1) }
        label = v
    case "--colour", "--color":
        guard let v = args.popFirst(), let c = colour(v) else { fail("--colour needs a name or h,s", 1) }
        profileColour = c
    case "--clear":
        break
    case "--skip-entries":
        skipEntries = true
    case "--dry-run":
        dryRun = true
    default:
        guard let eq = arg.firstIndex(of: "=") else { fail("unknown argument \(arg)", 1) }
        let slotName = String(arg[..<eq])
        var rest = String(arg[arg.index(after: eq)...])
        var led = noColour
        if let at = rest.lastIndex(of: "@") {
            guard let c = colour(String(rest[rest.index(after: at)...])) else { fail("bad colour in \(arg)", 1) }
            led = c
            rest = String(rest[..<at])
        }
        guard let slot = slots[slotName] ?? parseNumber(slotName).map({ UInt8(truncatingIfNeeded: $0) }) else {
            fail("unknown slot \(slotName)", 1)
        }
        guard let kc = keycode(rest), kc >= 0, kc <= 0xFFFF else { fail("unknown keycode \(rest)", 1) }
        entries.append([slot, 1, UInt8(kc >> 8), UInt8(kc & 0xFF), 0, 0, led.0, led.1])
    }
}
guard entries.count <= 255 else { fail("too many slots", 1) }

// MARK: packets

let generation = UInt16(truncatingIfNeeded: Int(Date().timeIntervalSince1970 * 10))

func packet(_ subtype: UInt8, _ payload: [UInt8]) -> [UInt8] {
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = UInt8(sourceID >> 8); p[1] = UInt8(sourceID & 0xFF)
    p[2] = typeProfile; p[3] = subtype
    p[4] = UInt8(generation >> 8); p[5] = UInt8(generation & 0xFF)
    for (i, b) in payload.enumerated() { p[6 + i] = b }
    return p
}

var packets: [[UInt8]] = []
var begin: [UInt8] = [protocolVersion, UInt8(entries.count), profileColour.0, profileColour.1, 0, 0]
begin += Array(label.utf8) + [UInt8](repeating: 0, count: 8 - label.utf8.count)
packets.append(packet(0x01, begin))
if !skipEntries {
    for first in stride(from: 0, to: entries.count, by: 3) {
        let chunk = entries[first..<min(first + 3, entries.count)]
        packets.append(packet(0x02, [UInt8(first), UInt8(chunk.count)] + chunk.flatMap { $0 }))
    }
}
packets.append(packet(0x03, [UInt8(entries.count)]))

if dryRun {
    for p in packets { print(p.map { String(format: "%02x", $0) }.joined(separator: " ")) }
    exit(0)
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

var ack: [UInt8]? = nil
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)
IOHIDDeviceRegisterInputReportCallback(device, reportBuffer, 64, { _, _, _, _, _, report, length in
    let data = Array(UnsafeBufferPointer(start: report, count: length))
    if data.count >= 9, data[2] == typeProfile, data[3] == 0x04,
       UInt16(data[4]) << 8 | UInt16(data[5]) == generation {
        ack = data
    }
}, nil)
IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)

// MARK: push

for p in packets {
    let result = IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count)
    guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
}

let deadline = Date().addingTimeInterval(0.5)
while ack == nil && Date() < deadline {
    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
}
guard let a = ack else { fail("no ack within 500 ms (generation \(generation))", 3) }
let statuses = ["applied", "staged (waiting for every key to be up)", "incomplete", "unsupported protocol version"]
let status = Int(a[6]) < statuses.count ? statuses[Int(a[6])] : "unknown status \(a[6])"
print("generation \(generation): \(status); keyboard protocol \(a[7]); \(a[8]) entries ignored; \(entries.count) sent")
exit(a[6] <= 1 ? 0 : 3)
