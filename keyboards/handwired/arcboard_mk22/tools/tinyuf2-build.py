#!/usr/bin/env python3
"""build tinyuf2 for this board from the user's fork, check the image, and archive it (bootloader.md, "Building tinyuf2").

    python3 tools/tinyuf2-build.py            # build if the fork changed since the archived build, else say it's current
    python3 tools/tinyuf2-build.py --status   # only say whether the archived build is current; builds nothing
    python3 tools/tinyuf2-build.py --force    # build even if current
    --repo PATH   the fork (default $TINYUF2_REPO, else ~/git/tinyuf2)
    --json        print the archived build's sidecar as the last line, for the menu-bar app

the build runs in a fresh temporary folder, so it leaves nothing in the fork but what tinyuf2's own setup puts there
(its submodules and lib/mcu, both ignored by the fork's git). the archive is firmware-history/bootloader/, which that
folder's .gitignore keeps out of git. builds are never committed.

whether a build is current is the source key: the fork's commit, its uncommitted and untracked changes, its submodules'
and dependencies' commits and changes, the compiler's version and this script's format. any change means a rebuild.

exit codes: 0 built and archived, or already current; 1 bad argument or no fork; 2 setup or build failed;
3 a check failed (nothing archived); 4 --status and the archived build isn't current
"""

import argparse
import ast
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

FORMAT = 1  # the sidecar's format, and part of the source key
BOARD = "arcboard_mk22"
PORT = "stm32f4"
BOARD_ID = "STM32F407-ArcBoard"  # UF2_BOARD_ID in the board's board.h
SUBMODULES = ("lib/tinyusb", "lib/uf2")  # the ones the stm32f4 port builds with
FLASH_BASE = 0x08000000
APP_START = 0x08010000  # where the firmware starts (build-and-flash.md, "Image"); tinyuf2 must jump there
BOOT_MAX = 0x8000 - 0x400  # tinyuf2's region: up to its 1 KB config at 0x08007c00 (stm32f4_boot.ld)
SRAM = (0x20000000, 0x20020000)  # the f407's 128 KB of sram, where the initial stack pointer must be
HISTORY_KEEP = 20  # archived builds kept; older ones are deleted, never the current one

HOME = Path.home()
QMK_BIN = HOME / "Library/Application Support/qmk/bin"
ARCHIVE = HOME / "git/keyboards/qmk_userspace/firmware-history/bootloader"


class Fail(Exception):
    def __init__(self, code, msg):
        super().__init__(msg)
        self.code = code


