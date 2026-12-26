# Custom keycodes, made in the app

> From 6.0.0 the keycodes are in the keyboard's `keycodes` file ([`layer-files.md`](layer-files.md)): the same binary section as described here, then the JSON. They're made on Arc Host's Keycodes page. The parts on `layers.json`, `layers.bin` and the app's tab are about firmware before that.

Every keymap-level keycode (`HOME_E`, `GDOCZMIN`, `KC_YAY`, `KC_FINDER`, ...) is made in the menu-bar app's **Keycodes** tab and kept as data in `layers.json`, not hand-written in `keymap.h` and `keymap.c`. The keymap's current ones become the factory set. The keyboard runs the ones that need code (text, macros, tap/hold) from `layers.bin`, as it does the layer cells. The user's spec (2026-12-18, `improvements.md`'s Ideas, flagged **Do next**); this takes the tap dances and macros out of [`combos-tap-dances-macros.md`](combos-tap-dances-macros.md), whose combos stay parked.

**Status:** designed 2026-12-18. Phase 1 (host and app) built 2026-12-18; phase 2 (firmware, 5.27.0) built 2026-12-18, neither checked on the keyboard yet. The user's decisions are marked **(decided)**; none are open. Where phase 2 settled something the design left open, it says so under "Keyboard".

## Three kinds of keycode

| Kind | Today | After |
|---|---|---|
| **Single keycode**: modifiers + key, mod-tap, layer-tap, one-shot mods or layer, layer keys | `#define`s in `keymap.h`: `HOME_E LCTL_T(KC_E)`, `GDOCZMIN LGUI(LALT(KC_PPLS))`, `KC_TAB_L`, `ZOOM_MUTE`, `KC_LAYRST TO(_QWERTY)` | data; QMK already encodes each as one 16-bit keycode, so the host numbers it and **the firmware needs nothing new** |
| **Behaviour**: text, a macro, tap/hold where an action isn't a plain key | `process_record_user`'s `LT(0,KC_YAY)` (types `\o/`), `LT(0,KC_N)` (hold for ⌘⇧N), `MAGIPLAY` (`LT(0,KC_MPLY)`, hold for next), `KC_FINDER` (taps ⌘Space) | data; the keyboard runs them from `layers.bin`'s keycode section |
| **Keyboard action**: C that reaches into the keyboard | `ALT_TAB`, `SFT_ALT_TAB`, `SUP_ALT_TAB` (hold ⌘ until a timeout), `UI_*`, `MTG_*`, `AM_Toggle`, `KC_PD_LAYER`, `LAYERS_RESET`, `DRG_TOG`, `KC_MACLOCK` ... | **unchanged** (decided): still `CUSTOM_KEYCODE_LIST`, still listed to the host (`_PROFILE` `0x06`); the tab shows them as Keyboard actions, only their led colour and description editable |

## `layers.json`: the `keycodes` section

```json
"keycodes": {
  "HOME_E":   {"kind": "modTap",  "tap": "KC_E", "mods": ["ctrl"], "led": "BLUE"},
  "GDOCZMIN": {"kind": "combo",   "mods": ["cmd", "option"], "key": "KC_PPLS", "detail": "google docs zoom in"},
  "KC_LAYRST":{"kind": "layer",   "op": "TO", "layer": "_QWERTY"},
  "OS_CMD":   {"kind": "oneShot", "mods": ["cmd"], "led": "PURPLE"},
  "KC_YAY":   {"kind": "text",    "text": "\\o/"},
  "KC_FINDER":{"kind": "macro",   "steps": [{"tap": "LGUI(KC_SPC)"}]},
  "HOLD_N":   {"kind": "tapHold", "tap": "KC_N", "hold": "LGUI(LSFT(KC_N))"},
  "MAGIPLAY": {"kind": "tapHold", "tap": "KC_MPLY", "hold": "KC_MNXT", "led": "PINK"},
  "ALT_TAB":  {"kind": "action", "led": "CYAN"}
}
```

