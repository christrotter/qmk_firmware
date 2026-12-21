#!/usr/bin/env python3
"""Generates layers.c (the keymap, the key, dpad and encoder led maps, the encoder map, the layer names, labels and
colours) from the board template (board-templates.md).

The template, board-templates/arcboard-mk22/template.json, is the source: the keyboard's defaults, versioned, with
board-templates/arcboard-mk22/CHANGELOG.md. Edit it (by hand, for now), give it a new version and a changelog line, then
run this, or let build.sh run it. layers.c is generated and committed; don't edit it. keymap.c #includes it.
keymaps/christrotter/layers.json is a board, not a source: at home base it's the Mac's working copy, which qmk-hid-host
syncs with the keyboard. The image carries the template as a board's layers.json would hold it (--factory), which the
keyboard writes to its flash as layers-factory.json and seeds a board from (layers_seed.c).

    gen-layers.py                  write layers.c from the template
    gen-layers.py --check          exit 1 if layers.c, factory_keycodes.h, layer-names.json or layer_files.inc isn't
                                   what the sources make
    gen-layers.py --format         rewrite the template in the canonical layout (one row per line), after an edit
    gen-layers.py --format-board [path]
                                   rewrite a board (keymaps/christrotter/layers.json without a path) the same way
    gen-layers.py --factory        print the template as a board's layers.json holds it: layers-factory.json

It also writes template_colours.h (the template's colour names as #defines, which keymap.h #includes) and the
template's encoder colours into layers.c (encoder_default_colours, which encoder_leds.c reads) and layer-names.json.

template.json:
    {"format": 1, "id": "arcboard-mk22", "name": "arcboard mk22", "version": "1.0.0", "device": "arcboard_mk22",
     "layers": [ {layer}, ... ], "keycodes"?: {name: {entry}}, "colours": {"names": {...}, "encoders": {...}}}    id
    names the template (its folder), version is its semver (major: the layers or the layout change; minor: keys,
    keycodes; patch: colours and labels only), device the qmk-hid-host device definition it's drawn with; layers and
    keycodes as a board's below
    colours.names: the keymap's colour names, in the editor's order: {"TOG_NAV": "CHART", "KICAD_INSPECT": [92, 172,
              240], ...}, each another colour's name (the keyboard's, arcboard_mk22.h's RED ... BLACK, or one above it
              here), or [hue, sat] or [hue, sat, val]. They become template_colours.h's #defines
    colours.encoders: each encoder's colours below the bottom layer (an encoderLeds cell of ___t___ or ___b___ comes to
              these), by its slot (qmk-hid-host's devices/arcboard_mk22.json): {"L_RING": {"still": "GREEN", "up":
              [0, 0], "down": "RED"}, ...}, every encoder, each a colour name or [hue, sat] as a led takes them: its
              colour, and its top (turning up) and bottom (turning down) leds' while it turns (encoder_leds.c)

a board, layers.json:
    {"version": 1, "template"?: {"id", "version"}, "homeBase"?: {"name", "id"}, "layers": [ {layer}, ... ],
     "keycodes"?: {name: {entry}}, "animations"?: {name: {preset}}}    the layers in the order the arrays list them; template names the template and
    version the board came from; homeBase (optional) names the Mac whose qmk-hid-host keeps this file, and isn't used
    here; keycodes (optional) are the custom keycodes the menu-bar app's Keycodes tab makes (custom-keycodes.md): the
    single ones (combo, modTap, layerTap, layer, oneShot, alias) become factory_keycodes.h's #defines, the behaviours
    (text, macro, tapHold) the factory_keycodes table at the end of layers.c, which the keyboard runs, numbered from
    CUSTOM_BASE in name order (factory_keycodes.h); action and qmk entries only carry a led and a description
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
          encoderLeds, pedalLeds and panelLeds
    dpad: DPADMAP's order, counter-clockwise from 12 o'clock, left half then right
    encoders: ENCODER_CCW_CW's order: left top lower, left top upper, left ring, right top lower, right top upper,
              right ring
    pedalKeys, pedalLeds: optional, the foot pedals' cells on this layer (arcpedals_mk2's layers-on-pedals.md: the
              pedals' layers are the keyboard's). A row per foot, left then right, each left, toe, ball, right (the
              PEDAL_* slots' order): keycodes the pedals know (QMK's, and their keymap.c's own), and colour names.
              Without them the layer's pedals are transparent. The keyboard's own layers.c ignores them; they make
              arcpedals_mk2's layers.c and layers.h (PEDALS_TARGET), with the pedals' indicators in the layer's colour
    panelLeds: optional, all ___t___ without it. the wing's led panel on this layer: a row per half, left then right,
              each the logo, then the logo's surround (the rest of the panel; config.h's RGB_PANEL_*), as leds take
              them (5.28.0, rgb_ledmaps.c's panel_colour). ___t___ is the layer below's, and below the bottom layer the
              panel's usual colours (rgb_ledmaps.c: cyan, and the base effect)
    animations: optional, the led animation presets by name (led-animations.md, R1): {"effect": "breathe", "pulse",
              "blink", "construction" or "rainbow", "period"?: ms, 200-20000, "depth"?: 0-100, "colour"?: a colour
              as a led takes one, "colour2"?: another, "stagger"?: true or false}. Defaults in ANIM_EFFECTS
    encoderAnims, encoderTurns: optional (R4, 5.33.0): a row of six in the encoders' order, each encoder's still colour's
              animation (a cell as ledAnims'), and its turn style: ___t___, "sides" or "meter". The highest active
              layer that sets one wins, whichever layer the colour comes from (encoder_leds.c)
    pedalAnims: optional (R6): shaped as pedalLeds, each pedal led's animation, a cell as ledAnims'. The pedals take
              them from qmk-hid-host's layer block; neither layers.c uses them
    ledAnims, dpadAnims: optional, no animations without them. shaped as leds and dpad: each cell ___t___ (none), a
              preset's name, or {"preset": name, ...} with the preset's fields it changes, not effect (5.30.0). A
              cell matters only where its layer gives the led its colour (rgb_ledmaps.c)
    animation: optional, the layer's own (led-animations.md, R2, 5.31.0): a preset's name, or {"preset": name, ...}
              as a cell, plus "targets"?: what it runs on, one or more of "leds" (those that fall through the layer to
              a lower one, construction as moving stripes), "fin" (its layer fin) and "wled" (WLED's layer segment);
              ["leds", "fin"] without it. Not on a host layer
    trackball: optional, the layer's trackball settings (trackball-and-haptics.md, T1, 5.36.0), every part and field
              optional, falling through to the layer below and then the keyboard's own settings: {"right": {ball},
              "left": {ball}, "automouse": {"on": true or false, "timeout": ms, 100-10000}}, a ball {"mode": "pointer",
              "scroll" or "off", "cpi": 100-12000 in 100s, "divisor": 1-64 (counts per scroll step), "invertX",
              "invertY", "swapXY": true or false}. Not on a host layer
    haptic: optional, the layer's haptics (trackball-and-haptics.md, T2, 5.38.0), each field optional, falling through
              to the layer below and then the keyboard's own settings: {"keys": E, "ring": E, "upper": E, "lower": E,
              "when": W}, E an effect (drivers/haptic/drv2605l.h's name without DRV2605L_EFFECT_, e.g.
              "SHARP_CLICK_100") or "OFF", W "press", "both" or "release" (when a key buzzes). Not on a host layer
    haptics, encoderHaptics: optional (T2, 5.38.0), shaped as keys and encoders: each key's (keys, thumbs, paddles,
              the dpad's presses) and each encoder turn's own haptic, over its layer's "haptic". A cell is ___t___
              (the layer's, then the layer below's), "OFF", an effect, or in haptics {"effect"?: E, "when"?: W}
    encoderLeds: optional, all ___t___ without it. each encoder (encoders' order) gets three colours, as leds take
              them: its own, then its counter-clockwise and clockwise turn colours (encoder_leds.c). ___t___ is the
              layer below's, and below the bottom layer the template's colours.encoders; ___b___ stops there at the
              template's colour
Exit codes: 0 done (or up to date), 1 out of date (--check), 2 bad template or board.
"""

