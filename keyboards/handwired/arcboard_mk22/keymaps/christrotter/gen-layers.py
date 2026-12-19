#!/usr/bin/env python3
"""Generates layers.c (the keymap, the key, dpad and encoder led maps, the encoder map, the layer names, labels and
colours) from layers.json.

layers.json is the source: edit it (by hand, or with qmk-hid-host's editor), then run this, or let build.sh run it.
layers.c is generated and committed; don't edit it. keymap.c #includes it.

    gen-layers.py            write layers.c from layers.json
    gen-layers.py --check    exit 1 if layers.c, layer-names.json or layer_files.inc isn't what the sources make
    gen-layers.py --format   rewrite layers.json in the canonical layout (one row per line), after an edit

layers.json:
    {"version": 1, "homeBase"?: {"name", "id"}, "layers": [ {layer}, ... ], "keycodes"?: {name: {entry}}}    the layers in
    the order the arrays list them; homeBase (optional) names the Mac whose qmk-hid-host keeps this file, and isn't used
    here; keycodes (optional) are the custom keycodes the menu-bar app's Keycodes tab makes (custom-keycodes.md), checked
    for their names and kinds only, and not used here yet
    a layer: {"name": "_QWERTY", "label"?: "QWERTY", "colour"?: "RED" or [h, s], "keys": [7 rows], "leds": [5 rows],
              "dpad": [[4 left], [4 right]], "encoders": [[ccw, cw] x 6], "encoderLeds": [[own, ccw, cw] x 6]}
    or a host layer: {"name": "_APP", "host": true, "label"?, "colour"?}, all transparent here: qmk-hid-host fills it at
              run time
    label: optional, the layer's name on the screens, up to 8 printable ASCII characters (no " or \\); without one
              the name without its _. _APP's is shown when the app profile has no label of its own
    colour: optional, the layer's colour (the layer fin, wled's layer segment, the pedals' indicators) as an app
              profile writes one: one of QMK's colour names (quantum/color.h's HSV_<name>) or [hue, sat], 0-255 each;
              white without one. _APP's is used when the app profile has no colour of its own. The layer file can
              change both without a flash (layers_overlay.c, 5.20.0)
    keys: LAYOUT's order, rows of 12, 12, 12, 12, 10, 6, 10, each a C keycode expression ("KC_A", "MO(_NAV)", ...)
    leds: LEDMAP's order, rows of 12, 12, 12, 12, 10 (the key rows), each a colour name from rgb_ledmaps.h /
          keymap.h ("CYAN", "___t___" transparent, "___o___" off, "___b___" the base effect), or [hue, sat], 0-255
          each, for a colour with no name (qmk-hid-host's Custom…; written as LED_HS(h, s)). [255, 255] and
          [254, 255] are ___t___ and ___o___, so they're refused: write the name. The same goes for dpad,
          encoderLeds and pedalLeds
    dpad: DPADMAP's order, counter-clockwise from 12 o'clock, left half then right
    encoders: ENCODER_CCW_CW's order: left top lower, left top upper, left ring, right top lower, right top upper,
              right ring
    pedalKeys, pedalLeds: optional, the foot pedals' cells on this layer (arcpedals_mk2's layers-on-pedals.md: the
              pedals' layers are the keyboard's). A row per foot, left then right, each left, toe, ball, right (the
              PEDAL_* slots' order): keycodes the pedals know (QMK's, and their keymap.c's own), and colour names.
              Without them the layer's pedals are transparent. The keyboard's own layers.c ignores them; they make
              arcpedals_mk2's layers.c and layers.h (PEDALS_TARGET), with the pedals' indicators in the layer's colour
    encoderLeds: optional, all ___t___ without it. each encoder (encoders' order) gets three colours, as leds take
              them: its own, then its counter-clockwise and clockwise turn colours (encoder_leds.c). ___t___ is the
              layer below's, and below the bottom layer config.h's colour; ___b___ stops there at config.h's colour
Exit codes: 0 done (or up to date), 1 out of date (--check), 2 bad layers.json.
"""