- **Names:** `[A-Z][A-Z0-9_]*`, up to 16 characters (the keyboard's screens and the key editor), not a QMK name or a layer. Cells and profile slots use them by name; the host numbers them. Renaming one in the app renames its uses in `layers.json` and `profiles.json`.
- **Kinds:**
  - `combo`: `mods` (`cmd`, `shift`, `ctrl`, `option`, each optionally `right`, e.g. `"rcmd"`) and `key`. Built as QMK's mod wrappers, `LGUI(LALT(KC_PPLS))`. "Option" everywhere, never "Alt" (decided).
  - `modTap`: `mods` held, `tap` tapped: `MT()`. QMK only takes a basic keycode as the tap (`KC_A`..`KC_EXSEL` and the modifiers); anything else is a `tapHold`, and the app moves it there itself.
  - `layerTap`: `layer` held, `tap` tapped: `LT()`, the same basic-keycode rule.
  - `layer`: `op` (`MO`, `TG`, `TO`, `TT`, `DF`, `OSL`) and `layer` by name.
  - `oneShot`: `mods`: `OSM()`; a layer one-shot is `layer` with `OSL`.
  - `text`: ASCII typed by `send_string` through the host's keyboard layout (QMK's own limit).
  - `macro`: `steps`, each `{"text"}`, `{"tap": kc}`, `{"down": kc}`, `{"up": kc}` or `{"wait": ms}` (up to 10 000). At the end the keyboard releases anything a `down` left held.
  - `tapHold`: `tap`, `hold`, and optionally `doubleTap` and `tapThenHold`, each a keycode, another custom keycode's name (not a `tapHold`) or `null`; `term` optional (the keyboard's tapping term, below). This is the tap dance of [`combos-tap-dances-macros.md`](combos-tap-dances-macros.md), renamed: one name for "does one thing tapped and another held".
  - `action`: a keyboard action; only `led` and `detail` are read, and it must be in the keyboard's own list.
  - `alias`: `keycode`, any QMK keycode expression under another name (`XXX` for `KC_NO`; `DRG_TOG`, the keyboard's `DRAGSCROLL_MODE_TOGGLE`).
  - `qmk`: a QMK keycode's own name (`KC_SPACE`, `KC_LGUI`) with only `led` and `detail`: its default led (keymap.h's `SPACE GREEN`, `CMD PURPLE`), copied when it's placed like a custom keycode's.
