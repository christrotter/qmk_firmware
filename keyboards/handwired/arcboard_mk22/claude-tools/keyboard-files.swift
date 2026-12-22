// keyboard-files.swift: reads and writes the host files kept on the keyboard's spi flash, over raw hid, the way
// qmk-hid-host will (keyboard-files.md, "Raw HID file protocol"). For testing the firmware before the host does it.
//
//   swift claude-tools/keyboard-files.swift COMMAND [ARGS] [OPTIONS]
//
//   info                     the file system's state, boots, space, and why it failed if it did
//   ls                       the files in /host
//   meta NAME                size, checksum, time, generation and writer of NAME (--version N for an older one)
//   versions NAME            meta for NAME and each kept older version
//   put LOCAL [NAME]         write LOCAL as NAME (default: LOCAL's file name); the previous NAME becomes NAME~1
//   get NAME [LOCAL]         read NAME into LOCAL (default: ./NAME), checked against its checksum (--version N)
//   rm NAME                  delete NAME and its older versions
//   format --yes             wipe the file system and start again (the only way to recover one that won't mount)
//   sync-fail                start a sync and report it failed, to see the board's failure display (firmware 3.6.0+)
//
// put and get tell the keyboard a sync is starting and ending, as the host does, so the fins show their progress bar
//
//   --version N    0 is the current file, 1 the newest older one, up to 5
//   --writer TEXT  who wrote it, up to 8 characters (default: this mac's name, cut to 8)
//
// examples:
//   swift claude-tools/keyboard-files.swift info
//   swift claude-tools/keyboard-files.swift put ~/Documents/qmk-hid-host/profiles.json
//   swift claude-tools/keyboard-files.swift get profiles.json /tmp/profiles.json --version 1
//
// With more than one keyboard plugged in, KEYBOARD_SERIAL=<usb serial, or a prefix> picks one; without it, whichever
// the system lists first.
//
// Only the half with usb answers (raw hid is master only). Each packet waits for its reply, so a lost one is resent.
//
// exit codes: 0 done, 1 bad arguments, 2 keyboard not found or a send failed, 3 no reply, 4 the keyboard answered
// with an error, 5 a file read back with the wrong checksum

import Foundation
import IOKit.hid

let vendorID = 0xFEED   // keyboard.json
let productID = 0xF022
let sourceID: UInt16 = 0xBACE // qmk-hid-host's
let typeFiles: UInt8 = 0x0C
let nameField = 22
let dataMax = 22
let replyTimeout = 0.3  // seconds to wait before sending a request again
let requestDeadline = 3.0 // seconds before giving up on a request; a commit or format can take a while

enum Sub: UInt8 { case info = 1, list, meta, begin, data, commit, abort, read, delete, format, syncBegin, syncEnd }
let statusNames = ["ok", "not found", "busy", "bad request", "io error", "no storage", "checksum mismatch",
                   "size mismatch", "out of order", "no space"]
let stateNames = ["off", "mounting", "testing", "ready", "stress-testing", "failed"]
let stepNames = ["", "mount", "boot count", "test write", "test read", "test check"]

func fail(_ message: String, _ code: Int32) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(code)
}

// MARK: arguments

var args = Array(CommandLine.arguments.dropFirst())
var version: UInt8 = 0
// ascii letters and digits only: "Chris’s MacBook Pro" -> "ChrissMa". a multi-byte character cut at 8 bytes would garble
var writer = String((Host.current().localizedName ?? "mac").unicodeScalars.filter { $0.isASCII && CharacterSet.alphanumerics.contains($0) }.map(Character.init).prefix(8))
var confirmed = false
var positional: [String] = []
var i = 0
while i < args.count {
    switch args[i] {
    case "--version":
        i += 1
        guard i < args.count, let v = UInt8(args[i]), v <= 5 else { fail("--version takes 0-5", 1) }
        version = v
    case "--writer":
        i += 1
        guard i < args.count else { fail("--writer takes a name", 1) }
        writer = String(args[i].unicodeScalars.filter { $0.isASCII }.map(Character.init).prefix(8))
    case "--yes":
        confirmed = true
    default:
        positional.append(args[i])
    }
    i += 1
}
guard let command = positional.first else { fail("usage: see the top of this script", 1) }
let operands = Array(positional.dropFirst())

func checkName(_ name: String) -> String {
    let ok = name.range(of: "^[A-Za-z0-9_-][A-Za-z0-9._-]{0,20}$", options: .regularExpression) != nil
    if !ok { fail("bad name \"\(name)\": 1-21 of A-Z a-z 0-9 . _ -, not starting with '.'", 1) }
    return name
}

// MARK: crc-32, as zlib computes it