import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "layers.json"
TARGET = HERE / "layers.c"
# the names layers.json uses, for a Mac without this repo (layers-on-keyboard.md): generated and committed, like layers.c
NAMES_TARGET = HERE / "layer-names.json"
# both files as C data, compiled into the image so the keyboard can write them to its flash (layers_seed.c)
FILES_TARGET = HERE / "layer_files.inc"
KEYBOARD_DIR = HERE.parent.parent
QMK_DIR = HERE.parents[4]

KEY_ROWS = [12, 12, 12, 12, 10, 6, 10]
LED_ROWS = [12, 12, 12, 12, 10]
DPAD_HALF = 4
ENCODERS = 6
ENCODER_LEDS = 3 # its own, ccw, cw: encoder_leds.h's ENCODER_LED_*
PEDAL_ROWS = [4, 4] # a foot each, left then right: left, toe, ball, right
PEDAL_PARTS = ["pedalKeys", "pedalLeds"]
# the parts whose cells are colours: a name, or [hue, sat] for one without
LED_PARTS = ["leds", "dpad", "encoderLeds", "pedalLeds"]
# what ___t___ and ___o___ are (rgb_ledmaps.h): a led [h, s] can't be either, or it would mean them
RESERVED_LEDS = {(255, 255): "___t___", (254, 255): "___o___"}
# the pedals' generated layers, from this file's pedal parts (arcpedals_mk2's layers-on-pedals.md)
PEDALS_DIR = KEYBOARD_DIR.parent / "arcpedals_mk2" / "keymaps" / "christrotter"
PEDALS_TARGET = PEDALS_DIR / "layers.c"
PEDALS_HEADER = PEDALS_DIR / "layers.h"
# the keyboard's layer enum, whose numbers the pedals' layers take
KEYBOARD_HEADER = KEYBOARD_DIR / "arcboard_mk22.h"
TRANSPARENT_KEY = "_______"
TRANSPARENT_LED = "___t___"
LABEL_LEN = 8 # the screens' layer cell, and an app profile's label (app_profile.c)
WHITE = [0, 0]


class BadSource(Exception):
    pass


def is_hue_sat(cell):
    return isinstance(cell, list) and len(cell) == 2 and all(type(v) is int and 0 <= v <= 255 for v in cell)


def check_rows(layer, field, rows, lengths):
    if not isinstance(rows, list) or [len(r) if isinstance(r, list) else -1 for r in rows] != lengths:
        raise BadSource(f"{layer}: {field} must be rows of {lengths}")
    for row in rows:
        for cell in row:
            if field in LED_PARTS and is_hue_sat(cell):
                if tuple(cell) in RESERVED_LEDS:
                    raise BadSource(f"{layer}: {field} has {cell}, which is {RESERVED_LEDS[tuple(cell)]}: write the name")
                continue
            if not isinstance(cell, str) or not cell.strip():
                raise BadSource(f"{layer}: {field} has an empty or non-text cell"
                                + (", or a colour that isn't [hue, sat]" if field in LED_PARTS else ""))


def check_label_and_colour(name, layer):
    label = layer.get("label")
    if label is not None and (not isinstance(label, str) or len(label) > LABEL_LEN
                              or any(not 32 <= ord(c) < 127 or c in '"\\' for c in label)):
        raise BadSource(f"{name}: label must be up to {LABEL_LEN} printable ASCII characters, without \" or \\")
    colour = layer.get("colour")
    if colour is not None and not (isinstance(colour, str) and colour
                                   or isinstance(colour, list) and len(colour) == 2
                                   and all(isinstance(v, int) and 0 <= v <= 255 for v in colour)):
        raise BadSource(f"{name}: colour must be a QMK colour name or [hue, sat]")


def layer_label(layer):
    return layer.get("label", layer["name"].lstrip("_"))


def layer_colour(defines, layer):
    """A layer's colour as [h, s]: QMK's HSV_<name>, or the [h, s] layers.json gives; white without one."""
    colour = layer.get("colour")
    if colour is None:
        return WHITE
    if isinstance(colour, list):
        return colour
    values = expand(defines, "HSV_" + colour.upper())
    if len(values) < 2:
        raise BadSource(f"{layer['name']}: colour {colour} isn't one of QMK's (HSV_{colour.upper()})")
    return [int(values[0]), int(values[1])]