- **`led`** (optional): the keycode's default colour, a colour name or `[h, s]`. When a keycode is placed on a key, in the key editor or the layer page, the app **copies** this colour into the cell's led (decided: copied once, not followed; changing a keycode's colour later doesn't recolour keys already placed). Today's `HRM_CTL BLUE`, `HRM_SFT GREEN`, `CMD PURPLE` and the rest become the factory keycodes' `led`s.
- **`detail`** (optional): a line of description, shown in the list and the key editor.
- **Merging:** per keycode, each one whole, like a cell. A conflict is named `keycode HOME_E`.
- **Factory set:** a one-off migration (2026-12-18, phase 1) wrote today's `#define`s (as `combo`, `modTap`, `layer`, `alias`), `MAGIPLAY`'s tap / hold, `KC_YAY`, `KC_FINDER` and the key led defines (as `qmk` entries and the home-row mods' `led`s) into the repo's `layers.json`: 79 keycodes, each single one checked by qmk-hid-host's `repo_keycodes_match_the_keymap` to number the same as its `#define`. Phase 2 named `LT(0,KC_N)` `HOLD_N` (a `tapHold`: tap `KC_N`, hold `LGUI(LSFT(KC_N))`) and the `_NAV` cell `LT(0,KC_YAY)` `KC_YAY`. `gen-layers.py` now writes the single factory keycodes as #defines into `factory_keycodes.h` (generated, committed, #included by `keymap.h`) and the behaviours into `layers.c`'s `factory_keycodes`, and `keymap.h` keeps only `CUSTOM_KEYCODE_LIST` (the actions, without `KC_YAY` and `KC_FINDER` now) and the colour names. It also checks each entry's fields, that a name isn't QMK's or a layer's, that a `qmk` entry is one of QMK's and an `action` one of the keymap's or the keyboard's, and the limits. `layers-factory.json` carries the section, so Use Factory works per keycode.
- **`layer-names.json`** keeps listing the actions (with their numbers, as `_PROFILE` `0x06` does). Its `defines` stay (phase 2): `gen-layers.py` reads them from `factory_keycodes.h`, so they're the single keycodes' expressions, and an older host on another Mac still numbers the cells.

## Keyboard (behaviours only)

- **Numbering:** behaviours are numbered by the host in name order into one block, `QK_USER` after `CUSTOM_KEYCODE_END` (`CUSTOM_BASE + n`, `keymap.h`), so a cell or a profile slot holds one 16-bit keycode as now. The same numbers go into `layers.bin` and the profile pushes; the pusher takes them from the same compile, so a push can't point at a behaviour from an older file. The factory's are numbered the same way among the factory's alone (`factory_keycodes.h`); a file with more renumbers them, and the host sends the cells whose number moved.
- **`layers.bin`:** a keycode section after the cells (format 4; the layout is in [`layers-overlay.md`](layers-overlay.md)): counts, then 14 bytes per behaviour given (its index, kind and hold mode, then a `tapHold`'s tap, hold, double tap, tap-then-hold and term, or a macro's place in the pool), the overrides, then the macro pool (`text` is a macro with one text step): per step a tag (1 text, 2 tap, 3 down, 4 up, 5 wait) and its NUL-terminated text, keycode or milliseconds. Checked whole before the swap (`keycode_section.c`); a damaged section makes the file damaged, as now. The cells' sparse rule (format 3) applies to the section too: only behaviours that differ from the factory's are given, by index; the rest are the factory's. A file's overrides replace the factory's whole (they're few). The compiled factory table is the same format, so one check reads both.
- **Limits** (`config.h`): 64 behaviours, a 4 KB macro pool. Over a limit: left out and listed in `layers-status.json`, like a cell that doesn't resolve. The limits are in the layout id, so a smaller firmware reads a bigger file as other-firmware, not damaged.
- **tapHold:** `TAP_DANCE_ENABLE` with `tap_dance_count()` / `tap_dance_get()` overridden, one shared set of callbacks (`custom_keycodes.c`; a behaviour's number is looked up as `TD(index)` in `keymap_key_to_keycode`): tap, hold, double tap or tap-then-hold worked out when the dance finishes, at once on release when it has no double tap or tap-then-hold (so a plain tap doesn't wait out the term). Phase 2 settled what's held: a hold that's a modifier, a layer key (through `action_for_keycode`, so `MO()` holds the layer) or the keyboard's own is held while the key is; anything else (a key, a shortcut, media) is tapped once when it's decided, as the old hold-N and `MAGIPLAY` did, so a shortcut doesn't repeat while the key is held. A second tap with no double tap of its own taps the tap twice.
- **Hold mode, the user's choice (decided 2026-12-18):** a keyboard setting, `hold_mode`, with each `tapHold`, `modTap` and `layerTap` keycode able to override it (`"holdMode"` in its entry):
  - **Vial:** a hold is the key still down at the term, nothing else. The default, as the keyboard behaves today.
  - **QMK permissive hold:** also a hold when another key is pressed and released while it's down, before the term. For mod-tap and layer-tap this is QMK's own `PERMISSIVE_HOLD_PER_KEY`, `get_permissive_hold()` reading the setting and the keycode's override. A tap dance has no permissive hold in QMK (another key's press ends the dance at once), so the shared callbacks hold back that interrupt and decide on the other key's release, as permissive hold does; tested on its own.
  - Phase 2: while a tap / hold's key is down and undecided, every key after it is held back (`pre_process_record_user`) and replayed in order once it's decided, in either mode, so Vial is "the key down at the term" for a tap / hold too, not decided early by the next key. Permissive decides as soon as a held-back key's press and release are both in. Up to 16 events wait; past that a key goes straight on.
  - Overrides go in the keycode section (a byte per behaviour, and a small table of single keycodes with an override, looked up by `get_permissive_hold`).
