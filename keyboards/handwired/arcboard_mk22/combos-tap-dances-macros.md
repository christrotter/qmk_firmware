# Combos, tap dances and macros, without flashing

Combos, tap dances and macros, made in the menu-bar app and used by the keyboard without a flash, the way the layers overlay ([`layers-overlay.md`](layers-overlay.md)) works for layer cells. From the Argos review; adopted by the user 2026-12-13 (`improvements.md`, Split link and performance).

**Status:** proposed 2026-12-13, not built, and **parked, last in line** (the user, 2026-12-13): it waits until everything else in `improvements.md`'s Ideas is done. Nothing else depends on it (the typing-statistics idea counts combo triggers, but only once there are combos). The decisions marked **(ask)** are still open; ask them before building.

**2026-12-18:** the tap dances and macros moved to [`custom-keycodes.md`](custom-keycodes.md) (the Keycodes tab, the user's spec), where they're built as `tapHold`, `text` and `macro` keycodes stored in `layers.json`. What's below on them is kept for the record; only the combos are still parked here.

## What each one is

- **Combo:** two to four keys pressed together within a short window (`COMBO_TERM`) send another keycode instead of their own, e.g. J+K for Escape. Pressed alone, each key does what it always did, a few milliseconds later than now (see Costs).
- **Tap dance:** one key that does different things depending on how it's pressed. Each dance has up to four actions: tap, hold, double tap, and tap then hold. The model is the one Vial uses; most people who've used tap dances know it. For example: tap for `KC_ESC`, hold for `MO(_NAV)`, double tap for `KC_CAPS`.
- **Macro:** one key that plays a list of steps: type text, tap, press or release a keycode, wait some milliseconds. For example: `LGUI(KC_SPC)`, wait 150 ms, type `iterm`, `KC_ENT`.

Each one is reached through a keycode in a layer cell, or for combos a set of key positions. Tap dances and macros are `TD(name)` and `MC(name)` in the overlay or a profile slot; combos need no keycode.

## None of these exist today

`COMBO_ENABLE` and `TAP_DANCE_ENABLE` are off, and the keymap has no macros. The tap-holds (`LT(0,KC_YAY)` and the like) are coded in `process_record_user`. Nothing compiled has to be carried over: every combo, dance and macro is runtime-only, and the factory set is empty.

## Where they live: in the layers overlay

The same source and binary files as the layer cells, not a second pair. **(ask)**

- `TD(esc_caps)` in a cell means nothing without its dance. In one file they're written, synced, merged, checked and swapped in together, so a cell can never point at a dance from an older file.
- The machinery already exists: sync and the per-item merge, `layers.bin`'s layout id and crc, the lockout check, safe start, swapping in only once every key is up, `layers-status.json`, and the app's Save, Use Factory and the dot for a change.
- The cost: `layers.bin` gets a format 2 with sections, because macros vary in length.

The other option is a separate `extras.json` and `extras.bin` with their own status. That's simpler per file, but the host would have to keep two files in step, and the keyboard would have to handle a cell whose dance is missing.

### `layers-overlay.json`, version 2

```json
{
  "version": 2,
  "defines": { ... },
  "cells": {
    "_QWERTY.keys.4.0": "TD(esc_caps)",
    "_NAV.keys.1.5": "MC(open_iterm)"
  },
  "combos": {
    "jk_escape": { "keys": ["keys.2.7", "keys.2.8"], "keycode": "KC_ESC", "layers": ["_QWERTY"], "term": 40 }
  },
  "tapDances": {
    "esc_caps": { "tap": "KC_ESC", "hold": "MO(_NAV)", "doubleTap": "KC_CAPS", "tapHold": null, "term": 200 }
  },
  "macros": {
    "open_iterm": [ {"tap": "LGUI(KC_SPC)"}, {"wait": 150}, {"text": "iterm"}, {"tap": "KC_ENT"} ]
  }
}
```

- **Names** are the keys of each object (`[a-z0-9_]`, up to 24 characters). Cells and profiles refer to items by name, and the host numbers them. Renaming an item in the app renames its uses too.
- **Combos are by key position** (`keys.row.column` in `layers.json`'s terms, any half), not by keycode. On the board that's "these two keys", and they stay the same when a layer or an app profile changes what the keys send. `layers` limits a combo to those layers (empty means every layer but `_MGMT`). `term` is optional (default `COMBO_TERM`). **(ask: positions, as here, or keycodes, as stock QMK and Vial do; positions cost one small override, below)**
- **A dance's actions** are each a keycode or `null`. The hold action takes any keycode, layer keys included: `MO()` holds the layer for as long as the key is held. `term` is optional (default `TAPPING_TERM`, 225).
- **A macro's steps:** `{"text": "..."}` (ASCII only, as `send_string` sends it; the keyboard types it through the host's layout), `{"tap": kc}`, `{"down": kc}`, `{"up": kc}`, `{"wait": ms}` (up to 10 000). At the end the macro releases anything a `down` left held, so a macro cut short can't leave a modifier stuck.
- **Version 1 files** still read: no `combos`, `tapDances` or `macros`. The app writes version 2 only when one of them is non-empty, so a Mac whose host is older keeps working with a plain overlay.
- **Merging** (`merge.rs`'s `merge_overlay`): per cell as now, and per named combo, dance and macro, each one as a whole. A conflict is named `combo jk_escape`, `tap dance esc_caps` or `macro open_iterm`.

### `layers.bin`, format 2

The header stays the same, with format 2 at byte 4, and the crc covers everything after the header. After the cell entries come three sections:

| Section | Layout |
|---|---|
| counts | `[combos][dances][macros][0]`, then the macro pool length, 2 bytes |
| combos, 12 bytes each | 4 positions (`LAYOUT` index; `0xFF` = unused), keycode 2, layer mask 2, term 2, 0 2 |
| tap dances, 10 bytes each | tap, hold, double tap, tap-hold keycodes 2 each (0 = none), term 2 |
| macros | offset 2 into the pool per macro, then the pool: each step is a tag byte (1 text, 2 tap, 3 down, 4 up, 5 wait), then the text NUL-terminated, a 2-byte keycode, or 2-byte milliseconds |

- The host numbers dances and macros in name order: `TD(n)` is `QK_TAP_DANCE + n` and `MC(n)` is `QK_MACRO + n`. The same numbers go into the cells and into profile pushes. A profile push sent before the overlay has arrived would point at the wrong dance, so the pusher reads the numbers from the same compile.
- **Limits** (`#define`s in the keymap's `config.h`): 64 combos, 32 dances, 32 macros, a 4 KB macro pool, 4 keys per combo. Anything over a limit is left out and listed in `layers-status.json`, like a cell that doesn't resolve.
- The layout id gains these limits and the format, so a firmware with smaller limits reads a file built for bigger ones as other-firmware rather than damaged.

## Keyboard

- **`layers_overlay.c`** reads format 2 into `pending` alongside the cells, checks every section (positions in range, offsets inside the pool, every step's tag known, the text terminated), and swaps it in with the cells, so every key has to be up. A damaged section makes the whole file damaged, as now.
- **Combos:** `COMBO_ENABLE`, plus `combo_count()` and `combo_get()` overridden (QMK's `keymap_introspection.c` makes them weak for exactly this). QMK matches combos by keycode, so they're made positional with its reference layer:
  - `combo_ref_from_layer()` returns a layer number no real layer has (`COMBO_POSITION_LAYER`).
  - `app_profile.c`'s `keymap_key_to_keycode` gives each key position its own code for that layer: `COMBO_POSITION_BASE + LAYOUT index`, a block of codes no layer uses.
  - Each live combo becomes a `combo_t` in RAM whose `keys` are those position codes. So two keys that send the same keycode are still two different keys, and what a layer or app profile puts on a key doesn't affect its combos.
  - When a combo doesn't fire, QMK replays the buffered presses through `process_record`, which looks the keycode up again, so the key sends its normal keycode (checked in `process_combo.c`'s `dump_key_buffer`).
  - `combo_should_trigger` checks the layer mask, and `COMBO_TERM_PER_COMBO` gives each combo its term. The compiled `key_combos[]` is one disabled entry, because QMK's introspection needs the array.
- **Tap dances:** `TAP_DANCE_ENABLE`, plus `tap_dance_count()` and `tap_dance_get()` overridden. Every live dance shares one set of callbacks; `user_data` points at its entry. The callbacks work out tap, hold, double tap or tap-hold from `state->count` and `state->pressed` when the dance finishes, then register the action's keycode until the key is released, or tap it with `tap_code16` when it isn't held. Layer keys go through `action_for_keycode`, so `MO()` and `LT()` work. Hold is "still down at the term", as Vial does; no permissive hold. **(ask, if it matters)**
- **Macros:** `process_record_user` takes `QK_MACRO`..`QK_MACRO_MAX` on press and queues the macro, and a player in `housekeeping_task_user` runs at most one step per pass. Text goes out one character per pass, and a wait is a timer, not a `wait_ms`, so a macro never stalls the matrix scan. A second macro key while one is playing is ignored. Safe start and a new file both stop the player and release anything it pressed.
- **Lockout check:** as now, but a cell holding `TD()` or `MC()` doesn't count as a way out, even if the dance's hold is `MO(_MGMT)`. That keeps the check simple and errs safe.
- **Split:** only the master runs these; the slave reads the file for the leds alone. No new RPC.
- **Version:** 5.16.0 (minor): `_IDENT`'s layers byte goes to 2, which means format 2 and its sections. No settings change, so no `EE_CLR`.

### Costs

- **RAM:** about 64 × 20 (each combo's `combo_t` and its position codes) + 32 × 10 + 4 KB for the pool, about 6 KB per copy, and `live` plus `pending` make about 12 KB. The last build has 61 KB left for the heap (floor 8 KB). Estimated; the build's ram check will measure it.
- **Flash:** QMK's combo and tap dance code, a few KB of the 448 KB (182 KB used now).
- **Typing latency:** a key that's part of a combo waits up to its term (default 50 ms, `COMBO_TERM`) before it's sent alone. Only those keys wait, and only on the combo's layers. With no combos, nothing changes.
- **Scan rate:** `combo_task` and `tap_dance_task` run each scan but return at once when nothing's pending: about 0 scans/s when idle, a few µs per key press. That's an estimate; check `SCANS` once it's built.

## Raw HID

No new type. `_LAYERS` info (`0x01`) gets the counts in use at bytes 15-17 (combos, dances, macros). An older host doesn't read those bytes. The host learns the limits from `_IDENT`: layers 2 means this document's limits; a firmware that changes them bumps the version.

## Host

- `layers::compile` builds format 2 when the keyboard's `_IDENT` layers byte is 2 or more. Otherwise it builds format 1, leaves the extras out, and lists each one in `layers-status.json` as "needs firmware 5.16.0".
- Names to numbers, positions to `LAYOUT` indices, the limits, an unknown `TD()` / `MC()` name in a cell (an error for that cell), and macro text that isn't ASCII (an error for that macro). All tested in `cargo test` alongside the existing compile tests.
- The pusher resolves `TD(name)` / `MC(name)` in a profile slot with the same numbering (`src/profiles/mod.rs`'s `keycode()` and the app's `keycodeValue` both learn the names, kept in step as now).
- `layers-status.json` gains `extras: {combos, dances, macros}`, the counts the keyboard reports in use.

## Menu-bar app

On the Keyboard tab, next to the layer picker, a set of three panes **(ask: where they go)**:

- **Combos:** a list. Each row has its keys (picked by clicking keys on the board: click to add, click again to remove, up to 4), the keycode it sends (the usual keycode search), its layers, and its term. The board outlines the selected combo's keys.
- **Tap dances:** a list. Each row has four keycode fields (tap, hold, double tap, tap-then-hold) and its term.
- **Macros:** a list of steps with add, remove and reorder. Record captures key presses from the keyboard as tap / down / up steps, with the waits between them rounded. Typed text becomes one text step.
- The keycode search in a cell's popover offers `TD(name)` and `MC(name)` for every dance and macro, and New Tap Dance… and New Macro….
- Save Layers saves the lot. The dot for a change and Use Factory work per item; the factory has none, so Use Factory deletes it.
- **Macros are stored as plain text** on the keyboard's flash, in the sync snapshots, and on every Mac the keyboard is plugged into. The macro pane says so, and the app warns once if a text step looks like a password (long, mixed case and digits, no spaces). **(ask: warn, refuse, or nothing)**

## Phases

1. **Firmware** (5.16.0): format 2 reading and checks, combos, dances, the macro player, the `_LAYERS` info counts, `_IDENT` layers 2. Tested with a hand-built `layers.bin` written through `claude-tools/keyboard-files.swift`: a combo, a dance with all four actions, a macro with every step kind. Flashing only the half with USB is enough to test, because only the master runs them; flash both before using it day to day, since `FW MISMATCH` is up until then.
2. **Host:** the version 2 source, the merge, the compile, the numbering in profile pushes, the status. `cargo test`, then the same three items written from a hand-edited `layers-overlay.json` and checked on the keyboard.
3. **App:** the three panes, the keycode search entries, Record for macros.

Each phase is checked on the keyboard before the next one starts.

## Testing (on the board)

- A combo fires within its term and not outside it; each of its keys alone still types, and so does a fast roll across them (the common complaint with combos); it doesn't fire on a layer it's limited away from.
- A dance: tap, hold (with `MO()` held for as long as the key is), double tap, tap-then-hold.
- A macro with a 2 s wait: other keys keep typing during the wait, `SCANS` doesn't dip, and a `down` without its `up` is released at the end.
- Saving while a dance key is held: nothing changes until it's released.
- Safe start: none of the three work, and the factory layers do.
- Wrong if: a key outside any combo is slower, `SCANS` drops while idle, or a modifier is ever left held.

## Open questions

- The four **(ask)**s above: one file or two; combos by position or by keycode; where the panes go; macro secrets.
- One-shot keys and leader sequences, which Vial also has: left out here. Add them to `improvements.md`'s Ideas if wanted.
- Whether the existing coded tap-holds (`KC_YAY`, `n`, play) should move to dances. They'd become editable, but they'd also be overlay data that safe start turns off. Not proposed.