def run(cmd, cwd, env=None, check=True):
    r = subprocess.run(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = r.stdout.decode("utf-8", "replace")
    if check and r.returncode != 0:
        raise Fail(2, "failed: %s\n%s" % (" ".join(cmd), out.strip()))
    return out


def git(repo, *args, check=True):
    return run(["git", "-C", str(repo)] + list(args), cwd=repo, check=check)


def toolchain_env():
    # make splits a CROSS_COMPILE path at the space in "Application Support", so the compiler goes on PATH instead
    env = dict(os.environ)
    env["PATH"] = str(QMK_BIN) + os.pathsep + env.get("PATH", "")
    return env


def compiler_version(env):
    if not (QMK_BIN / "arm-none-eabi-gcc").exists():
        raise Fail(2, "no arm-none-eabi-gcc in %s (qmk's toolchain)" % QMK_BIN)
    return run(["arm-none-eabi-gcc", "--version"], cwd=HOME, env=env).splitlines()[0].strip()


def pinned_deps(repo):
    # get_deps.py's pinned commits for this board's family, e.g. {'lib/mcu/st/cmsis_device_f4': '2615e8...'}
    out = run([sys.executable, "-I", "tools/get_deps.py", "--board", BOARD, "--print"], cwd=repo)
    return ast.literal_eval(out.strip().splitlines()[-1])


def head_of(path):
    if not (path / ".git").exists():
        return None
    return git(path, "rev-parse", "HEAD", check=False).strip() or None


def setup(repo):
    """the submodules and dependencies at their pinned commits. touches only what's missing or behind: get_deps.py
    resets every dependency it's run on, and reports success even when a clone fails, so it's checked after"""
    status = git(repo, "submodule", "status", *SUBMODULES)
    if any(line.startswith("-") for line in status.splitlines()):
        print("setup: fetching submodules", ", ".join(SUBMODULES))
        git(repo, "submodule", "update", "--init", *SUBMODULES)
    deps = pinned_deps(repo)
    behind = [d for d, c in deps.items() if head_of(repo / d) != c]
    if behind:
        print("setup: fetching", ", ".join(behind))
        run([sys.executable, "-I", "tools/get_deps.py", "--board", BOARD], cwd=repo)
        still = [d for d, c in deps.items() if head_of(repo / d) != c]
        if still:
            raise Fail(2, "setup: not at their pinned commits after get_deps.py: " + ", ".join(still))
    return deps


def changes(repo):
    """a hash of everything uncommitted in a repo: tracked changes and untracked files, gitignored ones left out;
    None for one that isn't there yet (a dependency not fetched)"""
    if not (repo / ".git").exists():
        return None
    h = hashlib.sha256()
    h.update(git(repo, "diff", "HEAD", "--binary").encode())
    untracked = git(repo, "ls-files", "--others", "--exclude-standard", "-z").split("\0")
    for name in sorted(n for n in untracked if n):
        h.update(name.encode() + b"\0")
        p = repo / name
        if p.is_file():
            h.update(p.read_bytes())
    return h.hexdigest()


def source_key(repo, deps, compiler):
    parts = {
        "format": FORMAT,
        "board": BOARD,
        "commit": git(repo, "rev-parse", "HEAD").strip(),
        "changes": changes(repo),
        "compiler": compiler,
        "submodules": {s: [head_of(repo / s), changes(repo / s)] for s in SUBMODULES},
        "deps": {d: [head_of(repo / d), changes(repo / d)] for d in sorted(deps)},
    }
    return hashlib.sha256(json.dumps(parts, sort_keys=True).encode()).hexdigest(), parts


def current_sidecar():
    cur = ARCHIVE / "current"
    if not cur.exists():
        return None
    stem = cur.read_text().strip()
    side = ARCHIVE / (stem + ".json")
    if not side.exists() or not (ARCHIVE / (stem + ".bin")).exists():
        return None
    return json.loads(side.read_text())


def board_define(repo, name):
    # a #define from the board's board.h, or a -D in its board.mk; None if neither sets it
    bdir = repo / "ports" / PORT / "boards" / BOARD
    m = re.search(r"^\s*#\s*define\s+%s\s+(\S+)" % name, (bdir / "board.h").read_text(), re.M)
    if m:
        return m.group(1)
    m = re.search(r"-D%s=(\S+)" % name, (bdir / "board.mk").read_text())
    return m.group(1) if m else None


def checks(repo, image):
    """each check is [name, PASS or FAIL, detail], as build.sh's are"""
    out = []

    ok = len(image) <= BOOT_MAX
    out.append(["size", "PASS" if ok else "FAIL", "%d of %d bytes" % (len(image), BOOT_MAX)])

    sp, reset = struct.unpack("<II", image[:8])
    ok = SRAM[0] < sp <= SRAM[1] and reset & 1 and FLASH_BASE <= (reset & ~1) < FLASH_BASE + len(image)
    out.append(["vectors", "PASS" if ok else "FAIL", "stack 0x%08x, reset 0x%08x" % (sp, reset)])

    ok = ("Board-ID: " + BOARD_ID).encode() in image
    out.append(["board", "PASS" if ok else "FAIL", BOARD_ID if ok else "no 'Board-ID: %s' in the image" % BOARD_ID])

    m = re.search(r"^\s*#\s*define\s+BOARD_FLASH_APP_START\s+(\S+)", (repo / "ports" / PORT / "boards.h").read_text(), re.M)
    start = int(m.group(1), 0) if m else None
    ok = start == APP_START
    out.append(["app start", "PASS" if ok else "FAIL",
                "0x%08x" % start if start is not None else "BOARD_FLASH_APP_START not found in boards.h"])

    # write protection on tinyuf2's sectors would make the next upgrade fail until the option bytes are changed
    # (bootloader.md, "Can a half be bricked?"); unset means src/board_api.h's 0
    prot = board_define(repo, "TINYUF2_PROTECT_BOOTLOADER") or "0"
    ok = prot == "0"
    out.append(["protection", "PASS" if ok else "FAIL", "TINYUF2_PROTECT_BOOTLOADER %s" % prot])
    return out


def version_of(image):
    m = re.search(rb"TinyUF2 Bootloader ([ -~]+)", image)
    return m.group(1).decode().strip() if m else None


def build(repo, env):
    # tinyuf2 compiles __DATE__ and __TIME__ into its drive's file dates (src/compile_date.h), so each build would
    # differ. gcc takes them from SOURCE_DATE_EPOCH when it's set: the commit's time makes the same source give the
    # same image, byte for byte
    env = dict(env, SOURCE_DATE_EPOCH=git(repo, "log", "-1", "--format=%ct").strip())
    with tempfile.TemporaryDirectory(prefix="tinyuf2-build-") as tmp:
        out = Path(tmp) / BOARD
        print("build: make BOARD=%s in %s" % (BOARD, repo / "ports" / PORT))
        log = run(["make", "BOARD=" + BOARD, "BUILD=" + str(out), "all"], cwd=repo / "ports" / PORT, env=env)
        sizes = [l for l in log.splitlines() if re.match(r"\s+(RAM|FLASH|CONFIG):", l)]
        for l in sizes:
            print("      " + l.strip())
        name = "tinyuf2-" + BOARD
        image, elf = out / (name + ".bin"), out / (name + ".elf")
        if not image.exists() or not elf.exists():
            raise Fail(2, "build: no %s.bin or .elf in %s\n%s" % (name, out, log.strip()))
        return image.read_bytes(), elf.read_bytes()


def archive(image, elf, side):
    ARCHIVE.mkdir(parents=True, exist_ok=True)
    stem = "%s_tinyuf2_%s" % (time.strftime("%Y%m%d-%H%M%S"), side["describe"])
    (ARCHIVE / (stem + ".bin")).write_bytes(image)
    (ARCHIVE / (stem + ".elf")).write_bytes(elf)
    side["name"] = stem
    (ARCHIVE / (stem + ".json")).write_text(json.dumps(side, indent=2) + "\n")
    (ARCHIVE / "current").write_text(stem + "\n")
    stems = sorted(p.stem for p in ARCHIVE.glob("*_tinyuf2_*.json"))
    for old in stems[: max(0, len(stems) - HISTORY_KEEP)]:
        if old != stem:
            for ext in (".bin", ".elf", ".json"):
                (ARCHIVE / (old + ext)).unlink(missing_ok=True)
    return stem


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--repo", default=os.environ.get("TINYUF2_REPO", str(HOME / "git/tinyuf2")))
    ap.add_argument("--force", action="store_true", help="build even if the archived build is current")
    ap.add_argument("--status", action="store_true", help="only say whether the archived build is current")
    ap.add_argument("--json", action="store_true", help="print the archived build's sidecar as the last line")
    a = ap.parse_args()
    if a.force and a.status:
        raise Fail(1, "--force and --status don't go together")

    repo = Path(a.repo).expanduser().resolve()
    if not (repo / ".git").exists():
        raise Fail(1, "no git repo at %s (--repo, or $TINYUF2_REPO)" % repo)
    if not (repo / "ports" / PORT / "boards" / BOARD).is_dir():
        raise Fail(1, "%s has no ports/%s/boards/%s" % (repo, PORT, BOARD))

    env = toolchain_env()
    compiler = compiler_version(env)
    deps = pinned_deps(repo) if a.status else setup(repo)
    key, parts = source_key(repo, deps, compiler)
    cur = current_sidecar()
    is_current = cur is not None and cur.get("source_key") == key

    if a.status or (is_current and not a.force):
        if is_current:
            print("current: %s (%s)" % (cur["name"], cur["version"]))
        else:
            print("not current: %s" % ("no archived build" if cur is None else "the fork changed since " + cur["name"]))
        if a.json and cur is not None:
            print(json.dumps(dict(cur, current=is_current)))
        return 0 if is_current else 4

    image, elf = build(repo, env)
    results = checks(repo, image)
    for name, res, detail in results:
        print("%s: %s (%s)" % (res, name, detail))
    if any(res == "FAIL" for _, res, _ in results):
        raise Fail(3, "a check failed: nothing archived")

    describe = git(repo, "describe", "--dirty", "--always", "--tags").strip()
    side = {
        "format": FORMAT,
        "built": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
        "board": BOARD,
        "board_id": BOARD_ID,
        "repo": str(repo),
        "remote": git(repo, "remote", "get-url", "origin", check=False).strip() or None,
        "branch": git(repo, "rev-parse", "--abbrev-ref", "HEAD").strip(),
        "commit": parts["commit"],
        "describe": describe,
        "dirty": parts["changes"] != hashlib.sha256(b"").hexdigest(),
        "version": version_of(image),
        "submodules": {s: v[0] for s, v in parts["submodules"].items()},
        "deps": {d: v[0] for d, v in parts["deps"].items()},
        "compiler": compiler,
        "source_date_epoch": int(git(repo, "log", "-1", "--format=%ct").strip()),
        "image": {"base": FLASH_BASE, "length": len(image), "crc": "0x%08x" % (zlib.crc32(image) & 0xFFFFFFFF),
                  "sha256": hashlib.sha256(image).hexdigest()},
        "source_key": key,
        "checks": results,
    }
    stem = archive(image, elf, side)
    print("archived: %s (%s)" % (ARCHIVE / (stem + ".bin"), side["version"]))
    if a.json:
        print(json.dumps(dict(side, current=True)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Fail as e:
        print("ERROR:", e, file=sys.stderr)
        sys.exit(e.code)
