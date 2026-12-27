#!/usr/bin/env python3
"""compile the loader that writes the other half's flash (build-and-flash.md, "The fast loader") into the firmware's source.

    python3 tools/rom-loader.py           # compile keymaps/christrotter/rom_loader/loader.c into blob.h beside it
    python3 tools/rom-loader.py --check   # only say whether blob.h is of the source that's there (no compiler needed)

the loader runs from the other half's ram, so it can't be an ordinary part of the firmware: it's linked to its own
address, and the firmware carries it as bytes. blob.h is committed, with a checksum of the source it was made from, and
the build's checks fail when that isn't the source that's there.

exit codes: 0 written or current; 1 bad argument; 2 the compiler is missing or failed; 3 the loader isn't as it has to
be (nothing written); 4 --check and blob.h is of other source
"""

import argparse
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent / "keymaps/christrotter/rom_loader"
SOURCES = ["protocol.h", "loader.c", "loader.ld"]
BLOB = HERE / "blob.h"
QMK_BIN = Path.home() / "Library/Application Support/qmk/bin"
START, STACK_TOP = 0x20010000, 0x20014000
MOST = 4096  # bytes: it goes over at 115200 baud, so each KB takes 0.2 s
FLAGS = "-mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -std=gnu11 -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -Wall -Wextra -Werror".split()


def source_key():
    whole = hashlib.sha256(" ".join(FLAGS).encode())
    for name in SOURCES:
        whole.update((HERE / name).read_bytes())
    return whole.hexdigest()[:16]


def blob_key():
    found = re.search(r"source ([0-9a-f]{16})", BLOB.read_text()) if BLOB.exists() else None
    return found.group(1) if found else None


def tool(name):
    path = shutil.which(name, path=os.environ["PATH"] + os.pathsep + str(QMK_BIN))
    if not path:
        print(f"{name} isn't there: it comes with qmk's toolchain", file=sys.stderr)
        sys.exit(2)
    return path


def main():
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--check", action="store_true")
    check = options.parse_args().check
    key = source_key()
    if check:
        if blob_key() == key:
            print("rom_loader/blob.h is of the source that's there")
            return 0
        print("rom_loader/blob.h isn't of the source that's there: run tools/rom-loader.py")
        return 4

    with tempfile.TemporaryDirectory() as folder:
        elf, image = Path(folder) / "loader.elf", Path(folder) / "loader.bin"
        script = f"-Wl,-T,{HERE / 'loader.ld'},--build-id=none,--fatal-warnings"
        for command in (
            [tool("arm-none-eabi-gcc"), *FLAGS, script, str(HERE / "loader.c"), "-o", str(elf)],
            [tool("arm-none-eabi-objcopy"), "-O", "binary", "-j", ".text", str(elf), str(image)],
        ):
            if subprocess.run(command).returncode:
                return 2
        code = image.read_bytes()

    stack, entry = struct.unpack_from("<II", code)
    if stack != STACK_TOP or not entry & 1 or not START < entry < START + len(code) or len(code) > MOST or len(code) % 4:
        print(f"the loader is wrong: {len(code)} bytes, stack 0x{stack:08x}, entry 0x{entry:08x}", file=sys.stderr)
        return 3
    rows = "\n".join("    " + " ".join(f"0x{b:02X}," for b in code[at : at + 16]) for at in range(0, len(code), 16))
    BLOB.write_text(
        "// made by tools/rom-loader.py from loader.c, loader.ld and protocol.h: don't edit it\n"
        f"// source {key}\n\n"
        "#pragma once\n\n"
        "#include <stdint.h>\n\n"
        f"#define ROM_LOADER_ADDR 0x{START:08X}u\n\n"
        f"static const uint8_t rom_loader[{len(code)}] = {{\n{rows}\n}};\n"
    )
    print(f"{BLOB.name}: {len(code)} bytes, source {key}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
