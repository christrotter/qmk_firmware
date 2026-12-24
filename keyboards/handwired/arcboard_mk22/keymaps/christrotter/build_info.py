#!/usr/bin/env python3
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build facts for firmware.c and settings_schema.c, worked out from the source (build-and-flash.md).

The keymap's rules.mk runs `build_info.py --defs` on every compile and passes what it prints as compiler defines, so
they can't go stale and a plain `qmk compile` gets them too. The output only changes when the source it reads does, so
a rebuild of unchanged source stays byte-identical (firmware-compare.sh, build.sh's archive reuse).

- SETTINGS_FORMAT_<TYPE>: a crc-32 of each QMK typedef that lays out a field of QMK's settings (eeprom_core_t), with
  comments and spacing taken out. A QMK update that changes one (a bitfield reordered, a field widened) changes its
  format, which the flash's preflight sees, so the setting is carried over or reset on purpose, never read wrong.
  rgb_matrix's also covers which effects are enabled and their order (QMK's rgb_matrix_effects.inc, the ENABLE_RGB_MATRIX_
  defines, keyboard.json's animations, the keymap's own effects), since the saved mode is an index into them: adding
  or removing an effect can change which one a saved mode means.
- SPLIT_FINGERPRINT: a crc-32 of what decides whether the two halves can talk: QMK's split transport, the serial
  driver, this board's serial settings, the RPC id lists, and each RPC's payload typedefs (RPC_PAYLOADS below). A
  different fingerprint means a half on the old build may not talk to one on the new. It errs towards "changed" (a
  comment in one of those files counts). Array sizes set by a #define elsewhere aren't followed, so it's a hint, not a
  proof; the flash walkthrough checks the link for real.