- **Macros and text:** taken on press in `process_record_user` and queued; a player in `housekeeping_task_user` runs at most one step a pass, a wait is a timer, never `wait_ms`, so a macro can't stall the scan. A second macro while one plays is ignored. Safe start and a new file stop it and release what it held.
- **Lockout check:** a cell holding a behaviour doesn't count as a way to `QK_BOOT` or `_MGMT`, even if its hold is `MO(_MGMT)` (errs safe). Single keycodes count as their value, as now.
- **Split:** only the master runs them; the slave needs only the leds. No new rpc.
- **Safe start:** the factory behaviours (compiled in) work; the file's don't.
- **Tapping term, one-shot timeout and hold mode as settings** (`DYNAMIC_TAPPING_TERM_ENABLE`'s `g_tapping_term`, `ONESHOT_TIMEOUT` read from a variable, and `hold_mode` above): three fields in the user settings, in the settings schema, so Build & Flash's backups and plan cover them; the host's `firmware-request.json` `write-settings` writes them. The Configuration tab, as a form, edits them (`improvements.md`'s Configuration-tab idea). Phase 2: at the end of the user datablock, where they read as 0 until set, so no `EECONFIG_USER_DATA_VERSION` bump: `hold_mode` (1 byte: 0 the default, Vial; 1 Vial; 2 QMK permissive), `tapping_term` and `oneshot_timeout` (2 bytes each, little-endian, ms + 1; 0 the `config.h` default, 225 ms and 2 s; clamped to 50-1,000 and 250-10,000). Read at boot, so a write takes effect after a restart (phase 4 writes them with `then_reboot`). `ONESHOT_TIMEOUT` is `(custom_keycodes_runtime ? custom_keycodes_oneshot_ms : ONESHOT_TIMEOUT_DEFAULT)`: QMK also reads it in `#if ONESHOT_TIMEOUT > 0`, where the variables count as 0.
- **Version:** the next minor (5.27.0); `_IDENT`'s layers byte up one, to 7 (format 4, the keycode section). The three fields are new, at the end, so nothing saved moves.
- **Scan floor:** `tap_dance_task` and the player return at once when idle. Check with `pipeline.sh scans` and `savetest` that every second stays at 1,000 scans or more, while idle, while a macro with a 2 s wait plays, and during a save.

## Host

- `layer_file.rs`: the `keycodes` section, read, formatted (and `gen-layers.py --format` and the app's `LayerFile.format` in step, byte for byte), merged per keycode, factory-merged.
- One resolver for names: `layers::resolve_keycode` and `profiles::keycode()` take the section, so a cell and a profile slot read `HOME_E` the same way; the app's `keycodeValue` the same. Single keycodes expand to their QMK expression; behaviours to `CUSTOM_BASE + n`; actions to the keyboard's own numbers.
- `layers::compile_layers`: the keycode section, only for a keyboard whose layers byte has it; otherwise single keycodes still work and each behaviour is listed in `errors` ("needs firmware ...").
- Tests: the format, the merge, every kind's resolution, the numbering shared by the cells and a profile push, the limits.

## Menu-bar app: the Keycodes tab

A tab next to Keyboard (decided), laid out as the user's sketch (layout A, decided 2026-12-18; `tools/render-board`'s `keycodes-*.png`). From the top:

- **Create area:** a kind picker across the top (Combination, Mod-tap, Layer-tap, Layer, One-shot, Text, Macro, Tap / hold); the kind's own fields. For a Combination (the user's sketch): ⌘ Command, ⇧ Shift, ⌃ Control, ⌥ Option as toggles that light when on, a keycode field with the key editor's search, and the result under them, `⇧ + ⌥ + KC_C`. Text is a text field; Macro is a list of steps with Record; Tap / hold has its four actions, each with the same search, its own term and its hold mode (the keyboard's, Vial or QMK permissive); Mod-tap and Layer-tap have the hold mode too. Under the result, the name, a default led (the key editor's `SwatchGrid`). Add, which refuses a name in use or a QMK one.
- **List:** every keycode, the factory's, the user's and the keyboard actions, each with its name, what it does in the result's words, its led, and a dot when it differs from the factory. A search field over it narrowing as you type (`KeycodeCandidate.rank`, as the key editor's).
- **Edit:** a click opens a popover with the same form, Use Factory, the places it's used, and Delete (refused while used). Actions open with only the led and the description.
- Saving: the tab's edits go into `layers.json` with Save Layers' rules (home base, held changes, the lockout check), its own Save in the bottom section.
- The key editor's search lists the custom keycodes under their own heading with their led, and placing one copies its led.
- Macros and text are stored as plain text on the keyboard's flash, in the sync snapshots and on every Mac; the macro form says so. A text step that looks like a password (8 or more characters, no spaces, mixed case or letters with digits or symbols) is warned about, not refused (decided 2026-12-18): the step's field and a line under it saying it will be stored as plain text flash red and white, blinking as Build & Flash's band does (still with Reduce Motion), for as long as the text looks like one. Saving still works.