let crcTable: [UInt32] = (0..<256).map { n -> UInt32 in
    var c = UInt32(n)
    for _ in 0..<8 { c = (c & 1) != 0 ? 0xEDB88320 ^ (c >> 1) : c >> 1 }
    return c
}
func crc32(_ data: [UInt8]) -> UInt32 {
    var c: UInt32 = 0xFFFFFFFF
    for b in data { c = crcTable[Int((c ^ UInt32(b)) & 0xFF)] ^ (c >> 8) }
    return c ^ 0xFFFFFFFF
}

// MARK: packets

func put32(_ p: inout [UInt8], _ at: Int, _ v: UInt32) {
    p[at] = UInt8(v >> 24); p[at + 1] = UInt8((v >> 16) & 0xFF); p[at + 2] = UInt8((v >> 8) & 0xFF); p[at + 3] = UInt8(v & 0xFF)
}
func put24(_ p: inout [UInt8], _ at: Int, _ v: UInt32) {
    p[at] = UInt8((v >> 16) & 0xFF); p[at + 1] = UInt8((v >> 8) & 0xFF); p[at + 2] = UInt8(v & 0xFF)
}
func get32(_ p: [UInt8], _ at: Int) -> UInt32 {
    UInt32(p[at]) << 24 | UInt32(p[at + 1]) << 16 | UInt32(p[at + 2]) << 8 | UInt32(p[at + 3])
}
func get24(_ p: [UInt8], _ at: Int) -> UInt32 { UInt32(p[at]) << 16 | UInt32(p[at + 1]) << 8 | UInt32(p[at + 2]) }
func setName(_ p: inout [UInt8], _ name: String) {
    for (k, b) in Array(name.utf8).prefix(nameField).enumerated() { p[10 + k] = b }
}
func getName(_ p: [UInt8]) -> String {
    let bytes = p[10..<32].prefix { $0 != 0 }
    return String(decoding: bytes, as: UTF8.self)
}

// MARK: device

let manager = IOHIDManagerCreate(kCFAllocatorDefault, IOOptionBits(kIOHIDOptionsTypeNone))
IOHIDManagerSetDeviceMatching(manager, [
    kIOHIDVendorIDKey: vendorID, kIOHIDProductIDKey: productID,
    kIOHIDPrimaryUsagePageKey: 0xFF60, kIOHIDPrimaryUsageKey: 0x61,
] as CFDictionary)
IOHIDManagerOpen(manager, IOOptionBits(kIOHIDOptionsTypeNone))
let serialWanted = ProcessInfo.processInfo.environment["KEYBOARD_SERIAL"]?.uppercased()
guard let devices = IOHIDManagerCopyDevices(manager) as? Set<IOHIDDevice>, let device = devices.first(where: {
    serialWanted == nil || ((IOHIDDeviceGetProperty($0, kIOHIDSerialNumberKey as CFString) as? String) ?? "").uppercased().hasPrefix(serialWanted!)
}) else {
    fail("keyboard not found (vid \(String(vendorID, radix: 16)), pid \(String(productID, radix: 16)), raw hid)", 2)
}
guard IOHIDDeviceOpen(device, IOOptionBits(kIOHIDOptionsTypeNone)) == kIOReturnSuccess else { fail("can't open the keyboard", 2) }

var replies: [[UInt8]] = []
let reportBuffer = UnsafeMutablePointer<UInt8>.allocate(capacity: 64)
IOHIDDeviceRegisterInputReportCallback(device, reportBuffer, 64, { _, _, _, _, _, report, length in
    let data = Array(UnsafeBufferPointer(start: report, count: length))
    if data.count >= 32, data[2] == typeFiles, UInt16(data[0]) << 8 | UInt16(data[1]) == UInt16(productID) {
        replies.append(data)
    }
}, nil)
IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetCurrent(), CFRunLoopMode.defaultMode.rawValue)

var requestID = UInt8.random(in: 0...255)
var resends = 0

// sends one request and waits for its reply, resending on a timeout or a busy reply. a resend is safe: the keyboard
// answers a repeated request id with the reply it already sent, without running it again
func request(_ sub: Sub, _ fill: (inout [UInt8]) -> Void) -> [UInt8] {
    requestID &+= 1
    var p = [UInt8](repeating: 0, count: 32)
    p[0] = UInt8(sourceID >> 8); p[1] = UInt8(sourceID & 0xFF)
    p[2] = typeFiles; p[3] = sub.rawValue; p[4] = requestID
    fill(&p)
    let giveUp = Date().addingTimeInterval(requestDeadline)
    var first = true
    while Date() < giveUp {
        if !first { resends += 1 }
        first = false
        replies.removeAll()
        let result = IOHIDDeviceSetReport(device, kIOHIDReportTypeOutput, 0, p, p.count)
        guard result == kIOReturnSuccess else { fail("send failed: \(result)", 2) }
        let deadline = Date().addingTimeInterval(replyTimeout)
        while Date() < deadline {
            CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.002, true)
            if let r = replies.first(where: { $0[3] == sub.rawValue && $0[4] == requestID }) {
                if r[5] == 2 { // busy: still working on it, ask again shortly
                    CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.02, true)
                    break
                }
                return r
            }
        }
    }
    fail("no reply to \(sub) within \(requestDeadline) s", 3)
}

