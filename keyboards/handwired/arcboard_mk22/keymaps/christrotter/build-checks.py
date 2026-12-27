#!/usr/bin/env python3
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
"""The build's checks (build-and-flash.md, "The checks"), run by build.sh around the compile, like a pre-commit hook.

Each check prints one line: PASS, INFO (noted only, e.g. uncommitted changes), WARN (the build goes on; the menu-bar
app asks before flashing it) or FAIL (the build stops and nothing is archived). Their results go into the archived
build's sidecar, <name>.json, beside its .uf2 and .elf in the firmware history, with what the flash needs to know: the
version, the image's length and crc (what each half reports over _FIRMWARE), the settings schema read out of the .elf,
and the split fingerprint.

  build-checks.py pre --out <results.json> --history <dir>
      before the compile: the factory layers' way out, release.md, VERSION against the archive, uncommitted changes
  build-checks.py post --pre <results.json> --elf <elf> --uf2 <uf2> --history <dir> --out <sidecar.json> [--lint PASS|FAIL]
      after it: size, the settings schema against the last archived build's, and the sidecar
  build-checks.py show <sidecar.json>
      a sidecar's checks again

Exit codes: 0 no failures, 1 a check failed, 2 couldn't run.
"""

import argparse
import datetime
import json
import re
import struct
import subprocess
import sys
import zlib
from pathlib import Path

KEYMAP = Path(__file__).resolve().parent
KEYBOARD = KEYMAP.parent.parent

FLASH_LIMIT = 0.90  # of program flash; a build over this fails
HEAP_FLOOR = 8 * 1024  # bytes of ChibiOS heap (RAM nothing else claimed) a build must leave
SIDECAR_FORMAT = 1
BLOCK_NAMES = {0: "qmk", 1: "kb", 2: "user"}


class Checks:
    def __init__(self, results=None):
        self.results = list(results or [])

    def add(self, name, result, message):
        self.results.append({"check": name, "result": result, "message": message})
        print(f"{result:<5} {name}: {message}", flush=True)

    def passed(self, name, message):
        self.add(name, "PASS", message)

    def info(self, name, message):
        self.add(name, "INFO", message)

    def warn(self, name, message):
        self.add(name, "WARN", message)

    def fail(self, name, message):
        self.add(name, "FAIL", message)

    @property
    def failed(self):
        return any(r["result"] == "FAIL" for r in self.results)


# ---- the .elf, read without any library: the section headers and the symbol table are all that's needed


class Elf:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        d = self.data
        if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
            raise ValueError(f"{path} isn't a 32-bit little-endian ELF")
        shoff = struct.unpack_from("<I", d, 0x20)[0]
        shnum, shstrndx = struct.unpack_from("<HH", d, 0x30)
        self.sections = [struct.unpack_from("<IIIIIIIIII", d, shoff + i * 40) for i in range(shnum)]
        self.symbols = {}
        for sec in self.sections:
            if sec[1] != 2:  # SHT_SYMTAB
                continue
            strtab = self.sections[sec[6]]
            for off in range(sec[4], sec[4] + sec[5], 16):
                name, value, size, info, other, shndx = struct.unpack_from("<IIIBBH", d, off)
                start = strtab[4] + name
                self.symbols[d[start : d.index(b"\0", start)].decode()] = (value, size)

    def symbol(self, name):
        if name not in self.symbols:
            raise KeyError(f"symbol {name} not in the .elf")
        return self.symbols[name]

    def read(self, addr, n):
        for sec in self.sections:
            sh_type, sh_addr, sh_offset, sh_size = sec[1], sec[3], sec[4], sec[5]
            if sh_type == 1 and sh_addr <= addr and addr + n <= sh_addr + sh_size:  # SHT_PROGBITS
                return self.data[sh_offset + addr - sh_addr : sh_offset + addr - sh_addr + n]
        raise ValueError(f"0x{addr:08x} isn't in a loaded section")


