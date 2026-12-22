#!/usr/bin/env python3
"""cut a firmware build's .bin out of its archived .uf2, for writing over dfu (bootloader.md, "How a run goes").

    python3 tools/firmware-bin.py                 # the current build (firmware-history/current)
    python3 tools/firmware-bin.py PATH.uf2        # an archived build; its sidecar PATH.json must be beside it
    --out PATH   where to write the .bin (default: a new temporary folder; builds are never kept in a repo)
    --json       print what was written as the last line, for the menu-bar app

the .uf2 pads its last block with 0xff, so the image's real length and crc come from the build's sidecar (build.sh
writes it). every block is checked (magic numbers, the stm32f4 family, numbering, main flash), the blocks must make one
run of bytes from the sidecar's base, and the cut image must match the sidecar's length and crc-32 and have sane
vectors, or nothing is written.

exit codes: 0 written; 1 bad argument, or no .uf2 or sidecar; 2 the .uf2 isn't a valid stm32f4 image;
3 the image doesn't match its sidecar
"""

import argparse
import json
import struct
import sys
import tempfile
import zlib
from pathlib import Path

HISTORY = Path.home() / "git/keyboards/qmk_userspace/firmware-history"
APP_START = 0x08010000  # where the firmware starts, after tinyuf2's 64 KB (build-and-flash.md, "Image")
FLASH_END = 0x08100000  # the f407's 1 MB of flash
SRAM = (0x20000000, 0x20020000)  # where the initial stack pointer must be
FAMILY_STM32F4 = 0x57755A57

UF2_MAGIC = (0x0A324655, 0x9E5D5157, 0x0AB16F30)  # start 0, start 1, end
UF2_BLOCK = 512
UF2_NOT_MAIN_FLASH = 0x00000001
UF2_FAMILY_PRESENT = 0x00002000


class Fail(Exception):
    def __init__(self, code, msg):
        super().__init__(msg)
        self.code = code


def blocks(data):
    """each main-flash block's (address, payload), checked"""
    if not data or len(data) % UF2_BLOCK:
        raise Fail(2, "not a whole number of %d-byte uf2 blocks (%d bytes)" % (UF2_BLOCK, len(data)))
    count = len(data) // UF2_BLOCK
    out = []
    for i in range(count):
        b = data[i * UF2_BLOCK:(i + 1) * UF2_BLOCK]
        m0, m1, flags, addr, size, num, total, family = struct.unpack("<8I", b[:32])
        (mend,) = struct.unpack("<I", b[508:512])
        if (m0, m1, mend) != UF2_MAGIC:
            raise Fail(2, "block %d: not a uf2 block" % i)
        if num != i or total != count:
            raise Fail(2, "block %d: numbered %d of %d, expected %d of %d" % (i, num, total, i, count))
        if not flags & UF2_FAMILY_PRESENT or family != FAMILY_STM32F4:
            raise Fail(2, "block %d: not for the stm32f4 (flags 0x%08x, family 0x%08x)" % (i, flags, family))
        if size > 476:
            raise Fail(2, "block %d: payload of %d bytes" % (i, size))
        if flags & UF2_NOT_MAIN_FLASH:
            continue
        out.append((addr, b[32:32 + size]))
    return out


def cut(data, base, length):
    """the blocks as one run of bytes from base, cut to length; refuses gaps, overlaps and anything outside"""
    run = bytearray()
    for addr, payload in sorted(blocks(data)):
        if addr != base + len(run):
            raise Fail(2, "the blocks aren't one run from 0x%08x: block at 0x%08x, expected 0x%08x"
                       % (base, addr, base + len(run)))
        run += payload
    if length > len(run):
        raise Fail(3, "the sidecar says %d bytes; the .uf2 holds %d" % (length, len(run)))
    if any(b != 0xFF for b in run[length:]):
        raise Fail(3, "bytes past the sidecar's length (%d) aren't padding" % length)
    return bytes(run[:length])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("uf2", nargs="?", help="an archived .uf2 (default: the current build)")
    ap.add_argument("--out", help="where to write the .bin (default: a new temporary folder)")
    ap.add_argument("--json", action="store_true", help="print what was written as the last line")
    a = ap.parse_args()

    if a.uf2:
        uf2 = Path(a.uf2).expanduser()
    else:
        cur = HISTORY / "current"
        if not cur.exists():
            raise Fail(1, "no %s: build first (./build.sh build)" % cur)
        uf2 = HISTORY / cur.read_text().strip()
    side_path = uf2.with_suffix(".json")
    if not uf2.is_file():
        raise Fail(1, "no .uf2 at %s" % uf2)
    if not side_path.is_file():
        raise Fail(1, "no sidecar at %s (builds archived before 5.12.0 have none)" % side_path)

    side = json.loads(side_path.read_text())
    img = side.get("image") or {}
    try:
        base, length, crc = int(img["base"]), int(img["length"]), int(str(img["crc"]), 16)
    except (KeyError, ValueError) as e:
        raise Fail(1, "the sidecar has no usable image base, length and crc: %s" % e)
    if base != APP_START:
        raise Fail(3, "the sidecar's base is 0x%08x, not 0x%08x" % (base, APP_START))
    if base + length > FLASH_END:
        raise Fail(3, "%d bytes from 0x%08x run past the end of flash" % (length, base))

    image = cut(uf2.read_bytes(), base, length)
    got = zlib.crc32(image) & 0xFFFFFFFF
    if got != crc:
        raise Fail(3, "crc-32 0x%08x, the sidecar says 0x%08x" % (got, crc))
    sp, reset = struct.unpack("<II", image[:8])
    if not (SRAM[0] < sp <= SRAM[1] and reset & 1 and base <= (reset & ~1) < base + length):
        raise Fail(3, "vectors aren't sane: stack 0x%08x, reset 0x%08x" % (sp, reset))

    out = Path(a.out).expanduser() if a.out else Path(tempfile.mkdtemp(prefix="firmware-bin-")) / (uf2.stem + ".bin")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(image)
    print("written: %s (%s, %d bytes from 0x%08x, crc 0x%08x)" % (out, side.get("version", "?"), length, base, crc))
    if a.json:
        print(json.dumps({"bin": str(out), "uf2": str(uf2), "version": side.get("version"), "git": side.get("git"),
                          "dirty": side.get("dirty"), "base": base, "length": length, "crc": "0x%08x" % crc}))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Fail as e:
        print("ERROR:", e, file=sys.stderr)
        sys.exit(e.code)