## Phases

1. **Host and app, no flash:** the section's format, merge and factory set (migrated into the repo's `layers.json`); single keycodes resolved in cells and profiles; the Keycodes tab with Combination, Mod-tap, Layer-tap, Layer, One-shot, the list, edit, the led default and its copy into a placed key; behaviours shown but not yet addable ("needs firmware ..."). `gen-layers.py` still has the `#define`s until phase 2, so the build doesn't change.
2. **Firmware (built 2026-12-18, 5.27.0; 5.27.1 on the board 2026-12-19, checked there: `KC_YAY`, `HOLD_N` and `MAGIPLAY`, the home-row mods, scans, `savetest`; not yet checked: `KC_FINDER`, safe start, the hold mode and the two timeouts as settings):** format 4, the tap dances, the macro player, the factory behaviours compiled from `layers.json`, the tapping-term and one-shot settings; `keymap.h`'s defines and the `LT(0,...)` cases removed. The section's check was tested on a computer (the built factory table out of the image, and good and damaged sections); phase 3's host builds a `layers.bin` with a section (the keyboard took a format 4 file with an empty one on 2026-12-19). On the board: the factory behaviours (`KC_YAY`, `KC_FINDER`, `MAGIPLAY`, `HOLD_N`), the home-row mods unchanged, and the scan checks above.
3. **Host and app:** behaviours compiled and numbered, Text, Macro and Tap / hold in the tab. The host's side built 2026-12-19 (qmk-hid-host `custom_keycodes.rs`, `keycode_section`): to a keyboard with `_IDENT` layers 7 it numbers the behaviours from `CUSTOM_BASE` (one past the keymap's own keycodes, as the keycode request lists them), in cells and profile slots alike, and sends format 4, the section giving only the behaviours that differ from the factory's at the same index; tested byte for byte against `layers.c`'s compiled `factory_keycodes`. On the board 2026-12-19 with the factory file (no behaviour given): applied. The app adds Text keycodes from 2026-12-19 (the password warning blinking as decided), and Macro (steps, Add Step, Record) and Tap / hold (its four actions, term and hold mode; Mod-tap and Layer-tap got the hold mode) the same day, checked on the board by the user 2026-12-19: a macro's 2 s wait, a press without its let go released at the end, Record, a tap / hold's double tap and tap-then-hold, a hold of `MO()` held while the key is, a keycode's own term and permissive hold. Delete offers to take a keycode off its keys and profile slots (checked in the app). Not yet checked: a behaviour in a profile slot. A user's text keycode made in the tab and placed on a key: checked on the board by the user 2026-12-19 ("working perfectly").
4. **The Settings tab's Keyboard section** (the Configuration tab's form until the tabs were merged, 2026-12-19; qmk-hid-host `KeyboardSettingsForm.swift`) with the tapping term, one-shot timeout and hold mode, written by Write & Restart Keyboard: checked on the board 2026-12-20 (the user: the tapping term works).

All four phases done 2026-12-20: phase 3's behaviours from an app profile slot (a text and a macro keycode) checked on the board too (the user).

Each phase is checked on the keyboard before the next.

## Testing (on the board)

- A phase 1 single keycode made in the tab, placed on a key and in a profile slot: types what the result says; its led copied; renaming it renames both uses.
- A text keycode types its text; a macro with a 2 s wait lets other keys type during the wait and doesn't dip `SCANS`; a `down` without its `up` is released at the end.
- A tap / hold: tap, hold (`MO()` held for as long as the key is), double tap, tap-then-hold; the term from the settings, and a keycode's own.
- Hold mode: with Vial, a fast roll over a home-row mod and a letter types both letters; with QMK permissive, pressing and releasing a letter inside the mod's hold gives the modified letter; a keycode's override beats the setting.
- `KC_YAY`, the hold-N and `MAGIPLAY` behave as before after the migration, including from an app profile (the bare-`case` problem in `improvements.md`'s Ideas goes away).
- Safe start: the factory keycodes work, the file's don't.
- Wrong if: a key that isn't a behaviour is slower, `SCANS` drops while idle, a modifier is ever left held, or a keyboard action changes.