def uf2_image(path):
    """The .uf2's payload as {address: bytes}, flattened from its first block's address, and its family."""
    data = Path(path).read_bytes()
    blocks, families = {}, set()
    for off in range(0, len(data), 512):
        m0, m1, flags, addr, size, _, _, family = struct.unpack_from("<IIIIIIII", data, off)
        if m0 != 0x0A324655 or m1 != 0x9E5D5157:
            raise ValueError(f"{path}: block at {off} isn't a UF2 block")
        if flags & 0x2000:
            families.add(family)
        blocks[addr] = data[off + 32 : off + 32 + size]
    base = min(blocks)
    image = bytearray()
    for addr in sorted(blocks):
        if addr != base + len(image):
            raise ValueError(f"{path}: gap before 0x{addr:08x}")
        image += blocks[addr]
    return base, bytes(image), families


def read_schema(elf):
    addr, size = elf.symbol("settings_schema")
    count = elf.read(elf.symbol("settings_schema_count")[0], 1)[0]
    total = struct.unpack("<H", elf.read(elf.symbol("settings_size")[0], 2))[0]
    if size != count * 24:
        raise ValueError(f"settings_schema is {size} bytes for {count} fields; settings_field_t isn't 24 bytes")
    fields = []
    for i in range(count):
        name, offset, fsize, block, fmt = struct.unpack("<16sHBBI", elf.read(addr + i * 24, 24))
        fields.append({"name": name.rstrip(b"\0").decode(), "offset": offset, "size": fsize, "block": block, "format": fmt})
    return {"size": total, "fields": fields}


# ---- the history


# beside each build's sidecar, build.sh also keeps the layers it was built from (<name>.layers.json, .layer-names.json)
NOT_SIDECARS = (".layers.json", ".layer-names.json")


def sidecars(history):
    if not history or not Path(history).is_dir():
        return []
    return sorted(p for p in Path(history).glob("*.json") if not p.name.endswith(NOT_SIDECARS))


def version_tuple(text):
    try:
        return tuple(int(p) for p in text.split("."))
    except ValueError:
        return None