def load(path=SOURCE):
    try:
        data = json.loads(path.read_text())
    except (OSError, ValueError) as e:
        raise BadSource(f"can't read {path.name}: {e}")
    if data.get("version") != 1 or not isinstance(data.get("layers"), list) or not data["layers"]:
        raise BadSource('expected {"version": 1, "layers": [...]}')
    names = set()
    for layer in data["layers"]:
        name = layer.get("name")
        if not isinstance(name, str) or not name.startswith("_") or name in names:
            raise BadSource(f"layer name {name!r}: missing, not _NAME, or listed twice")
        names.add(name)
        check_label_and_colour(name, layer)
        if layer.get("host"):
            continue
        check_rows(name, "keys", layer.get("keys"), KEY_ROWS)
        check_rows(name, "leds", layer.get("leds"), LED_ROWS)
        check_rows(name, "dpad", layer.get("dpad"), [DPAD_HALF, DPAD_HALF])
        check_rows(name, "encoders", layer.get("encoders"), [2] * ENCODERS)
        if "encoderLeds" in layer:
            check_rows(name, "encoderLeds", layer["encoderLeds"], [ENCODER_LEDS] * ENCODERS)
        for part in PEDAL_PARTS:
            if part in layer:
                check_rows(name, part, layer[part], PEDAL_ROWS)
    check_keycodes(data.get("keycodes", {}))
    return data


KEYCODE_KINDS = {"combo", "modTap", "layerTap", "layer", "oneShot", "alias", "text", "macro", "tapHold", "action", "qmk"}


def check_keycodes(keycodes):
    """The custom keycodes' shape (custom-keycodes.md): names and kinds. What each one means is qmk-hid-host's to read
    (custom_keycodes.rs); until phase 2 the build still takes them from keymap.h's #defines."""
    if not isinstance(keycodes, dict):
        raise BadSource("keycodes: expected {name: {kind, ...}}")
    for name, entry in keycodes.items():
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,23}", name):
            raise BadSource(f"keycodes: {name!r} isn't a keycode name")
        if not isinstance(entry, dict) or entry.get("kind") not in KEYCODE_KINDS:
            raise BadSource(f"keycodes.{name}: no kind, or not one of {', '.join(sorted(KEYCODE_KINDS))}")


def filled(layer):
    """A host layer as the transparent layer it is in flash; a layer without encoderLeds with them all transparent."""
    if not layer.get("host"):
        return {"encoderLeds": [[TRANSPARENT_LED] * ENCODER_LEDS for _ in range(ENCODERS)], **layer}
    return {
        "name": layer["name"],
        "keys": [[TRANSPARENT_KEY] * n for n in KEY_ROWS],
        "leds": [[TRANSPARENT_LED] * n for n in LED_ROWS],
        "dpad": [[TRANSPARENT_LED] * DPAD_HALF for _ in range(2)],
        "encoders": [[TRANSPARENT_KEY] * 2 for _ in range(ENCODERS)],
        "encoderLeds": [[TRANSPARENT_LED] * ENCODER_LEDS for _ in range(ENCODERS)],
    }


def led_c(cell):
    """A led cell as C: its name, or LED_HS(h, s) (rgb_ledmaps.h) for [h, s], whose parentheses keep its comma inside
    LEDMAP() and DPADMAP()'s arguments."""
    return f"LED_HS({cell[0]}, {cell[1]})" if isinstance(cell, list) else cell


def as_c(layer):
    """A filled layer with its led parts' cells as C."""
    return {**layer, **{part: [[led_c(c) for c in row] for row in layer[part]]
                        for part in LED_PARTS if part in layer}}


def column(j, n):
    """A cell's column: each half starts at its own column (0 left, 6 right), so short rows line up with long ones."""
    return j if j < n // 2 else 6 + j - n // 2