import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
KEYBOARD_DIR = HERE.parent.parent
TEMPLATE_ID = "arcboard-mk22"
# the template the image is built from (board-templates.md), and its changelog
SOURCE = KEYBOARD_DIR / "board-templates" / TEMPLATE_ID / "template.json"
CHANGELOG = SOURCE.parent / "CHANGELOG.md"
# this keymap's board: at home base, a Mac's working copy (--format-board's default)
BOARD = HERE / "layers.json"
TEMPLATE_FIELDS = ["format", "id", "name", "version", "device"]
SEMVER = re.compile(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")
TARGET = HERE / "layers.c"
# the names layers.json uses, for a Mac without this repo (layers-on-keyboard.md): generated and committed, like layers.c
NAMES_TARGET = HERE / "layer-names.json"
# the template's colour names as #defines (board-templates.md, phase 2): keymap.h #includes it
COLOURS_TARGET = HERE / "template_colours.h"
COLOURS_HEADER = "keyboards/handwired/arcboard_mk22/keymaps/christrotter/template_colours.h"
# the encoders by slot (qmk-hid-host's devices/arcboard_mk22.json), in encoder_map's order: [half][ENCODER_INDEX_*]
ENCODER_SLOTS = [("L_TOP_LOWER", 0, "ENCODER_INDEX_TOP_LOWER"), ("L_TOP_UPPER", 0, "ENCODER_INDEX_TOP_UPPER"),
                 ("L_RING", 0, "ENCODER_INDEX_RING"), ("R_TOP_LOWER", 1, "ENCODER_INDEX_TOP_LOWER"),
                 ("R_TOP_UPPER", 1, "ENCODER_INDEX_TOP_UPPER"), ("R_RING", 1, "ENCODER_INDEX_RING")]
ENCODER_TURNS = ["still", "up", "down"] # encoder_leds.c's TURN_STILL, TURN_UP, TURN_DOWN
C_NAME = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
# the factory keycodes' names: single keycodes as #defines, behaviours as their numbers (custom-keycodes.md)
KEYCODES_TARGET = HERE / "factory_keycodes.h"
# both files as C data, compiled into the image so the keyboard can write them to its flash (layers_seed.c)
FILES_TARGET = HERE / "layer_files.inc"
QMK_DIR = HERE.parents[4]

KEY_ROWS = [12, 12, 12, 12, 10, 6, 10]
LED_ROWS = [12, 12, 12, 12, 10]
DPAD_HALF = 4
ENCODERS = 6
ENCODER_LEDS = 3 # its own, ccw, cw: encoder_leds.h's ENCODER_LED_*
PEDAL_ROWS = [4, 4] # a foot each, left then right: left, toe, ball, right
PEDAL_PARTS = ["pedalKeys", "pedalLeds"]
PANEL_ROWS = [2, 2] # a half each, left then right: the logo, the logo's surround
PANEL_PARTS = ["panelLeds"]
# a layer's led animations (led-animations.md, R1): shaped as leds and dpad
ANIM_PARTS = {"ledAnims": LED_ROWS, "dpadAnims": [DPAD_HALF, DPAD_HALF], "encoderAnims": [ENCODERS]}
# each encoder's turn style (R4, 5.33.0): one row in the encoders' order, ___t___ (the layer below's), sides (the side
# the turn heads towards lights) or meter (a bar that grows the way it turns, as far as the turning is fast)
TURN_PARTS = {"encoderTurns": [ENCODERS]}
# the pedals' led animations (R6): shaped as pedalLeds, cells as ledAnims'. the pedals take them from the host's layer
# block (qmk-hid-host's pedal_layers.rs), not compiled in; the keyboard ignores them
PEDAL_ANIM_PARTS = {"pedalAnims": PEDAL_ROWS}
TURN_STYLES = {"sides": 1, "meter": 2}
# each effect: its number in led_anims.h, and its defaults (period ms, depth %, colour, colour2)
ANIM_EFFECTS = {"breathe": (1, 3000, 60, None, None), "pulse": (2, 1500, 60, None, None), "blink": (3, 1000, 60, None, None),
                "construction": (4, 1500, 100, "YELLOW", None), "rainbow": (5, 4000, 100, None, None)}
ANIM_FIELDS = ["effect", "period", "depth", "colour", "colour2", "stagger"]
ANIM_PERIOD = (200, 20000)
ANIM_TABLE_MAX = 32 # led_anims.h's LED_ANIMS_MAX
ANIM_NONE = 255
# a layer's own animation (R2): its targets, as led_anims.h's LED_ANIM_TARGET_*s, and those it has without "targets"
ANIM_TARGETS = {"leds": 1, "fin": 2, "wled": 4}
ANIM_DEFAULT_TARGETS = ["leds", "fin"]
# the parts whose cells are colours: a name, or [hue, sat] for one without
LED_PARTS = ["leds", "dpad", "encoderLeds", "pedalLeds", "panelLeds"]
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


# a layer's trackball (trackball-and-haptics.md, T1): each part's fields in pointing_layers.h's order (TB_MODE, ...,
# TB_AUTOMOUSE_ON, ...), the parts by its TB_RIGHT, TB_LEFT, TB_AUTOMOUSE
TRACKBALL_BALL_FIELDS = ["mode", "cpi", "divisor", "invertX", "invertY", "swapXY"]
TRACKBALL_PARTS = {"right": TRACKBALL_BALL_FIELDS, "left": TRACKBALL_BALL_FIELDS, "automouse": ["on", "timeout"]}
TRACKBALL_MODES = ["pointer", "scroll", "off"]
TB_UNSET = 0xFFFF

# a layer's haptics (trackball-and-haptics.md, T2): the layer field's parts in haptic_layers.h's order (enum
# haptic_device, then when), the per-key parts' shapes, and when's values (HAPTIC_DEFAULT_FEEDBACK's numbers)
HAPTIC_FIELDS = ["ring", "upper", "lower", "keys", "when"]
HAPTIC_WHEN = {"press": 0, "both": 1, "release": 2}
HAPTIC_OFF = "OFF"
HAPTIC_PARTS = {"haptics": KEY_ROWS, "encoderHaptics": [2] * ENCODERS}
HAPTIC_CELL_FIELDS = ["effect", "when"]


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


def load_template(path=SOURCE):
    """The template, checked: its own fields, then its layers and keycodes as a board's."""
    try:
        data = json.loads(path.read_text())
    except (OSError, ValueError) as e:
        raise BadSource(f"can't read {path.name}: {e}")
    if data.get("format") != 1:
        raise BadSource('expected {"format": 1, ...}')
    if data.get("id") != path.parent.name:
        raise BadSource(f"id {data.get('id')!r} isn't its folder's name, {path.parent.name!r}")
    for field in ("name", "device"):
        if not isinstance(data.get(field), str) or not data[field]:
            raise BadSource(f"no {field}")
    if not isinstance(data.get("version"), str) or not SEMVER.fullmatch(data["version"]):
        raise BadSource(f"version {data.get('version')!r} isn't major.minor.patch")
    check_layers(data)
    check_colours(data.get("colours"))
    return data


def check_colours(colours):
    if not isinstance(colours, dict) or set(colours) != {"names", "encoders"}:
        raise BadSource('expected "colours": {"names": {...}, "encoders": {...}}')
    names = colours["names"]
    if not isinstance(names, dict):
        raise BadSource("colours.names must be an object")
    for name, value in names.items():
        if not C_NAME.fullmatch(name):
            raise BadSource(f"colours.names: {name!r} isn't a C name")
        if not (isinstance(value, str) and C_NAME.fullmatch(value)
                or isinstance(value, list) and len(value) in (2, 3) and all(type(v) is int and 0 <= v <= 255 for v in value)):
            raise BadSource(f"colours.names.{name}: a colour name, or [hue, sat] or [hue, sat, val]")
    encoders = colours["encoders"]
    slots = [slot for slot, _, _ in ENCODER_SLOTS]
    if not isinstance(encoders, dict) or sorted(encoders) != sorted(slots):
        raise BadSource(f"colours.encoders must have every encoder: {', '.join(slots)}")
    for slot, turns in encoders.items():
        if not isinstance(turns, dict) or list(turns) != ENCODER_TURNS:
            raise BadSource(f"colours.encoders.{slot}: expected {{\"still\", \"up\", \"down\"}}, in that order")
        for turn, cell in turns.items():
            if is_hue_sat(cell):
                if tuple(cell) in RESERVED_LEDS:
                    raise BadSource(f"colours.encoders.{slot}.{turn} is {RESERVED_LEDS[tuple(cell)]}: give a colour")
            elif not isinstance(cell, str) or not C_NAME.fullmatch(cell) or cell in SPECIAL_LEDS:
                raise BadSource(f"colours.encoders.{slot}.{turn}: a colour name or [hue, sat]")


def colours_header(template):
    """template_colours.h: the template's colour names as #defines, in its order."""
    out = ["// generated by gen-layers.py from board-templates/arcboard-mk22/template.json's colours.names",
           "// (board-templates.md): edit that, then run gen-layers.py (build.sh does). don't edit this",
           "// #included by keymap.h. no braces around another colour's name: #define HRM_SFT {GREEN} would",
           "// make LEDMAP's [3] see one item",
           "",
           "#pragma once",
           ""]
    for name, value in template["colours"]["names"].items():
        if isinstance(value, str):
            text = value
        else:
            text = "{" + ", ".join(str(v) for v in (value if len(value) == 3 else value + [255])) + "}"
        out.append(f"#define {name} {text}")
    return "\n".join(out) + "\n"


def encoder_colours(template, defines):
    """Each encoder's still, up and down colours as [h, s, v], in ENCODER_SLOTS' order."""
    out = []
    for slot, _, _ in ENCODER_SLOTS:
        row = []
        for turn in ENCODER_TURNS:
            cell = template["colours"]["encoders"][slot][turn]
            values = cell + [255] if isinstance(cell, list) else [int(v) for v in expand(defines, cell)]
            if len(values) != 3:
                raise BadSource(f"colours.encoders.{slot}.{turn}: {cell} isn't a colour")
            row.append(values)
        out.append(row)
    return out


def encoder_defaults_c(template, defines):
    """layers.c's encoder_default_colours: encoder_leds.c's colours below the bottom layer."""
    colours = encoder_colours(template, defines)
    out = ["// each encoder's colours below the bottom layer, from the template's colours.encoders: [left, right][encoder]",
           "// [still, up, down] (encoder_leds.c), as hsv",
           "const hsv_t encoder_default_colours[2][3][3] = {"]
    for half in (0, 1):
        out.append("    {")
        for (slot, h, index), row in zip(ENCODER_SLOTS, colours):
            if h != half:
                continue
            cells = ", ".join("{" + ", ".join(str(v) for v in c) + "}" for c in row)
            names = ", ".join(json.dumps(template["colours"]["encoders"][slot][t]) for t in ENCODER_TURNS)
            out.append(f"        [{index}] = {{{cells}}}, // {slot}: {names}")
        out.append("    },")
    out += ["};", ""]
    return out


def as_board(template):
    """The template as a board's layers.json holds it: what the image carries as layers-factory.json, and seeds a board
    from. template names where it came from."""
    board = {"version": 1, "template": {"id": template["id"], "version": template["version"]}, "layers": template["layers"]}
    for section in ("keycodes", "animations"):
        if section in template:
            board[section] = template[section]
    return board


def load(path):
    """A board (layers.json), checked."""
    try:
        data = json.loads(path.read_text())
    except (OSError, ValueError) as e:
        raise BadSource(f"can't read {path.name}: {e}")
    if data.get("version") != 1:
        raise BadSource('expected {"version": 1, "layers": [...]}')
    check_layers(data)
    return data


def check_layers(data):
    if not isinstance(data.get("layers"), list) or not data["layers"]:
        raise BadSource('expected "layers": [...]')
    names = set()
    for layer in data["layers"]:
        name = layer.get("name")
        if not isinstance(name, str) or not name.startswith("_") or name in names:
            raise BadSource(f"layer name {name!r}: missing, not _NAME, or listed twice")
        names.add(name)
        check_label_and_colour(name, layer)
        if "trackball" in layer:
            if layer.get("host"):
                raise BadSource(f"{name}: a host layer has no trackball")
            check_trackball(name, layer["trackball"])
        if "haptic" in layer:
            if layer.get("host"):
                raise BadSource(f"{name}: a host layer has no haptic")
            check_haptic(name, layer["haptic"])
        if layer.get("host"):
            if any(part in layer for part in HAPTIC_PARTS):
                raise BadSource(f"{name}: a host layer has no haptics")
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
        for part in PANEL_PARTS:
            if part in layer:
                check_rows(name, part, layer[part], PANEL_ROWS)
        for part, lengths in TURN_PARTS.items():
            if part in layer:
                check_rows(name, part, layer[part], lengths)
                for cell in layer[part][0]:
                    if cell != TRANSPARENT_LED and cell not in TURN_STYLES:
                        raise BadSource(f"{name}: {part}: {cell!r} is ___t___, {' or '.join(TURN_STYLES)}")
        for part, lengths in HAPTIC_PARTS.items():
            if part in layer:
                rows = layer[part]
                if not isinstance(rows, list) or [len(r) if isinstance(r, list) else -1 for r in rows] != lengths:
                    raise BadSource(f"{name}: {part} must be rows of {lengths}")
                for row in rows:
                    for cell in row:
                        check_haptic_cell(f"{name}: {part}", cell, part == "haptics")
    check_keycodes(data.get("keycodes", {}))
    check_animations(data)


def trackball_values(trackball):
    """A layer's trackball as pointing_layers.h's fields, in order, each its number or TB_UNSET."""
    out = []
    for part, fields in TRACKBALL_PARTS.items():
        given = trackball.get(part, {})
        for field in fields:
            value = given.get(field)
            if value is None:
                out.append(TB_UNSET)
            elif field == "mode":
                out.append(TRACKBALL_MODES.index(value))
            elif field == "cpi":
                out.append(value // 100)
            else:
                out.append(int(value))
    return out


def check_trackball(name, trackball):
    if not isinstance(trackball, dict) or set(trackball) - set(TRACKBALL_PARTS):
        raise BadSource(f"{name}: trackball: an object of {', '.join(TRACKBALL_PARTS)}")
    for part, given in trackball.items():
        where = f"{name}: trackball.{part}"
        if not isinstance(given, dict) or set(given) - set(TRACKBALL_PARTS[part]):
            raise BadSource(f"{where}: an object of {', '.join(TRACKBALL_PARTS[part])}")
        for field, value in given.items():
            if field == "mode":
                good = value in TRACKBALL_MODES
            elif field == "cpi":
                good = type(value) is int and 100 <= value <= 12000 and value % 100 == 0
            elif field == "divisor":
                good = type(value) is int and 1 <= value <= 64
            elif field == "timeout":
                good = type(value) is int and 100 <= value <= 10000
            else:
                good = type(value) is bool
            if not good:
                raise BadSource(f"{where}.{field}: {value!r} isn't allowed (gen-layers.py's help says what is)")


def trackball_c(data):
    """layers.c's layer_trackballs[] (pointing_layers.h)."""
    width = max(len(l["name"]) for l in data["layers"]) + 2
    out = ["// each layer's trackball settings (trackball-and-haptics.md, T1): pointing_layers.h's fields, TB_UNSET for none",
           "const layer_trackball_t layer_trackballs[] = {"]
    for layer in data["layers"]:
        values = trackball_values(layer.get("trackball", {}))
        cells = ", ".join("TB_UNSET" if v == TB_UNSET else str(v) for v in values)
        out.append(f"    {('[' + layer['name'] + ']').ljust(width)} = {{{{{cells}}}}},")
    out += ["};", "const uint8_t layer_trackball_layers = ARRAY_SIZE(layer_trackballs);", ""]
    return out


_haptic_effects = None


def haptic_effects():
    """drivers/haptic/drv2605l.h's effects, by name without DRV2605L_EFFECT_, in order (each its number), as
    qmk-hid-host's tools/gen-haptics.py reads them."""
    global _haptic_effects
    if _haptic_effects is None:
        header = (QMK_DIR / "drivers/haptic/drv2605l.h").read_text()
        body = re.search(r"typedef enum\s*\w*\s*\{([^}]*DRV2605L_EFFECT_CLEAR_SEQUENCE[^}]*)\}", header)
        if not body:
            raise BadSource("drv2605l.h: the effects enum wasn't found")
        members = [m.strip() for m in re.sub(r"//.*", "", body.group(1)).split(",") if m.strip()]
        if any("=" in m for m in members) or members[-1] != "DRV2605L_EFFECT_COUNT":
            raise BadSource("drv2605l.h: the effects enum isn't numbered by place, or doesn't end with its count")
        _haptic_effects = [m.removeprefix("DRV2605L_EFFECT_") for m in members[:-1]]
    return _haptic_effects


def haptic_effect_ok(value):
    """An effect as a layers.json cell names it: OFF, or an effect other than CLEAR_SEQUENCE (which is OFF)."""
    return value == HAPTIC_OFF or (isinstance(value, str) and value != "CLEAR_SEQUENCE" and value in haptic_effects())


def check_haptic(name, haptic):
    if not isinstance(haptic, dict) or set(haptic) - set(HAPTIC_FIELDS):
        raise BadSource(f"{name}: haptic: an object of {', '.join(HAPTIC_FIELDS)}")
    for field, value in haptic.items():
        good = value in HAPTIC_WHEN if field == "when" else haptic_effect_ok(value)
        if not good:
            raise BadSource(f"{name}: haptic.{field}: {value!r} isn't allowed (gen-layers.py's help says what is)")


def check_haptic_cell(where, cell, keys):
    if cell == TRANSPARENT_LED or haptic_effect_ok(cell):
        return
    if keys and isinstance(cell, dict) and cell and not set(cell) - set(HAPTIC_CELL_FIELDS) \
            and haptic_effect_ok(cell.get("effect", HAPTIC_OFF)) and cell.get("when", "press") in HAPTIC_WHEN:
        return
    raise BadSource(f"{where}: {cell!r} is ___t___, OFF, an effect" + (', or {"effect", "when"}' if keys else ""))


def haptic_value(value, field="effect"):
    """A haptic field's C value: 0 unset, else its number + 1 (OFF is CLEAR_SEQUENCE, 0, so 1), as haptic_layers.h."""
    if value is None or value == TRANSPARENT_LED:
        return "0"
    if field == "when":
        return f"HW({['PRESS', 'BOTH', 'RELEASE'][HAPTIC_WHEN[value]]})"
    return "HE(CLEAR_SEQUENCE)" if value == HAPTIC_OFF else f"HE({value})"


def haptic_cell_parts(cell):
    """A haptics cell's effect and when, None where it has none."""
    if isinstance(cell, dict):
        return cell.get("effect"), cell.get("when")
    return (None if cell == TRANSPARENT_LED else cell), None


def haptics_c(data):
    """layers.c's layer_haptics, key_haptics and encoder_haptics (haptic_layers.h); a layer with no cells of a part is
    left out, so all zero (unset)."""
    layers = [l for l in data["layers"] if not l.get("host")]
    size = f"{data['layers'][-1]['name']} + 1"
    width = max(len(l["name"]) for l in data["layers"]) + 2
    out = ["#if defined(HAPTIC_ENABLE)",
           "// each layer's haptics (trackball-and-haptics.md, T2): haptic_layers.h's fields, each its value + 1, 0 unset",
           f"const uint8_t layer_haptics[{size}][HAPTIC_LAYER_FIELDS] = {{"]
    for layer in layers:
        if "haptic" in layer:
            cells = ", ".join(haptic_value(layer["haptic"].get(f), f) for f in HAPTIC_FIELDS)
            out.append(f"    {('[' + layer['name'] + ']').ljust(width)} = {{{cells}}},")
    out += ["};", "// per layer, each key's effect, then its when, by matrix position (LAYOUT)",
            f"const uint8_t key_haptics[{size}][HAPTIC_CELL_FIELDS][MATRIX_ROWS][MATRIX_COLS] = {{"]
    for layer in layers:
        if "haptics" not in layer:
            continue
        out.append(f"    [{layer['name']}] = {{")
        for i, field in enumerate(HAPTIC_CELL_FIELDS):
            rows = [[haptic_value(haptic_cell_parts(c)[i], field) for c in row] for row in layer["haptics"]]
            out.append("        LAYOUT(")
            out += ["    " + line for line in grid(rows, widths_for([{"x": rows}], "x"))]
            out.append("        ),")
        out.append("    },")
    out += ["};", "// per layer, each encoder's counter-clockwise and clockwise turn's effect",
            f"const uint8_t encoder_haptics[{size}][NUM_ENCODERS][NUM_DIRECTIONS] = {{"]
    for layer in layers:
        if "encoderHaptics" in layer:
            cells = ", ".join("{" + ", ".join(haptic_value(c) for c in pair) + "}" for pair in layer["encoderHaptics"])
            out.append(f"    {('[' + layer['name'] + ']').ljust(width)} = {{{cells}}},")
    out += ["};", f"const uint8_t layer_haptic_layers = {size};", "#endif", ""]
    return out


def check_anim_fields(where, entry, preset, layer=False):
    """A preset's fields (preset: it is one, so effect is needed), or a cell's tuning of one (layer: a layer's own,
    which can also have targets)."""
    for key, value in entry.items():
        if key == "targets" and layer:
            if (not isinstance(value, list) or not value or len(set(value)) != len(value)
                    or any(t not in ANIM_TARGETS for t in value)):
                raise BadSource(f"{where}: targets is one or more of {', '.join(ANIM_TARGETS)}")
            continue
        if key == "effect":
            if not preset:
                raise BadSource(f"{where}: a cell can't change effect")
            if value not in ANIM_EFFECTS:
                raise BadSource(f"{where}: effect {value!r} isn't one of {', '.join(ANIM_EFFECTS)}")
        elif key == "period":
            if type(value) is not int or not ANIM_PERIOD[0] <= value <= ANIM_PERIOD[1]:
                raise BadSource(f"{where}: period is ms, {ANIM_PERIOD[0]}-{ANIM_PERIOD[1]}")
        elif key == "depth":
            if type(value) is not int or not 0 <= value <= 100:
                raise BadSource(f"{where}: depth is 0-100")
        elif key in ("colour", "colour2"):
            if is_hue_sat(value):
                if tuple(value) in RESERVED_LEDS:
                    raise BadSource(f"{where}: {key} is {RESERVED_LEDS[tuple(value)]}: give a colour")
            elif not isinstance(value, str) or not C_NAME.fullmatch(value) or value in SPECIAL_LEDS:
                raise BadSource(f"{where}: {key} is a colour name or [hue, sat]")
        elif key == "stagger":
            if type(value) is not bool:
                raise BadSource(f"{where}: stagger is true or false")
        elif not (key == "preset" and not preset):
            raise BadSource(f"{where}: unknown field {key!r}")
    if preset and "effect" not in entry:
        raise BadSource(f"{where}: no effect")


def check_animations(data):
    presets = data.get("animations", {})
    if not isinstance(presets, dict):
        raise BadSource('"animations" must be {name: {preset}}')
    for name, entry in presets.items():
        if not C_NAME.fullmatch(name.replace("-", "_")) or name == TRANSPARENT_LED or not isinstance(entry, dict):
            raise BadSource(f"animations.{name}: a name (letters, digits, - and _) and an object")
        check_anim_fields(f"animations.{name}", entry, True)
    for layer in data["layers"]:
        if "animation" in layer:
            where, cell = f"{layer['name']}: animation", layer["animation"]
            if layer.get("host"):
                raise BadSource(f"{where}: not on a host layer yet")
            if isinstance(cell, dict):
                check_anim_fields(where, cell, False, layer=True)
            name = cell.get("preset") if isinstance(cell, dict) else cell
            if not isinstance(name, str) or name not in presets:
                raise BadSource(f"{where}: {name!r} isn't one of the animations")
        for part, lengths in {**ANIM_PARTS, **PEDAL_ANIM_PARTS}.items():
            if part not in layer:
                continue
            if layer.get("host"):
                raise BadSource(f"{layer['name']}: a host layer has no {part}")
            rows = layer[part]
            if not isinstance(rows, list) or [len(r) if isinstance(r, list) else -1 for r in rows] != lengths:
                raise BadSource(f"{layer['name']}: {part} must be rows of {lengths}")
            for row in rows:
                for cell in row:
                    where = f"{layer['name']}: {part}"
                    if cell == TRANSPARENT_LED:
                        continue
                    if isinstance(cell, dict):
                        check_anim_fields(where, cell, False)
                        name = cell.get("preset")
                    else:
                        name = cell
                    if not isinstance(name, str) or name not in presets:
                        raise BadSource(f"{where}: {name!r} isn't one of the animations")


KEYCODE_KINDS = {"combo", "modTap", "layerTap", "layer", "oneShot", "alias", "text", "macro", "tapHold", "action", "qmk"}
# single keycodes are a QMK keycode expression under a name (factory_keycodes.h's #defines); behaviours are run by the
# keyboard (custom_keycodes.c), numbered from CUSTOM_BASE in name order
SINGLE_KINDS = ("combo", "modTap", "layerTap", "layer", "oneShot", "alias")
BEHAVIOUR_KINDS = ("text", "macro", "tapHold")
# a modifier's name in layers.json, its wrapper function and its MOD_ name (qmk-hid-host's custom_keycodes.rs, the same)
MODS = [("cmd", "LGUI", "MOD_LGUI"), ("shift", "LSFT", "MOD_LSFT"), ("ctrl", "LCTL", "MOD_LCTL"),
        ("option", "LALT", "MOD_LALT"), ("rcmd", "RGUI", "MOD_RGUI"), ("rshift", "RSFT", "MOD_RSFT"),
        ("rctrl", "RCTL", "MOD_RCTL"), ("roption", "RALT", "MOD_RALT")]
LAYER_OPS = ["MO", "TG", "TO", "TT", "DF", "OSL"]
TAP_HOLD_ACTIONS = ["tap", "hold", "doubleTap", "tapThenHold"]
# a holdMode as the keycode section's byte (0: the keyboard's setting)
HOLD_MODES = {"vial": 1, "permissive": 2}
# the keycode section's limits (layers-overlay.md, format 4); the keymap config.h's CUSTOM_KEYCODES_* say the same
MAX_BEHAVIOURS = 64
MAX_POOL = 4096
MAX_OVERRIDES = 16
MAX_WAIT_MS = 10000
MAX_TERM_MS = 5000
SECTION_FORMAT = 1
ENTRY_TAP_HOLD, ENTRY_MACRO = 1, 2
STEP_TEXT, STEP_TAP, STEP_DOWN, STEP_UP, STEP_WAIT = 1, 2, 3, 4, 5


def check_keycodes(keycodes):
    """The custom keycodes' shape (custom-keycodes.md): names, kinds and each kind's fields. Single keycodes become
    factory_keycodes.h's #defines, behaviours layers.c's factory_keycodes; the compiler says whether a keycode in them
    is one."""
    if not isinstance(keycodes, dict):
        raise BadSource("keycodes: expected {name: {kind, ...}}")
    for name, entry in keycodes.items():
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,23}", name):
            raise BadSource(f"keycodes: {name!r} isn't a keycode name")
        if not isinstance(entry, dict) or entry.get("kind") not in KEYCODE_KINDS:
            raise BadSource(f"keycodes.{name}: no kind, or not one of {', '.join(sorted(KEYCODE_KINDS))}")
        if entry["kind"] in SINGLE_KINDS:
            keycode_expression(name, entry)
        elif entry["kind"] in BEHAVIOUR_KINDS:
            behaviour_bytes(name, entry, keycodes)
        hold_mode = entry.get("holdMode")
        if hold_mode is not None and (hold_mode not in HOLD_MODES or entry["kind"] not in ("modTap", "layerTap", "tapHold")):
            raise BadSource(f"keycodes.{name}: holdMode is {' or '.join(HOLD_MODES)}, on a modTap, layerTap or tapHold")
    count = sum(1 for e in keycodes.values() if e["kind"] in BEHAVIOUR_KINDS)
    if count > MAX_BEHAVIOURS:
        raise BadSource(f"keycodes: {count} behaviours (text, macro, tapHold), over {MAX_BEHAVIOURS}")
    overrides = sum(1 for e in keycodes.values() if e["kind"] in ("modTap", "layerTap") and "holdMode" in e)
    if overrides > MAX_OVERRIDES:
        raise BadSource(f"keycodes: {overrides} mod-taps and layer-taps with a holdMode, over {MAX_OVERRIDES}")
    pool = sum(len(behaviour_bytes(n, e, keycodes)[1] or []) for n, e in keycodes.items() if e["kind"] in BEHAVIOUR_KINDS)
    if pool > MAX_POOL:
        raise BadSource(f"keycodes: the texts and macros take {pool} bytes, over {MAX_POOL}")


def field(name, entry, key):
    value = entry.get(key)
    if not isinstance(value, str) or not value.strip():
        raise BadSource(f"keycodes.{name}: no {key}")
    return value.strip()


def mod_list(name, entry):
    mods = entry.get("mods")
    if not isinstance(mods, list) or not mods:
        raise BadSource(f"keycodes.{name}: no mods")
    out = []
    for m in mods:
        found = [x for x in MODS if x[0] == m]
        if not found:
            raise BadSource(f"keycodes.{name}: unknown modifier {m!r}")
        out.append(found[0])
    return out


def mod_mask(name, entry):
    mods = mod_list(name, entry)
    if any(m[0].startswith("r") for m in mods) and any(not m[0].startswith("r") for m in mods):
        raise BadSource(f"keycodes.{name}: left and right modifiers can't be mixed here")
    return " | ".join(m[2] for m in mods)


def keycode_expression(name, entry):
    """A single keycode's QMK expression, as qmk-hid-host's custom_keycodes.rs `expression` writes it."""
    kind = entry["kind"]
    if kind == "combo":
        out = field(name, entry, "key")
        for m in reversed(mod_list(name, entry)):
            out = f"{m[1]}({out})"
        return out
    if kind == "modTap":
        return f"MT({mod_mask(name, entry)}, {field(name, entry, 'tap')})"
    if kind == "layerTap":
        return f"LT({field(name, entry, 'layer')}, {field(name, entry, 'tap')})"
    if kind == "layer":
        op = field(name, entry, "op")
        if op not in LAYER_OPS:
            raise BadSource(f"keycodes.{name}: unknown layer key {op}")
        return f"{op}({field(name, entry, 'layer')})"
    if kind == "oneShot":
        return f"OSL({field(name, entry, 'layer')})" if "layer" in entry else f"OSM({mod_mask(name, entry)})"
    return field(name, entry, "keycode")  # alias


def keycode_bytes(expr):
    """A keycode as the section's two bytes, big-endian, left for the compiler to number."""
    return [f"KEYCODE_HI({expr})", f"KEYCODE_LO({expr})"]


def action_keycode(name, entry, key, keycodes):
    """A tap / hold action, or a macro step's keycode: a keycode expression, or another keycode's name, which can't be a
    tap / hold (the keyboard doesn't nest them); None for nothing."""
    value = entry.get(key)
    if value is None:
        return None
    if not isinstance(value, str) or not value.strip():
        raise BadSource(f"keycodes.{name}: {key} must be a keycode or null")
    other = keycodes.get(value.strip())
    if isinstance(other, dict) and other.get("kind") == "tapHold":
        raise BadSource(f"keycodes.{name}: {key} is {value}, a tap / hold: they don't nest")
    return value.strip()


def text_bytes(name, text):
    if not isinstance(text, str) or not text:
        raise BadSource(f"keycodes.{name}: no text")
    if any(not (32 <= ord(c) < 127 or c in "\n\t") for c in text):
        raise BadSource(f"keycodes.{name}: text is printable ASCII, tabs and newlines (what QMK's send_string types)")
    return [str(ord(c)) for c in text] + ["0"]


def macro_steps(name, entry):
    if entry["kind"] == "text":
        return [{"text": entry.get("text")}]
    steps = entry.get("steps")
    if not isinstance(steps, list) or not steps:
        raise BadSource(f"keycodes.{name}: no steps")
    return steps


def behaviour_bytes(name, entry, keycodes):
    """A behaviour as the keycode section has it: (a tap / hold's 10 bytes after its index, kind, hold mode and pad, or
    None; a text's or macro's steps for the pool, or None), each a list of C byte expressions."""
    if entry["kind"] == "tapHold":
        out = []
        for key in TAP_HOLD_ACTIONS:
            out += keycode_bytes(action_keycode(name, entry, key, keycodes) or "KC_NO")
        if not entry.get("tap") and not entry.get("hold"):
            raise BadSource(f"keycodes.{name}: a tap / hold needs a tap or a hold")
        term = entry.get("term", 0)
        if type(term) is not int or not 0 <= term <= MAX_TERM_MS:
            raise BadSource(f"keycodes.{name}: term is milliseconds, 0-{MAX_TERM_MS} (0: the keyboard's)")
        return out + [str(term >> 8), str(term & 0xFF)], None
    pool = []
    for step in macro_steps(name, entry):
        if not isinstance(step, dict) or len(step) != 1:
            raise BadSource(f"keycodes.{name}: a step is one of text, tap, down, up, wait")
        (key, value), = step.items()
        if key == "text":
            pool += [str(STEP_TEXT)] + text_bytes(name, value)
        elif key in ("tap", "down", "up"):
            tag = {"tap": STEP_TAP, "down": STEP_DOWN, "up": STEP_UP}[key]
            keycode = action_keycode(name, step, key, keycodes)
            if keycode is None:
                raise BadSource(f"keycodes.{name}: a {key} step needs a keycode")
            pool += [str(tag)] + keycode_bytes(keycode)
        elif key == "wait":
            if type(value) is not int or not 0 <= value <= MAX_WAIT_MS:
                raise BadSource(f"keycodes.{name}: a wait is milliseconds, 0-{MAX_WAIT_MS}")
            pool += [str(STEP_WAIT), str(value >> 8), str(value & 0xFF)]
        else:
            raise BadSource(f"keycodes.{name}: a step is one of text, tap, down, up, wait, not {key}")
    return None, pool


def behaviours(data):
    """The behaviours, numbered from CUSTOM_BASE in name order, as qmk-hid-host numbers them."""
    keycodes = data.get("keycodes", {})
    return [(n, keycodes[n]) for n in sorted(keycodes) if keycodes[n]["kind"] in BEHAVIOUR_KINDS]


def check_names(data):
    """A keycode's name can't be a QMK keycode, a keycode function or a layer: its #define would change what they mean.
    A qmk entry is the other way round, and an action has to be one of the keymap's or the keyboard's own."""
    qmk_keycodes, qmk_functions = qmk_keycode_names()
    layers = {l["name"] for l in data["layers"]}
    own = set()
    for path in ACTION_HEADERS:
        text = read_header(path) or ""
        own |= set(re.findall(r"X\(([A-Za-z][A-Za-z0-9_]*)\)", text))
        own |= set(re.findall(r"^\s+([A-Z][A-Z0-9_]+)\s*=\s*0x[0-9A-Fa-f]+,", text, re.M))
    for name, entry in data.get("keycodes", {}).items():
        kind = entry["kind"]
        if kind == "qmk":
            if name not in qmk_keycodes:
                raise BadSource(f"keycodes.{name}: a qmk entry has to be one of QMK's keycodes")
        elif kind == "action":
            if name not in own:
                raise BadSource(f"keycodes.{name}: an action has to be one of keymap.h's or the keyboard's own")
        elif name in qmk_keycodes or name in qmk_functions or name in layers:
            raise BadSource(f"keycodes.{name} is already QMK's or a layer's name")


def keycodes_header(data):
    """factory_keycodes.h: each single keycode as a #define of its QMK expression, and each behaviour as its number."""
    keycodes = data.get("keycodes", {})
    out = ["// generated by gen-layers.py from the board template's keycodes (custom-keycodes.md, board-templates.md):",
           "// edit board-templates/arcboard-mk22/template.json, then run gen-layers.py (build.sh does). don't edit this",
           "// #included by keymap.h, after the keymap's own keycodes (CUSTOM_KEYCODE_LIST)",
           "#pragma once",
           "",
           "// single keycodes: a QMK keycode under a name of its own"]
    for name in sorted(keycodes):
        if keycodes[name]["kind"] in SINGLE_KINDS:
            out.append(f"#define {name} {keycode_expression(name, keycodes[name])}")
    out += ["",
            "// behaviours (text, macro, tap / hold), numbered from CUSTOM_BASE in name order as qmk-hid-host numbers them;",
            "// the keyboard runs them (custom_keycodes.c) from layers.c's factory_keycodes, or a layers.bin's over it"]
    numbered = behaviours(data)
    for i, (name, entry) in enumerate(numbered):
        out.append(f"#define {name} (CUSTOM_BASE + {i}) // {entry['kind']}")
    out += ["", f"#define FACTORY_BEHAVIOURS {len(numbered)}", ""]
    return "\n".join(out)


def keycode_section(data):
    """layers.c's factory_keycodes: the factory behaviours and hold mode overrides as layers.bin's keycode section has
    them (layers-overlay.md, format 4), every behaviour given, the keycodes left for the compiler to number."""
    keycodes = data.get("keycodes", {})
    numbered = behaviours(data)
    overrides = [(n, keycodes[n]) for n in sorted(keycodes)
                 if keycodes[n]["kind"] in ("modTap", "layerTap") and "holdMode" in keycodes[n]]
    out = ["// the factory behaviours (the template's text, macro and tapHold keycodes) and the mod-taps and layer-taps with",
           "// a hold mode of their own, in layers.bin's keycode section format (layers-overlay.md, format 4): custom_keycodes.c",
           "// reads it, and a layers.bin's section over it",
           "#define KEYCODE_HI(kc) (uint8_t)((uint16_t)(kc) >> 8)",
           "#define KEYCODE_LO(kc) (uint8_t)((uint16_t)(kc) & 0xFF)",
           "const uint8_t factory_keycodes[] = {",
           f"    {SECTION_FORMAT}, {len(numbered)}, {len(numbered)}, {len(overrides)}, // format, behaviours, given here, hold mode overrides"]
    pool, macros = [], []
    for i, (name, entry) in enumerate(numbered):
        mode = HOLD_MODES.get(entry.get("holdMode"), 0)
        fixed, steps = behaviour_bytes(name, entry, keycodes)
        if fixed is not None:
            out.append(f"    // {name}: tap / hold")
            out.append(f"    {i}, {ENTRY_TAP_HOLD}, {mode}, 0, " + ", ".join(fixed) + ",")
        else:
            at = len(pool)
            pool += steps
            macros.append((name, entry, steps))
            out.append(f"    // {name}: {entry['kind']}, {len(steps)} bytes at {at}")
            out.append(f"    {i}, {ENTRY_MACRO}, 0, 0, {at >> 8}, {at & 0xFF}, {len(steps) >> 8}, {len(steps) & 0xFF}, 0, 0, 0, 0, 0, 0,")
    for name, entry in overrides:
        out.append(f"    // {name}: {entry['holdMode']}")
        out.append(f"    " + ", ".join(keycode_bytes(name)) + f", {HOLD_MODES[entry['holdMode']]}, 0,")
    out.append(f"    {len(pool) >> 8}, {len(pool) & 0xFF}, // the macro pool's length")
    for name, entry, steps in macros:
        # json.dumps: a comment can't end in a backslash, which would carry it onto the next line
        what = json.dumps(entry.get("text")) if entry["kind"] == "text" else json.dumps(entry.get("steps"))
        out.append(f"    // {name}: {what}")
        out.append("    " + ", ".join(steps) + ",")
    out += ["};", "const uint16_t factory_keycodes_size = sizeof(factory_keycodes);",
            "#undef KEYCODE_HI", "#undef KEYCODE_LO", ""]
    return out


def filled(layer):
    """A host layer as the transparent layer it is in flash; a layer without encoderLeds or panelLeds with them all
    transparent."""
    if not layer.get("host"):
        return {"encoderLeds": [[TRANSPARENT_LED] * ENCODER_LEDS for _ in range(ENCODERS)],
                "panelLeds": [[TRANSPARENT_LED] * n for n in PANEL_ROWS], **layer}
    return {
        "name": layer["name"],
        "keys": [[TRANSPARENT_KEY] * n for n in KEY_ROWS],
        "leds": [[TRANSPARENT_LED] * n for n in LED_ROWS],
        "dpad": [[TRANSPARENT_LED] * DPAD_HALF for _ in range(2)],
        "encoders": [[TRANSPARENT_KEY] * 2 for _ in range(ENCODERS)],
        "encoderLeds": [[TRANSPARENT_LED] * ENCODER_LEDS for _ in range(ENCODERS)],
        "panelLeds": [[TRANSPARENT_LED] * n for n in PANEL_ROWS],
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


def anim_colour(defines, where, cell):
    """An animation's colour as [h, s]."""
    values = list(cell) if isinstance(cell, list) else [int(v) for v in expand(defines, cell)]
    if len(values) < 2:
        raise BadSource(f"{where}: {cell} isn't a colour")
    return [int(values[0]), int(values[1])]


def anim_tables(data, defines):
    """The led animations as the keyboard holds them (led_anims.h): each distinct one resolved (a preset, a cell's tuning
    over it, the effect's defaults under both) as (effect, period, depth, colour, colour2, stagger, where), and per layer
    each led part's cells as entry numbers (ANIM_NONE for none). Entries in the order first used, layer by layer."""
    presets = data.get("animations", {})
    table, maps = [], {}

    def entry_of(where, cell):
        name = cell["preset"] if isinstance(cell, dict) else cell
        tuning = {k: v for k, v in cell.items() if k not in ("preset", "targets")} if isinstance(cell, dict) else {}
        fields = {**presets[name], **tuning}
        number, period, depth, colour, colour2 = ANIM_EFFECTS[fields["effect"]]
        where = f"{where}: {name}"
        colour = fields.get("colour", colour)
        colour2 = fields.get("colour2", colour2)
        entry = (number, fields.get("period", period), fields.get("depth", depth),
                 anim_colour(defines, where, colour) if colour is not None else None,
                 anim_colour(defines, where, colour2) if colour2 is not None else None,
                 bool(fields.get("stagger", False)))
        match = next((i for i, (e, _) in enumerate(table) if e == entry), None)
        if match is None:
            if len(table) == ANIM_TABLE_MAX:
                raise BadSource(f"more than {ANIM_TABLE_MAX} different animations")
            table.append((entry, name if not tuning else f"{name}, tuned"))
            match = len(table) - 1
        return match

    for layer in data["layers"]:
        if layer.get("host"):
            continue
        if "animation" in layer:
            cell = layer["animation"]
            targets = cell.get("targets", ANIM_DEFAULT_TARGETS) if isinstance(cell, dict) else ANIM_DEFAULT_TARGETS
            maps[(layer["name"], "animation")] = (entry_of(f"{layer['name']}: animation", cell),
                                                  sum(ANIM_TARGETS[t] for t in targets))
        for part, lengths in ANIM_PARTS.items():
            rows = layer.get(part)
            if not rows:
                continue
            out = []
            for row in rows:
                cells = []
                for cell in row:
                    if cell == TRANSPARENT_LED:
                        cells.append(ANIM_NONE)
                        continue
                    cells.append(entry_of(f"{layer['name']}: {part}", cell))
                out.append(cells)
            maps[(layer["name"], part)] = out
    return table, maps


def anim_c(data, defines):
    """layers.c's led animation tables (led_anims.c)."""
    table, maps = anim_tables(data, defines)
    effect_names = {number: name.upper() for name, (number, *_) in ANIM_EFFECTS.items()}
    out = ["// the led animations (led-animations.md): each different one the layers use, its preset with any cell's tuning",
           "// resolved, then per layer each key led's (LEDMAP's order) and dpad led's (DPADMAP's) entry, A_NONE for none.",
           "// a layer file with animations of its own replaces all of these (layers_overlay.c)",
           "#define A_NONE LED_ANIM_NONE",
           "const led_anim_t led_anim_table[LED_ANIMS_MAX] = {"]
    for i, ((number, period, depth, colour, colour2, stagger), where) in enumerate(table):
        flags = (1 if stagger else 0) | (2 if colour else 0) | (4 if colour2 else 0)
        h, s_ = colour or [0, 0]
        h2, s2 = colour2 or [0, 0]
        out.append(f"    [{i}] = {{LED_ANIM_{effect_names[number]}, {depth}, {period}, {h}, {s_}, {h2}, {s2}, {flags}}}, // {where}")
    out += ["};", f"const uint8_t led_anim_count = {len(table)};", "",
            "const key_animmap key_animmaps[] = {"]
    names = [l["name"] for l in data["layers"]]
    width = max(len(n) for n in names) + 2
    for name in names:
        rows = maps.get((name, "ledAnims"))
        label = f"[{name}]".ljust(width)
        if not rows:
            out.append(f"    {label} = {{[0 ... RGB_LEDMAP_PER_HALF * 2 - 1] = A_NONE}},")
            continue
        text = [[("A_NONE" if c == ANIM_NONE else str(c)) for c in row] for row in rows]
        out.append(f"    {label} = LEDMAP(")
        out += grid(text, widths_for([{"r": text}], "r"))
        out.append("    ),")
    out += ["};", "const uint8_t led_animmap_layers = ARRAY_SIZE(key_animmaps);", "const dpad_animmap dpad_animmaps[] = {"]
    for name in names:
        rows = maps.get((name, "dpadAnims"))
        label = f"[{name}]".ljust(width)
        if not rows:
            out.append(f"    {label} = {{[0 ... RGB_DPAD_COUNT * 2 - 1] = A_NONE}},")
            continue
        cells = [("A_NONE" if c == ANIM_NONE else str(c)) for half in rows for c in half]
        out.append(f"    {label} = DPADMAP({', '.join(cells)}),")
    out += ["};", "", "// each encoder's still animation and turn style (R4), per layer in the encoders' order; 0 for ___t___",
            "const encoder_animmap encoder_animmaps[] = {"]
    turn_rows = {l["name"]: l.get("encoderTurns", [[TRANSPARENT_LED] * ENCODERS])[0] for l in data["layers"]}
    for name in names:
        rows = maps.get((name, "encoderAnims"))
        label = f"[{name}]".ljust(width)
        cells = [("A_NONE" if c == ANIM_NONE else str(c)) for c in rows[0]] if rows else ["A_NONE"] * ENCODERS
        turns = [str(TURN_STYLES.get(t, 0)) for t in turn_rows[name]]
        out.append(f"    {label} = {{{{{', '.join(cells)}}}, {{{', '.join(turns)}}}}},")
    out += ["};", "const uint8_t encoder_animmap_layers = ARRAY_SIZE(encoder_animmaps);",
            "", "// each layer's own animation (R2): its entry and its LED_ANIM_TARGET_*s", "const layer_anim_t layer_anims[] = {"]
    for name in names:
        entry, targets = maps.get((name, "animation"), (None, 0))
        label = f"[{name}]".ljust(width)
        out.append(f"    {label} = {{{'A_NONE' if entry is None else entry}, {targets}}},")
    out += ["};", "const uint8_t layer_anim_layers = ARRAY_SIZE(layer_anims);", "#undef A_NONE", ""]
    return out


HOST_NOTES = {
    "keys": "all transparent here: app_profile.c's keymap_key_to_keycode fills it from the live profile",
    "dpad": "from the profile, in rgb_ledmaps.c",
    "leds": "key leds don't take profile colours yet",
    "encoders": "from the profile, in app_profile.c",
    "encoderLeds": "from the profile, in encoder_leds.c",
}


def generate(data, defines, encoder_defaults):
    layers = data["layers"]
    full = [as_c(filled(l)) for l in layers]
    host = {l["name"] for l in layers if l.get("host")}
    name_width = max(len(l["name"]) for l in layers) + 2
    out = [
        "// generated by gen-layers.py from board-templates/arcboard-mk22/template.json: edit that, then run gen-layers.py",
        "// (build.sh does). don't edit this",
        "// #included by keymap.c. the layer enum is in arcboard_mk22.h; colour names are in rgb_ledmaps.h and template_colours.h",
        "",
        '#include "pointing_layers.h"',
        '#include "haptic_layers.h"',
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
        "// colours (encoder_leds.c); ___t___ is the layer below's, and the template's below the bottom one",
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
    out += encoder_defaults

    out += [
        "// the wing's led panel, per layer: each half's logo, then the logo's surround, left half first (rgb_ledmaps.c);",
        "// ___t___ is the layer below's, and below the bottom one the panel's usual colours (rgb_ledmaps.c)",
        "const panelmap panelmaps[] = {",
    ]
    pled_width = max(len(c) for l in full for half in l["panelLeds"] for c in half)
    for layer in full:
        label = f"[{layer['name']}]".ljust(name_width)
        halves = ", ".join("{" + ", ".join(c.ljust(pled_width) if i == 0 else c for i, c in enumerate(half)) + "}"
                           for half in layer["panelLeds"])
        out.append(f"    {label} = {{{halves}}},")
    out += ["};", ""]

    out.append("const ledmap ledmaps[] = {")
    widths = widths_for(full, "leds")
    for layer in full:
        note = f" // {HOST_NOTES['leds']}" if layer["name"] in host else ""
        out.append(f"    [{layer['name']}] = LEDMAP({note}")
        out += grid(layer["leds"], widths)
        out.append("    ),")
    out += ["};", ""]
    out += anim_c(data, defines)
    out += trackball_c(data)
    out += haptics_c(data)
    out += keycode_section(data)
    return "\n".join(line.rstrip() for line in out)


def canonical_template(data):
    """The template as written: its own fields one a line, then the layers and keycodes as a board's."""
    head = [f'  "{field}": {json.dumps(data[field])},' for field in TEMPLATE_FIELDS]
    tail = []
    if "colours" in data:
        c = data["colours"]
        tail = ['  "colours": {', '    "names": {']
        tail.append(",\n".join(f"      {json.dumps(k)}: {json.dumps(v)}" for k, v in c["names"].items()))
        tail += ["    },", '    "encoders": {']
        tail.append(",\n".join(f"      {json.dumps(k)}: {json.dumps(v)}" for k, v in c["encoders"].items()))
        tail += ["    }", "  }"]
    return canonical_json(data, head, tail)


def canonical_json(data, head=None, tail=()):
    """layers.json as written: one row per line, so a change to a key is a one-line diff. head: the lines before the
    layers instead of a board's (canonical_template)."""
    def row(cells):
        return "[" + ", ".join(json.dumps(c, sort_keys=True) for c in cells) + "]"

    lines = ["{"]
    if head is not None:
        lines += head
    else:
        lines.append('  "version": 1,')
    # the template and version the board came from (board-templates.md): id, then version. qmk-hid-host writes it the
    # same way
    if head is None and isinstance(data.get("template"), dict):
        tpl = {k: data["template"][k] for k in ("id", "version") if k in data["template"]}
        lines.append(f'  "template": {json.dumps(tpl)},')
    # the Mac that keeps this repo's file (layers-on-keyboard.md, "Home base"); qmk-hid-host writes it the same way
    if head is None and isinstance(data.get("homeBase"), dict):
        home = {k: data["homeBase"][k] for k in ("name", "id") if k in data["homeBase"]}
        lines.append(f'  "homeBase": {json.dumps(home)},')
    lines.append('  "layers": [')
    for i, layer in enumerate(data["layers"]):
        fields = [f'"name": {json.dumps(layer["name"])}']
        if layer.get("host"):
            fields.append('"host": true')
        for field in ("label", "colour", "animation", "trackball", "haptic"):
            if field in layer:
                fields.append(f'"{field}": {json.dumps(layer[field], sort_keys=True)}')
        if not layer.get("host"):
            for field in ("keys", "leds", "dpad", "encoders", "encoderLeds", *PEDAL_PARTS, *PANEL_PARTS, *ANIM_PARTS, *TURN_PARTS,
                          *PEDAL_ANIM_PARTS, *HAPTIC_PARTS):
                if field not in layer:
                    continue
                inner = ",\n".join("        " + row(r) for r in layer[field])
                fields.append(f'"{field}": [\n{inner}\n      ]')
        body = ",\n      ".join(fields)
        lines.append("    {\n      " + body + "\n    }" + ("," if i < len(data["layers"]) - 1 else ""))
    # the custom keycodes (custom-keycodes.md), one a line by name, each entry's fields sorted; qmk-hid-host's
    # layer_file.rs and the menu-bar app's LayerFile.swift write them the same way
    # then the animation presets (led-animations.md), the same way
    lines.append("  ]")
    for section in ("keycodes", "animations"):
        if not isinstance(data.get(section), dict):
            continue
        lines[-1] += ","
        if data[section]:
            lines.append(f'  "{section}": {{')
            lines.append(",\n".join(f"    {json.dumps(name)}: {json.dumps(data[section][name], sort_keys=True)}"
                                    for name in sorted(data[section])))
            lines.append("  }")
        else:
            lines.append(f'  "{section}": {{}}')
    if tail:
        lines[-1] += ","
        lines += tail
    lines += ["}", ""]
    return "\n".join(lines)


# layer-names.json: the colour names, the keymap's own keycodes and its keycode #defines, read from the headers the
# same way qmk-hid-host's menu-bar app reads them from this repo (macos/Layers.swift: cDefines, LedColours,
# KeymapNames), so a Mac without the repo can show and edit layers.json (layers-on-keyboard.md). Keep them in step.
COLOUR_HEADERS = ["quantum/color.h", "keyboards/handwired/arcboard_mk22/arcboard_mk22.h",
                  "keyboards/handwired/arcboard_mk22/keymaps/christrotter/rgb_ledmaps.h", COLOURS_HEADER]
KEYMAP_HEADERS = ["keyboards/handwired/arcboard_mk22/keymaps/christrotter/keymap.h",
                  "keyboards/handwired/arcboard_mk22/keymaps/christrotter/factory_keycodes.h",
                  "keyboards/handwired/arcboard_mk22/arcboard_mk22.h"]
# where the keyboard actions (CUSTOM_KEYCODE_LIST, the keyboard's enum) are
ACTION_HEADERS = [KEYMAP_HEADERS[0], KEYMAP_HEADERS[2]]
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


def layer_names(data, generated):
    defines, colours = {}, []
    for path in COLOUR_HEADERS:
        text = generated[path] if path in generated else read_header(path)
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
        text = generated.get(path) if path in generated else read_header(path) or ""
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
        # each encoder's colours below the bottom layer (the template's colours.encoders), by slot, as [h, s, v]
        "encoders": [{"slot": slot, **dict(zip(ENCODER_TURNS, row))}
                     for (slot, _, _), row in zip(ENCODER_SLOTS, encoder_colours(data, defines))],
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
    lines += ["  ],", f'  "defines": {json.dumps(names["defines"], indent=4)}'.replace("\n}", "\n  }") + ",", '  "encoders": [']
    lines += [f"    {json.dumps(e)}," for e in names["encoders"]]
    lines[-1] = lines[-1].rstrip(",")
    lines += ["  ]", "}"]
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
    lines = ["// generated by gen-layers.py from the board template (as a board holds it: --factory) and layer-names.json:",
             "// don't edit. #included by layers_seed.c, which writes them to the keyboard's flash as layers-factory.json",
             "// and layer-names.json (layers-on-keyboard.md, board-templates.md)",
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


def colour_defines(generated=None):
    defines = {}
    for path in COLOUR_HEADERS:
        text = (generated or {}).get(path) or read_header(path)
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


def generate_pedals(data, generated):
    order = keyboard_layer_enum()
    by_name = {l["name"]: l for l in data["layers"]}
    missing = [n for n in order if n not in by_name] + [n for n in by_name if n not in order]
    if missing:
        raise BadSource(f"the template and {KEYBOARD_HEADER.name}'s enum differ: {', '.join(missing)}")
    defines = colour_defines(generated)
    head = ["// generated by the mk22's gen-layers.py from its board template (keyboards/handwired/arcboard_mk22/board-templates):",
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
    if "--format-board" in argv:
        rest = argv[argv.index("--format-board") + 1:]
        path = Path(rest[0]) if rest else BOARD
        try:
            path.write_text(canonical_json(load(path)))
        except BadSource as e:
            print(f"ERROR: {path.name}: {e}", file=sys.stderr)
            return 2
        print(f"INFO: formatted {path}")
        return 0
    try:
        template = load_template()
    except BadSource as e:
        print(f"ERROR: {SOURCE.parent.name}/{SOURCE.name}: {e}", file=sys.stderr)
        return 2
    if "--format" in argv:
        SOURCE.write_text(canonical_template(template))
        print(f"INFO: formatted {SOURCE.parent.name}/{SOURCE.name}")
        return 0
    data = as_board(template)
    factory = canonical_json(data)
    if "--factory" in argv:
        sys.stdout.write(factory)
        return 0
    try:
        check_names(data)
        header = keycodes_header(data)
        colours = colours_header(template)
        generated = {KEYMAP_HEADERS[1]: header, COLOURS_HEADER: colours}
        defines = colour_defines(generated)
        names = names_json(layer_names(template, generated))
        outputs = [(TARGET, generate(data, defines, encoder_defaults_c(template, defines))), (KEYCODES_TARGET, header),
                   (COLOURS_TARGET, colours), (NAMES_TARGET, names), (FILES_TARGET, layer_files(factory.encode(), names.encode()))]
        if PEDALS_DIR.is_dir():
            pedals, pedals_header = generate_pedals(data, generated)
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