def git(*args):
    try:
        return subprocess.run(["git", "-C", str(KEYBOARD), *args], capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


# ---- pre


def reaches_mgmt(cell):
    """layers_run.c's reaches_mgmt, on a layers.json cell."""
    if re.search(r"\bQK_BOOT\b", cell):
        return True
    return re.search(r"\b(MO|TG|TO|OSL|TT|LM|LT)\s*\(\s*_MGMT\b", cell) is not None


def check_pre(args):
    checks = Checks()

    # the factory layers (the board template, board-templates.md) alone must have a way out, as layers_run.c's
    # has_way_out checks with the overlay over them
    template = KEYBOARD / "board-templates" / "arcboard-mk22" / "template.json"
    try:
        layers = json.loads(template.read_text())["layers"]
        way_out = [layer["name"] for layer in layers if not layer.get("host") for row in layer["keys"] for cell in row if reaches_mgmt(cell)]
        if way_out:
            checks.passed("layers", f"QK_BOOT or a way to _MGMT on {', '.join(sorted(set(way_out)))}")
        else:
            checks.fail("layers", "no key on any layer is QK_BOOT or reaches _MGMT: this firmware would lock you out")
    except (OSError, ValueError, KeyError, TypeError) as e:
        checks.fail("layers", f"template.json: {e}")

    # the fast loader is compiled apart from the firmware, so its bytes could be of older source
    loader = subprocess.run([sys.executable, str(KEYBOARD / "tools/rom-loader.py"), "--check"], capture_output=True, text=True)
    (checks.fail if loader.returncode else checks.passed)("fast loader", (loader.stdout or loader.stderr).strip())

    version = (KEYBOARD / "VERSION").read_text().strip()
    if version_tuple(version) is None:
        checks.fail("version", f"VERSION is {version!r}, not major.minor.patch")
    else:
        release = (KEYBOARD / "release.md").read_text()
        if re.search(r"^### " + re.escape(version) + r"\b", release, re.M):
            checks.passed("release notes", f"release.md has {version}")
        else:
            checks.fail("release notes", f"release.md has no '### {version}' section: add one (claude-tools/bump-version.sh bumps VERSION)")

        head = git("rev-parse", "--short", "HEAD")
        dirty = bool(git("status", "--porcelain", "--", "."))
        older = []
        for path in sidecars(args.history):
            try:
                side = json.loads(path.read_text())
            except (OSError, ValueError):
                continue
            v = version_tuple(side.get("version", ""))
            if v and v > version_tuple(version):
                older.append(f"{side['version']} ({path.stem})")
            elif side.get("version") == version and not dirty and not side.get("dirty") and side.get("git") not in (None, head):
                checks.warn("version", f"{version} was already built from {side.get('git')}: bump VERSION if the firmware changed since")
                break
        else:
            if older:
                checks.warn("version", f"{version} is older than an archived build, {older[-1]}: building an old checkout?")
            else:
                checks.passed("version", version)

        if dirty:
            checks.info("uncommitted", "the keyboard folder has uncommitted changes; the build is marked +dirty")
        else:
            checks.passed("uncommitted", f"built from {head}")

    Path(args.out).write_text(json.dumps(checks.results))
    return 1 if checks.failed else 0


# ---- post


def compare_settings(checks, new, old, old_name):
    """The settings schema against the last archived build's: what a flash from that build to this one does."""
    by_name = {f["name"]: f for f in new["fields"]}
    old_by = {f["name"]: f for f in old["fields"]}
    notes, failed = [], False

    def field(fields, name):
        return fields.get(name, {})

    qmk_reset = field(by_name, "magic").get("format") != field(old_by, "magic").get("format")
    user_reset = field(by_name, "user_version").get("format") != field(old_by, "user_version").get("format")
    for f in old["fields"]:
        if f["format"] == 0:
            continue
        n = by_name.get(f["name"])
        moved = n is None or n["offset"] != f["offset"] or n["size"] != f["size"]
        reformatted = n is not None and n["format"] != f["format"]
        block = BLOCK_NAMES.get(f["block"], f["block"])
        if f["name"] in ("magic", "user_version"):
            continue
        if f["block"] == 0:
            if moved and not qmk_reset:
                checks.fail("settings layout", f"qmk's {f['name']} moved or went without a new magic number: QMK would read it wrong")
                failed = True
            elif reformatted and not qmk_reset:
                checks.warn("settings layout", f"what qmk's {f['name']} means changed (its typedef{', or which rgb effects are enabled' if f['name'] == 'rgb_matrix' else ''}): the flash carries it over or resets it")
                notes.append(f["name"])
        elif f["block"] == 1:
            if moved or reformatted:
                checks.fail("settings layout", f"the kb word's {f['name']} changed, and the kb word has no version: add a new field instead")
                failed = True
        elif f["block"] == 2 and (moved or reformatted) and not user_reset:
            checks.fail("settings layout", f"user setting {f['name']} changed without a new EECONFIG_USER_DATA_VERSION: bump it in the keymap's config.h")
            failed = True
    added = [f["name"] for f in new["fields"] if f["name"] not in old_by and f["format"] != 0]
    if failed:
        return
    if qmk_reset:
        checks.warn("settings layout", f"qmk's settings format changed since {old_name}: QMK resets its settings at boot; the flash carries them over")
    if user_reset:
        checks.warn("settings layout", f"EECONFIG_USER_DATA_VERSION changed since {old_name}: QMK resets the user settings at boot; the flash carries them over")
    if not (qmk_reset or user_reset or notes):
        extra = f"; new: {', '.join(added)}" if added else ""
        checks.passed("settings layout", f"stored the same way as {old_name}{extra}")


def check_post(args):
    pre = json.loads(Path(args.pre).read_text()) if args.pre and Path(args.pre).exists() else []
    checks = Checks()
    for r in pre:
        checks.results.append(r)
    if args.lint:
        (checks.passed if args.lint == "PASS" else checks.fail)("lint", "qmk lint " + ("passed" if args.lint == "PASS" else "failed"))
    checks.passed("compile", "no warnings (-Werror) and every _Static_assert held")

    sidecar = {"format": SIDECAR_FORMAT, "built": datetime.datetime.now().astimezone().isoformat(timespec="seconds")}
    try:
        elf = Elf(args.elf)
        base = elf.symbol("__flash0_base__")[0]
        end = elf.symbol("__flash0_free__")[0]
        size = elf.symbol("__flash0_size__")[0]
        length = end - base
        used = length / size
        (checks.passed if used <= FLASH_LIMIT else checks.fail)("flash size", f"{length // 1024} KB of {size // 1024} KB ({used:.0%}; limit {FLASH_LIMIT:.0%})")
        heap = elf.symbol("__heap_end__")[0] - elf.symbol("__heap_base__")[0]
        (checks.passed if heap >= HEAP_FLOOR else checks.fail)("ram", f"{heap // 1024} KB left for the heap (floor {HEAP_FLOOR // 1024} KB)")

        ubase, image, families = uf2_image(args.uf2)
        if ubase != base or len(image) < length:
            checks.fail("image", f"the .uf2 starts at 0x{ubase:08x} with {len(image)} bytes; the .elf's image is 0x{base:08x}, {length} bytes")
        elif families != {0x57755A57}:
            checks.fail("image", f"the .uf2's family is {', '.join(hex(f) for f in families)}, not the STM32F4's 0x57755a57")
        else:
            checks.passed("image", f"0x{base:08x}, {length} bytes, STM32F4")
        crc = zlib.crc32(image[:length])
        sidecar["image"] = {"base": base, "length": length, "crc": f"0x{crc:08x}"}

        schema = read_schema(elf)
        sidecar["settings"] = schema
        previous = None
        for path in reversed(sidecars(args.history)):
            if path.resolve() == Path(args.out).resolve():
                continue
            try:
                side = json.loads(path.read_text())
            except (OSError, ValueError):
                continue
            if "settings" in side:
                previous = (side, path.stem)
                break
        if previous:
            compare_settings(checks, schema, previous[0]["settings"], previous[1])
        else:
            checks.passed("settings layout", "no earlier build with a settings schema to compare against")
        fingerprint = None
        for line in subprocess.run([sys.executable, str(KEYMAP / "build_info.py")], capture_output=True, text=True).stdout.splitlines():
            if line.startswith("SPLIT_FINGERPRINT "):
                fingerprint = line.split()[1]
        sidecar["split_fingerprint"] = fingerprint
        if previous and previous[0].get("split_fingerprint") and fingerprint != previous[0]["split_fingerprint"]:
            checks.warn("split link", f"changed since {previous[1]}: a half on that build won't talk to one on this, so flash both")
        else:
            checks.passed("split link", "unchanged" if previous else "nothing earlier to compare against")
    except (OSError, ValueError, KeyError) as e:
        checks.fail("build output", str(e))

    sidecar["version"] = (KEYBOARD / "VERSION").read_text().strip()
    sidecar["git"] = git("rev-parse", "--short", "HEAD")
    sidecar["dirty"] = bool(git("status", "--porcelain", "--", "."))
    sidecar["checks"] = checks.results
    Path(args.out).write_text(json.dumps(sidecar, indent=2) + "\n")
    return 1 if checks.failed else 0


def show(args):
    side = json.loads(Path(args.sidecar).read_text())
    for r in side.get("checks", []):
        print(f"{r['result']:<5} {r['check']}: {r['message']}")
    return 1 if any(r["result"] == "FAIL" for r in side.get("checks", [])) else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("pre")
    p.add_argument("--out", required=True)
    p.add_argument("--history")
    p = sub.add_parser("post")
    p.add_argument("--pre")
    p.add_argument("--elf", required=True)
    p.add_argument("--uf2", required=True)
    p.add_argument("--history")
    p.add_argument("--out", required=True)
    p.add_argument("--lint", choices=["PASS", "FAIL"])
    p = sub.add_parser("show")
    p.add_argument("sidecar")
    args = parser.parse_args()
    try:
        return {"pre": check_pre, "post": check_post, "show": show}[args.command](args)
    except Exception as e:  # noqa: BLE001 - a crash here must read as "couldn't run", not as a pass
        print(f"ERROR build-checks.py {args.command}: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