Fails (exit 1, nothing on stdout, so the compile stops at firmware.c's #error) when a typedef can't be found, or an RPC
in the id lists has no entry in RPC_PAYLOADS: add one when adding an RPC.

  build_info.py --defs   compiler defines, one line
  build_info.py          the same, readably
"""

import re
import sys
import zlib
from pathlib import Path

KEYMAP = Path(__file__).resolve().parent
KEYBOARD = KEYMAP.parent.parent
QMK = KEYBOARD.parents[2]

# QMK's settings fields (eeprom_core_t) and the typedef that lays each out; settings_schema.c names them
QMK_SETTINGS_TYPES = {
    "DEBUG": "debug_config_t",
    "KEYMAP": "keymap_config_t",
    "BACKLIGHT": "backlight_config_t",
    "AUDIO": "audio_config_t",
    "RGBLIGHT": "rgblight_config_t",
    "RGB_MATRIX": "rgb_config_t",
    "HAPTIC": "haptic_config_t",
    "CONNECTION": "connection_config_t",
}

# each split RPC and what it carries: typedef names, or "file:<path from the keyboard folder>" for a protocol kept in
# a header. an empty list is a plain byte
RPC_PAYLOADS = {
    "RPC_ID_KB_CONFIG_SYNC": ["kb_config_t"],
    "RPC_ID_KB_STORAGE": ["file:storage_files.h", "file:storage_split.c"],
    "RPC_ID_USER_PIEZO_SYNC": ["piezo_sync_t"],
    "RPC_ID_USER_UI_SYNC": ["ui_state_t", "sync_ui_state_t", "meeting_state_t"],
    "RPC_ID_USER_CLOCK_SYNC": ["clock_time_t"],
    "RPC_ID_USER_APP_SYNC": ["app_view_t"],
    "RPC_ID_USER_HAPTIC_PLAY": [],
    "RPC_ID_USER_APP_ENC_SYNC": ["app_enc_sync_t"],
    "RPC_ID_USER_APP_KEY_SYNC": ["app_key_sync_t"],
    "RPC_ID_USER_FW_SYNC": ["fw_sync_t", "fw_uid_t", "layers_live_rpc_t", "layers_live_reply_t", "selftest_rpc_t", "selftest_results_t", "input_test_view_t"],
}


class Error(Exception):
    pass


def strip_c(text):
    """Comments out, spacing collapsed, so only a change to the code counts."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    return re.sub(r"\s+", " ", text).strip()


def sources(roots, suffixes=(".h", ".c")):
    for root in roots:
        for path in sorted(root.rglob("*")):
            if path.suffix in suffixes and "littlefs" not in path.parts:
                yield path


def typedef_bodies(name, roots):
    """Every definition of a typedef'd struct, union or enum called name, in the files under roots."""
    tail = re.compile(r"\}\s*(?:(?:__attribute__\s*\(\([^;]*?\)\)|PACKED)\s*)*" + re.escape(name) + r"\s*;")
    head = re.compile(r"\b(?:union|struct|enum)\s+" + re.escape(name) + r"\s*\{")
    bodies = []
    for path in sources(roots):
        text = path.read_text(errors="replace")
        for m in tail.finditer(text):
            depth, i = 0, m.start()
            while i >= 0:
                if text[i] == "}":
                    depth += 1
                elif text[i] == "{":
                    depth -= 1
                    if depth == 0:
                        break
                i -= 1
            start = text.rfind("typedef", 0, i)
            if i < 0 or start < 0:
                continue
            bodies.append(strip_c(text[start : m.end()]))
        for m in head.finditer(text):
            depth, i = 0, m.end() - 1
            while i < len(text):
                if text[i] == "{":
                    depth += 1
                elif text[i] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            bodies.append(strip_c(text[m.start() : i + 1]))
    if not bodies:
        raise Error(f"typedef {name} not found")
    return bodies


def crc(parts):
    value = 0
    for part in parts:
        value = zlib.crc32(part.encode(), value)
    return value


def rpc_ids():
    """The RPC ids in SPLIT_TRANSACTION_IDS_KB and _USER, as written in the config files."""
    ids = []
    lines = []
    for path in (KEYBOARD / "config.h", KEYMAP / "config.h"):
        for line in path.read_text().splitlines():
            m = re.match(r"\s*#\s*define\s+SPLIT_TRANSACTION_IDS_(KB|USER)\s+(.*)", line)
            if m:
                lines.append(strip_c(line))
                ids += [i.strip() for i in strip_c(m.group(2)).split(",") if i.strip()]
    return ids, lines


def split_fingerprint():
    parts = []
    split_common = QMK / "quantum" / "split_common"
    for path in sources([split_common]):
        parts.append(f"{path.name}:{strip_c(path.read_text(errors='replace'))}")
    for path in sorted((QMK / "platforms" / "chibios" / "drivers").glob("serial*")):
        parts.append(f"{path.name}:{strip_c(path.read_text(errors='replace'))}")
    for path in (KEYBOARD / "config.h", KEYBOARD / "rules.mk", KEYMAP / "config.h"):
        for line in path.read_text().splitlines():
            if re.search(r"\b(SERIAL_|SPLIT_|SELECT_SOFT_SERIAL)", line):
                parts.append(strip_c(line))
    ids, lines = rpc_ids()
    parts += lines
    missing = [i for i in ids if i not in RPC_PAYLOADS]
    if missing:
        raise Error(f"RPC_PAYLOADS in build_info.py has no entry for {', '.join(missing)}: add what each carries")
    stale = [i for i in RPC_PAYLOADS if i not in ids]
    if stale:
        raise Error(f"RPC_PAYLOADS in build_info.py lists {', '.join(stale)}, which isn't in SPLIT_TRANSACTION_IDS_*")
    for rpc in ids:
        for payload in RPC_PAYLOADS[rpc]:
            if payload.startswith("file:"):
                path = KEYBOARD / payload[5:]
                if not path.exists():
                    raise Error(f"{rpc}: {payload[5:]} not found")
                parts.append(f"{rpc}:{strip_c(path.read_text())}")
            else:
                parts += [f"{rpc}:{body}" for body in typedef_bodies(payload, [KEYBOARD])]
    return crc(parts)


def rgb_effects():
    """What decides which effect a saved rgb matrix mode (an index) means."""
    parts = [strip_c((QMK / "quantum" / "rgb_matrix" / "animations" / "rgb_matrix_effects.inc").read_text())]
    for path in (KEYBOARD / "config.h", KEYMAP / "config.h"):
        parts += [strip_c(line) for line in path.read_text().splitlines() if re.search(r"\b(ENABLE|DISABLE)_RGB_MATRIX_|RGB_MATRIX_DEFAULT_MODE", line)]
    parts.append(re.sub(r"\s+", "", re.search(r'"rgb_matrix"\s*:\s*\{.*?"animations"\s*:\s*\{[^}]*\}', (KEYBOARD / "keyboard.json").read_text(), re.S).group(0)) if '"animations"' in (KEYBOARD / "keyboard.json").read_text() else "no animations")
    user = KEYMAP / "rgb_matrix_user.inc"
    if user.exists():
        parts += re.findall(r"RGB_MATRIX_EFFECT\(\s*(\w+)\s*\)", user.read_text())
    return parts


def build_info():
    info = {}
    qmk_roots = [QMK / "quantum", QMK / "tmk_core"]
    for field, name in QMK_SETTINGS_TYPES.items():
        parts = typedef_bodies(name, qmk_roots)
        if field == "RGB_MATRIX":
            parts += rgb_effects()
        info[f"SETTINGS_FORMAT_{field}"] = crc(parts)
    info["SPLIT_FINGERPRINT"] = split_fingerprint()
    return info


def main():
    try:
        info = build_info()
    except Error as e:
        print(f"build_info.py: {e}", file=sys.stderr)
        return 1
    if "--defs" in sys.argv[1:]:
        print(" ".join(f"-D{k}=0x{v:08x}UL" for k, v in info.items()))
    else:
        for k, v in info.items():
            print(f"{k} 0x{v:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