def grid(rows, widths):
    """Rows of cells, each half's columns aligned, the halves apart as in the hand-written keymap."""
    left_width = sum(widths[:6]) + 2 * 6
    out = []
    for r, row in enumerate(rows):
        n = len(row)
        last = r == len(rows) - 1
        cells = []
        for j, c in enumerate(row):
            text = c if last and j == n - 1 else c + ","
            cells.append(text.ljust(widths[column(j, n)] + 1))
        left = " ".join(cells[: n // 2])
        right = " ".join(cells[n // 2 :]).rstrip()
        out.append("        " + left.ljust(left_width) + "    " + right)
    return out


def widths_for(layers, field):
    widths = [0] * 12
    for layer in layers:
        for row in layer[field]:
            for j, cell in enumerate(row):
                widths[column(j, len(row))] = max(widths[column(j, len(row))], len(cell))
    return widths


HOST_NOTES = {
    "keys": "all transparent here: app_profile.c's keymap_key_to_keycode fills it from the live profile",
    "dpad": "from the profile, in rgb_ledmaps.c",
    "leds": "key leds don't take profile colours yet",
    "encoders": "from the profile, in app_profile.c",
    "encoderLeds": "from the profile, in encoder_leds.c",
}


def generate(data, defines):
    layers = data["layers"]
    full = [as_c(filled(l)) for l in layers]
    host = {l["name"] for l in layers if l.get("host")}
    name_width = max(len(l["name"]) for l in layers) + 2
    out = [
        "// generated by gen-layers.py from layers.json: edit that, then run gen-layers.py (build.sh does). don't edit this",
        "// #included by keymap.c. the layer enum is in arcboard_mk22.h; colour names are in rgb_ledmaps.h and keymap.h",
        "",
        "#if defined(ENCODER_MAP_ENABLE)",
        "// per layer: left top lower, left top upper, left ring, right top lower, right top upper, right ring",
        "const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {",
    ]
    enc_width = max(len(c) for l in full for e in l["encoders"] for c in e)
    for layer in full:
        note = f" // {HOST_NOTES['encoders']}" if layer["name"] in host else ""
        out.append(f"    [{layer['name']}] = {{{note}")
        for ccw, cw in layer["encoders"]:
            out.append(f"        ENCODER_CCW_CW({(ccw + ',').ljust(enc_width + 1)} {cw}),")
        out.append("    },")
    out += ["};", "#endif", ""]

    out.append("const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {")
    widths = widths_for(full, "keys")
    for layer in full:
        if layer["name"] in host:
            out.append(f"    // {HOST_NOTES['keys']}")
        out.append(f"    [{layer['name']}] = LAYOUT(")
        out += grid(layer["keys"], widths)
        out.append("    ),")
    out += ["};", ""]

    out += [
        "// the dpad isn't next in line after the keys, so it gets its own map: 4 leds per half, left half first.",
        "// visually they go counter-clockwise around the dpad, starting at 12 o'clock",
        "const dpadmap dpadmaps[] = {",
    ]
    dpad_width = max(len(c) for l in full for half in l["dpad"] for c in half)
    for layer in full:
        cells = [(c + ",").ljust(dpad_width + 1) for half in layer["dpad"] for c in half]
        cells[-1] = layer["dpad"][1][-1]
        note = f" // {HOST_NOTES['dpad']}" if layer["name"] in host else ""
        label = f"[{layer['name']}]".ljust(name_width)
        out.append(f"    {label} = DPADMAP({' '.join(cells[:4])}    {' '.join(cells[4:]).rstrip()}),{note}")
    out += ["};", ""]

    out += [
        "// each layer's name, for qmk-hid-host (layers_overlay.c reports them): the layers overlay and app profiles name",
        "// layers, since their numbers move whenever the layer enum does",
        "const char *const layer_enum_names[] = {",
    ]
    for layer in layers:
        label = f"[{layer['name']}]".ljust(name_width)
        out.append(f"    {label} = \"{layer['name']}\",")
    out += ["};", ""]

    out += [
        "// each layer's label on the screens and its colour (the layer fin, wled's layer segment), from layers.json's",
        "// label and colour; the layer file can change them without a flash (layers_overlay.c). _APP's are used when the",
        "// app profile has none of its own",
        "const char *const layer_labels[] = {",
    ]
    for layer in layers:
        label = f"[{layer['name']}]".ljust(name_width)
        out.append(f"    {label} = \"{layer_label(layer)}\",")
    out += ["};", "const hsv_t layer_colours[] = {"]
    for layer in layers:
        label = f"[{layer['name']}]".ljust(name_width)
        h, s = layer_colour(defines, layer)
        out.append(f"    {label} = {{{h}, {s}, 255}},")
    out += ["};", "const uint8_t layer_label_count = ARRAY_SIZE(layer_labels);", ""]

    out += [
        "#if defined(ENCODER_ENABLE)",
        "// per layer, per encoder (encoder_map's order): its own colour, then its counter-clockwise and clockwise turn",
        "// colours (encoder_leds.c); ___t___ is the layer below's, and config.h's below the bottom one",
        "const encoder_ledmap encoder_ledmaps[] = {",
    ]
    eled_width = max(len(c) for l in full for e in l["encoderLeds"] for c in e)
    for layer in full:
        note = f" // {HOST_NOTES['encoderLeds']}" if layer["name"] in host else ""
        out.append(f"    [{layer['name']}] = {{{note}")
        for cells in layer["encoderLeds"]:
            text = " ".join((c + ",").ljust(eled_width + 1) if i < len(cells) - 1 else c for i, c in enumerate(cells))
            out.append(f"        {{{text}}},")
        out.append("    },")
    out += ["};", "#endif", ""]

    out.append("const ledmap ledmaps[] = {")
    widths = widths_for(full, "leds")
    for layer in full:
        note = f" // {HOST_NOTES['leds']}" if layer["name"] in host else ""
        out.append(f"    [{layer['name']}] = LEDMAP({note}")
        out += grid(layer["leds"], widths)
        out.append("    ),")
    out += ["};", ""]
    return "\n".join(line.rstrip() for line in out)


def canonical_json(data):
    """layers.json as written: one row per line, so a change to a key is a one-line diff."""
    def row(cells):
        return "[" + ", ".join(json.dumps(c) for c in cells) + "]"

    lines = ["{", '  "version": 1,']
    # the Mac that keeps this repo's file (layers-on-keyboard.md, "Home base"); qmk-hid-host writes it the same way
    if isinstance(data.get("homeBase"), dict):
        home = {k: data["homeBase"][k] for k in ("name", "id") if k in data["homeBase"]}
        lines.append(f'  "homeBase": {json.dumps(home)},')
    lines.append('  "layers": [')
    for i, layer in enumerate(data["layers"]):
        fields = [f'"name": {json.dumps(layer["name"])}']
        if layer.get("host"):
            fields.append('"host": true')
        for field in ("label", "colour"):
            if field in layer:
                fields.append(f'"{field}": {json.dumps(layer[field])}')
        if not layer.get("host"):
            for field in ("keys", "leds", "dpad", "encoders", "encoderLeds", *PEDAL_PARTS):
                if field not in layer:
                    continue
                inner = ",\n".join("        " + row(r) for r in layer[field])
                fields.append(f'"{field}": [\n{inner}\n      ]')
        body = ",\n      ".join(fields)
        lines.append("    {\n      " + body + "\n    }" + ("," if i < len(data["layers"]) - 1 else ""))
    # the custom keycodes (custom-keycodes.md), one a line by name, each entry's fields sorted; qmk-hid-host's
    # layer_file.rs and the menu-bar app's LayerFile.swift write them the same way
    if isinstance(data.get("keycodes"), dict):
        lines.append("  ],")
        if data["keycodes"]:
            lines.append('  "keycodes": {')
            lines.append(",\n".join(f"    {json.dumps(name)}: {json.dumps(data['keycodes'][name], sort_keys=True)}"
                                    for name in sorted(data["keycodes"])))
            lines.append("  }")
        else:
            lines.append('  "keycodes": {}')
    else:
        lines.append("  ]")
    lines += ["}", ""]
    return "\n".join(lines)


# layer-names.json: the colour names, the keymap's own keycodes and its keycode #defines, read from the headers the
# same way qmk-hid-host's menu-bar app reads them from this repo (macos/Layers.swift: cDefines, LedColours,
# KeymapNames), so a Mac without the repo can show and edit layers.json (layers-on-keyboard.md). Keep them in step.
COLOUR_HEADERS = ["quantum/color.h", "keyboards/handwired/arcboard_mk22/arcboard_mk22.h",
                  "keyboards/handwired/arcboard_mk22/keymaps/christrotter/rgb_ledmaps.h",
                  "keyboards/handwired/arcboard_mk22/keymaps/christrotter/keymap.h"]
KEYMAP_HEADERS = ["keyboards/handwired/arcboard_mk22/keymaps/christrotter/keymap.h",
                  "keyboards/handwired/arcboard_mk22/arcboard_mk22.h"]
# where QMK's keycode names and keycode functions are, as qmk-hid-host's tools/gen-keycodes.py reads them
QMK_KEYCODE_HEADERS = ["quantum/keycodes.h", "quantum/keymap_extras/keymap_us.h", "quantum/quantum_keycodes.h",
                       "quantum/modifiers.h"]
SPECIAL_LEDS = ["___t___", "___o___", "___b___"]


def c_defines(text):
    """A header's object-like #defines (not NAME(...)), in order: comments dropped, backslash continuations joined."""
    out, line = [], ""
    for raw in text.split("\n"):
        part = raw.split("//")[0]
        if part.endswith("\\"):
            line += part[:-1] + " "
            continue
        line += part
        words = re.split(r" +", line.replace("\t", " ").strip(), maxsplit=2)
        if len(words) == 3 and words[0] == "#define" and "(" not in words[1]:
            out.append((words[1], words[2].strip()))
        line = ""
    return out


def read_header(path):
    try:
        return (QMK_DIR / path).read_text()
    except OSError:
        return None


def number(token):
    try:
        return int(token, 0)
    except ValueError:
        try:
            return float(token)
        except ValueError:
            return None


def expand(defines, text, depth=0):
    """A name or a list of them, followed down to numbers."""
    if depth >= 12:
        return []
    out = []
    for token in text.replace("{", " ").replace("}", " ").split(","):
        token = token.strip()
        if not token:
            continue
        n = number(token)
        if n is not None:
            out.append(n)
        elif token in defines:
            out.extend(expand(defines, defines[token], depth + 1))
    return out


def qmk_keycode_names():
    """QMK's keycode names and its keycode functions' names (LGUI, MO, LT, ...)."""
    keycodes, functions = set(), set()
    for path in QMK_KEYCODE_HEADERS:
        for line in (read_header(path) or "").splitlines():
            line = re.sub(r"//.*", "", line)
            m = re.match(r"#define\s+(\w+)\(", line)
            if m:
                functions.add(m.group(1))
                continue
            m = re.match(r"#define\s+(\w+)\s+\S", line) or re.match(r"\s*(\w+)\s*=\s*[^,/]+?\s*,", line)
            if m:
                keycodes.add(m.group(1))
    return keycodes, functions


def layer_names(data):
    defines, colours = {}, []
    for path in COLOUR_HEADERS:
        text = read_header(path)
        if text is None:
            raise BadSource(f"can't read {path}")
        for name, value in c_defines(text):
            defines[name] = value
            # a led colour is a braced value ({ HSV_RED }, {255, 255}), or another one's name (TOG_NAV CHART)
            if not path.startswith("quantum") and (value.startswith("{") or value in colours) and name not in colours:
                colours.append(name)
    colours = [c for c in SPECIAL_LEDS if c in colours] + [c for c in colours if c not in SPECIAL_LEDS]

    qmk_keycodes, qmk_functions = qmk_keycode_names()
    keycodes, keycode_defines = [], {}

    def add(name, detail):
        if not any(k["name"] == name for k in keycodes):
            keycodes.append({"name": name, "detail": detail})

    for path in KEYMAP_HEADERS:
        text = read_header(path) or ""
        for m in re.finditer(r"X\(([A-Za-z][A-Za-z0-9_]*)\)", text):
            add(m.group(1), "the keymap's own keycode")
        for m in re.finditer(r"^\s+([A-Z][A-Z0-9_]+)\s*=\s*0x[0-9A-Fa-f]+,", text, re.M):
            add(m.group(1), "the keyboard's own keycode")
        for name, value in c_defines(text):
            if name.startswith("_"):
                continue
            looks_like_keycode = (value in qmk_keycodes or value.endswith(")") and value.split("(")[0] in qmk_functions
                                  or any(k["name"] == value for k in keycodes))
            if looks_like_keycode:
                add(name, value)
                keycode_defines[name] = value

    return {
        "version": 1,
        "layers": [{"name": layer["name"], "host": True} if layer.get("host") else {"name": layer["name"]}
                   for layer in data["layers"]],
        # each colour name in the editor's order, with its value followed down to numbers: [h, s, v] for a HSV_
        # colour, [h, s] for the ledmaps' own ({255, 255} is ___t___)
        "colours": [{"name": c, "values": expand(defines, c)} for c in colours],
        "keycodes": keycodes,
        "defines": keycode_defines,
    }


def names_json(names):
    lines = ["{", f'  "version": {names["version"]},', '  "layers": [']
    lines += [f"    {json.dumps(l)}," for l in names["layers"]]
    lines[-1] = lines[-1].rstrip(",")
    lines += ["  ],", '  "colours": [']
    lines += [f"    {json.dumps(c)}," for c in names["colours"]]
    lines[-1] = lines[-1].rstrip(",")
    lines += ["  ],", '  "keycodes": [']
    lines += [f"    {json.dumps(k)}," for k in names["keycodes"]]
    lines[-1] = lines[-1].rstrip(",")
    lines += ["  ],", f'  "defines": {json.dumps(names["defines"], indent=4)}'.replace("\n}", "\n  }")]
    lines.append("}")
    return "\n".join(lines) + "\n"


def c_bytes(name, data):
    """data as a C char array, one source line per line of the file, the bytes exactly as they are (no NUL added)."""
    out = [f"static const char {name}[] = {{"]
    for line in data.splitlines(keepends=True):
        text = "".join(chr(b) if 32 <= b < 127 and chr(b) not in '\\"' else f"\\{b:03o}" for b in line)
        out.append(f'    "{text}"')
    out.append("};")
    # the string literal's NUL isn't part of the file
    out.append(f"#define {name.upper()}_LEN (sizeof({name}) - 1)")
    return out


def layer_files(layers_bytes, names_bytes):
    lines = ["// generated by gen-layers.py from layers.json and layer-names.json: don't edit. #included by layers_seed.c,",
             "// which writes them to the keyboard's flash as layers-factory.json and layer-names.json (layers-on-keyboard.md)",
             ""]
    lines += c_bytes("layers_factory_json", layers_bytes) + [""] + c_bytes("layer_names_json", names_bytes)
    return "\n".join(lines) + "\n"


# the pedals' layers.c and layers.h (arcpedals_mk2's layers-on-pedals.md, phase 1): the keyboard's layers, numbered as
# its enum, with each layer's pedal parts; the indicators take the layer's colour (layers.json's colour).
# a pedal led is {h, s, how}: PEDAL_LED_* below, which the pedals' rgb_ledmaps.c follows down the layer stack
PEDAL_LED_HOW = {"___t___": 0, "___o___": 2, "___b___": 3}  # 1: the colour


def keyboard_layer_enum():
    """The keyboard's layer names in its enum's order (arcboard_mk22.h's userspace_layers)."""
    text = KEYBOARD_HEADER.read_text()
    m = re.search(r"enum\s+userspace_layers\s*\{(.*?)\};", text, re.S)
    if not m:
        raise BadSource(f"no enum userspace_layers in {KEYBOARD_HEADER.name}")
    body = re.sub(r"//.*", "", m.group(1))
    names = []
    for item in body.split(","):
        item = item.strip()
        if not item:
            continue
        name = item.split("=")[0].strip()
        value = item.split("=")[1].strip() if "=" in item else None
        if name == "FIRST_DEFAULT_LAYER":
            continue
        if value is not None and value != str(len(names)):
            raise BadSource(f"{KEYBOARD_HEADER.name}: {name} = {value} isn't in order")
        names.append(name)
    return names


def colour_defines():
    defines = {}
    for path in COLOUR_HEADERS:
        text = read_header(path)
        if text is None:
            raise BadSource(f"can't read {path}")
        defines.update(c_defines(text))
    return defines


def pedal_led(defines, layer, name):
    if isinstance(name, list):
        return f"{{{name[0]}, {name[1]}, 1}}"
    if name in PEDAL_LED_HOW:
        return f"{{0, 0, {PEDAL_LED_HOW[name]}}}"
    values = expand(defines, name)
    if len(values) < 2 or values[:2] == [255, 255]:
        raise BadSource(f"{layer}: pedal led {name} isn't a colour")
    return f"{{{int(values[0])}, {int(values[1])}, 1}}"


def generate_pedals(data):
    order = keyboard_layer_enum()
    by_name = {l["name"]: l for l in data["layers"]}
    missing = [n for n in order if n not in by_name] + [n for n in by_name if n not in order]
    if missing:
        raise BadSource(f"layers.json and {KEYBOARD_HEADER.name}'s enum differ: {', '.join(missing)}")
    defines = colour_defines()
    head = ["// generated by the mk22's gen-layers.py from its layers.json (keyboards/handwired/arcboard_mk22/keymaps/christrotter):",
            "// edit that, then run gen-layers.py (both build.sh's do). don't edit this. layers-on-pedals.md"]
    header = head + [
        "",
        "#pragma once",
        "",
        "// the keyboard's layers, numbered as its enum (arcboard_mk22.h), so the pedals' layers are the keyboard's",
        "enum userspace_layers {",
    ]
    header += [f"    {name}{' = 0' if i == 0 else ''}," for i, name in enumerate(order)]
    header += ["};", "", f"#define PEDAL_LAYER_COUNT {len(order)}", "",
               "// a pedal led's third byte: how it's taken (rgb_ledmaps.c)",
               "#define PEDAL_LED_TRANSPARENT 0 // the layer below's",
               "#define PEDAL_LED_COLOUR 1      // h and s, at the matrix's brightness",
               "#define PEDAL_LED_OFF 2         // black",
               "#define PEDAL_LED_BASE 3        // the rgb matrix effect, the layers below not looked at", ""]

    width = max(len(n) for n in order) + 2
    body = head + ["// #included by keymap.c, after its custom keycodes", "",
                   "// per foot, left then right: left, toe, ball, right",
                   "const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {"]
    for name in order:
        layer = by_name[name]
        keys = layer.get("pedalKeys") or [[TRANSPARENT_KEY] * n for n in PEDAL_ROWS]
        note = " // the host's: app_profile.c fills it from the live profile" if layer.get("host") else ""
        cells = ", ".join(keys[0]) + ",    " + ", ".join(keys[1])
        body.append(f"    {f'[{name}]'.ljust(width)} = LAYOUT({cells}),{note}")
    body += ["};", "",
             "// per foot, left then right: the four pedals' leds, then the four indicators in the layer's colour; each",
             "// {h, s, how}, how a PEDAL_LED_* (layers.h)",
             "const ledmap ledmaps[] = {"]
    for name in order:
        layer = by_name[name]
        if layer.get("host"):
            leds = [["___t___"] * 4] * 2
            indicator = "{0, 0, 0}"
            note = " // the host's: the profile's colours, in rgb_ledmaps.c"
        else:
            leds = layer.get("pedalLeds") or [["___t___"] * n for n in PEDAL_ROWS]
            h, s = layer_colour(defines, layer)
            indicator = f"{{{h}, {s}, 1}}"
            note = ""
        feet = [", ".join(pedal_led(defines, name, c) for c in foot) + ", " + ", ".join([indicator] * 4) for foot in leds]
        # the cells as the array LEDMAP() would make: a macro would split the braced values at their commas
        body.append(f"    {f'[{name}]'.ljust(width)} = {{{feet[0]},    {feet[1]}}},{note}")
    body += ["};", ""]
    return "\n".join(body), "\n".join(header)


def main(argv):
    try:
        data = load()
    except BadSource as e:
        print(f"ERROR: layers.json: {e}", file=sys.stderr)
        return 2
    if "--format" in argv:
        SOURCE.write_text(canonical_json(data))
        print(f"INFO: formatted {SOURCE.name}")
        return 0
    try:
        names = names_json(layer_names(data))
        outputs = [(TARGET, generate(data, colour_defines())), (NAMES_TARGET, names),
                   (FILES_TARGET, layer_files(SOURCE.read_bytes(), names.encode()))]
        if PEDALS_DIR.is_dir():
            pedals, pedals_header = generate_pedals(data)
            outputs += [(PEDALS_TARGET, pedals), (PEDALS_HEADER, pedals_header)]
    except BadSource as e:
        print(f"ERROR: {e}", file=sys.stderr)
        return 2
    stale = [target for target, text in outputs if (target.read_text() if target.exists() else None) != text]
    if "--check" in argv:
        for target in stale:
            print(f"ERROR: {target.name} is out of date: run gen-layers.py", file=sys.stderr)
        return 1 if stale else 0
    for target, text in outputs:
        if target in stale:
            target.write_text(text)
            print(f"INFO: wrote {target.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