func status(_ r: [UInt8]) -> String { Int(r[5]) < statusNames.count ? statusNames[Int(r[5])] : "status \(r[5])" }
func check(_ r: [UInt8], _ what: String) {
    if r[5] != 0 { fail("\(what): \(status(r))", 4) }
}

struct Meta { let size, crc, mtime, generation: UInt32; let writer: String }
func meta(_ name: String, _ v: UInt8) -> Meta? {
    let r = request(.meta) { p in p[9] = v; setName(&p, name) }
    if r[5] == 1 { return nil }
    check(r, "meta \(name)")
    let w = String(decoding: r[22..<30].prefix { $0 != 0 }, as: UTF8.self)
    return Meta(size: get32(r, 6), crc: get32(r, 10), mtime: get32(r, 14), generation: get32(r, 18), writer: w)
}
func describe(_ m: Meta) -> String {
    let date = m.mtime == 0 ? "-" : ISO8601DateFormatter().string(from: Date(timeIntervalSince1970: TimeInterval(m.mtime)))
    return "\(m.size) bytes, crc \(String(format: "%08x", m.crc)), \(date), generation \(m.generation), from \"\(m.writer)\""
}

// MARK: commands

let started = Date()
switch command {
case "info":
    let r = request(.info) { _ in }
    check(r, "info")
    let state = Int(r[7]) < stateNames.count ? stateNames[Int(r[7])] : "state \(r[7])"
    print("protocol \(r[6]), \(state); \(get32(r, 8)) boots; \(UInt16(r[12]) << 8 | UInt16(r[13])) of \(UInt16(r[14]) << 8 | UInt16(r[15])) KB used; keeps \(r[16]) versions; names up to \(r[17])")
    let replica = ["not checked yet", "same files", "copying", "copy failed (tried again soon)"]
    print("other half: \(Int(r[21]) < replica.count ? replica[Int(r[21])] : "state \(r[21])")")
    if r[22] != 0 || r[23] != 0 {
        // firmware 3.6.1+: the last failed copy request; high bit of the subtype = the other half's chip
        let subNames = [1: "info", 2: "list", 3: "meta", 4: "begin", 5: "data", 6: "commit", 7: "abort", 8: "read", 9: "delete"]
        let sub = subNames[Int(r[22] & 0x7F)] ?? "subtype \(r[22] & 0x7F)"
        let side = r[22] & 0x80 != 0 ? "the other half" : "this half"
        let answer = r[23] == 0xFF ? "no reply" : (Int(r[23]) < statusNames.count ? statusNames[Int(r[23])] : "status \(r[23])")
        print("last copy failure: \(sub) on \(side): \(answer)")
    }
    if r[7] == 5 {
        let err = Int16(bitPattern: UInt16(r[19]) << 8 | UInt16(r[20]))
        print("failed at \(Int(r[18]) < stepNames.count ? stepNames[Int(r[18])] : "step \(r[18])"), littlefs error \(err)")
    }

case "ls":
    var index: UInt8 = 0
    while true {
        let r = request(.list) { p in p[6] = index }
        check(r, "ls")
        if index >= r[7] { break }
        let name = getName(r)
        if let m = meta(name, 0) { print("\(name)  \(describe(m))") } else { print(name) }
        index += 1
    }
    if index == 0 { print("(no files)") }

case "meta":
    guard operands.count == 1 else { fail("meta NAME", 1) }
    let name = checkName(operands[0])
    guard let m = meta(name, version) else { fail("\(name) (version \(version)): not found", 4) }
    print(describe(m))

case "versions":
    guard operands.count == 1 else { fail("versions NAME", 1) }
    let name = checkName(operands[0])
    for v in UInt8(0)...5 {
        if let m = meta(name, v) { print("\(v == 0 ? "current" : "~\(v)     ")  \(describe(m))") }
    }

case "put":
    guard operands.count == 1 || operands.count == 2 else { fail("put LOCAL [NAME]", 1) }
    let local = (operands[0] as NSString).expandingTildeInPath
    guard let contents = FileManager.default.contents(atPath: local) else { fail("can't read \(local)", 1) }
    let name = checkName(operands.count == 2 ? operands[1] : (local as NSString).lastPathComponent)
    let bytes = [UInt8](contents)
    guard bytes.count < 1 << 24 else { fail("too big: offsets are 24-bit", 1) }
    let crc = crc32(bytes)
    _ = request(.syncBegin) { p in put32(&p, 6, UInt32(bytes.count)) } // the fins' progress bar; older firmware ignores it
    check(request(.begin) { p in put32(&p, 6, UInt32(bytes.count)); setName(&p, name) }, "begin")
    var offset = 0
    while offset < bytes.count {
        let len = min(dataMax, bytes.count - offset)
        let r = request(.data) { p in
            put24(&p, 6, UInt32(offset)); p[9] = UInt8(len)
            for k in 0..<len { p[10 + k] = bytes[offset + k] }
        }
        if r[5] == 8 { // out of order: resume where the keyboard says, but only forward
            let resume = Int(get24(r, 6))
            // every packet before `offset` was acked, so a resume at or below it means the keyboard lost this write:
            // something else's BEGIN replaced it (one write slot), or it timed out. resuming from there would loop
            // forever with no write open (qmk-hid-host #48, mk22 #42), so stop and let the caller start again
            if resume <= offset {
                fail("data at \(offset): the keyboard lost the write (it expects \(resume)); another writer may have taken it", 4)
            }
            offset = resume
            continue
        }
        check(r, "data at \(offset)")
        offset = Int(get24(r, 6))
    }
    let mtime = UInt32((try? FileManager.default.attributesOfItem(atPath: local)[.modificationDate] as? Date)?.timeIntervalSince1970 ?? Date().timeIntervalSince1970)
    let r = request(.commit) { p in
        put32(&p, 6, UInt32(bytes.count)); put32(&p, 10, crc); put32(&p, 14, mtime)
        for (k, b) in Array(writer.utf8).prefix(8).enumerated() { p[18 + k] = b }
    }
    check(r, "commit")
    _ = request(.syncEnd) { p in p[6] = 0 }
    let secs = Date().timeIntervalSince(started)
    print(String(format: "wrote %@: %d bytes, crc %08x, generation %u, %.2f s (%.1f KB/s), %d resends", name, bytes.count, crc, get32(r, 6), secs, Double(bytes.count) / 1024 / secs, resends))

case "get":
    guard operands.count == 1 || operands.count == 2 else { fail("get NAME [LOCAL]", 1) }
    let name = checkName(operands[0])
    let local = operands.count == 2 ? (operands[1] as NSString).expandingTildeInPath : name
    guard let m = meta(name, version) else { fail("\(name) (version \(version)): not found", 4) }
    _ = request(.syncBegin) { p in put32(&p, 10, m.size) }
    var bytes: [UInt8] = []
    while true {
        let offset = bytes.count
        let r = request(.read) { p in put24(&p, 6, UInt32(offset)); p[9] = version; setName(&p, name) }
        check(r, "read at \(offset)")
        let len = Int(r[9])
        if len == 0 { break }
        bytes += r[10..<(10 + len)]
    }
    let crc = crc32(bytes)
    guard bytes.count == m.size && crc == m.crc else {
        fail(String(format: "read %d bytes, crc %08x; expected %u bytes, crc %08x", bytes.count, crc, m.size, m.crc), 5)
    }
    _ = request(.syncEnd) { p in p[6] = 0 }
    guard FileManager.default.createFile(atPath: local, contents: Data(bytes)) else { fail("can't write \(local)", 1) }
    let secs = Date().timeIntervalSince(started)
    print(String(format: "read %@ into %@: %d bytes, crc ok, %.2f s (%.1f KB/s), %d resends", name, local, bytes.count, secs, Double(bytes.count) / 1024 / secs, resends))

case "rm":
    guard operands.count == 1 else { fail("rm NAME", 1) }
    let name = checkName(operands[0])
    check(request(.delete) { p in setName(&p, name) }, "rm \(name)")
    print("deleted \(name) and its older versions")

case "format":
    guard confirmed else { fail("format wipes every file on the keyboard; add --yes", 1) }
    let r = request(.format) { p in put32(&p, 6, 0x57495045) } // "WIPE"
    check(r, "format")
    print("formatted")

case "sync-fail":
    _ = request(.syncBegin) { p in put32(&p, 6, 4096) }
    print("sync started; failing it in 3 s")
    let until = Date().addingTimeInterval(3)
    while Date() < until { CFRunLoopRunInMode(CFRunLoopMode.defaultMode, 0.05, true) }
    _ = request(.syncEnd) { p in p[6] = 1 }
    print("sync reported failed")

default:
    fail("unknown command \(command); see the top of this script", 1)
}
