# Trackball and haptics

The trackballs' and the haptic motors' settings, moved from `config.h` and the config screen into the menu-bar app:
global, per layer, per key (haptics) and per app profile. This doc keeps the design, the decisions, what's open and the
releases. It spans this firmware and qmk-hid-host (the host, the menu-bar app). The ideas it comes from are in
`improvements.md` (Haptics and audio: "haptics set up in the menu-bar app"; Pointing: "the trackball clickable on the
menu-bar app's board"; Host and WLED: "trackball per app layer").

Status: T0 (global) done and checked on the keyboard 2026-12-20. T1 (trackball per layer) built 2026-12-20 (firmware
5.36.0, the host, the app), not yet flashed or checked on the keyboard.

## Where it starts from

- **Trackball** (`arcboard_mk22.c`, `pointing.c`): the right ball is the pointer, the left always scrolls
  (`convert_to_scroll`, `LEFT_SCROLL_DIVISOR` counts per step), `DRG_TOG` turns the right one to scroll at its own CPI.
  Three CPIs (right, left, drag-scroll) are saved in the kb word (`cpi_load`), set from the config screen's `MOUSE`
  tab. The rotation, the Y inversion, the divisor and the automouse (`AUTO_MOUSE_*`, the right ball only) are build
  time. Nothing changes by layer.
- **Haptics** (`haptics.c`, `haptics.md`): four effects (ring, upper top, lower top encoders, keys) saved in the user
  datablock, set from the config screen's `HAPTIC` tab; when a key buzzes (`HAPTIC_DEFAULT_FEEDBACK`) and which keys
  are quiet (`NO_HAPTIC_*`) are build time. Nothing changes by layer or key.

## Decisions

| Date | Decision | Who |
|---|---|---|
| 2026-12-20 | Global settings stay on the keyboard (its settings bytes, what the config screen changes), edited in the app's Settings tab, Keyboard section | the user |
| 2026-12-20 | Per layer and per key in `layers.json` (synced, in the template), each field optional, falling through the layer stack to the global setting | the user |
| 2026-12-20 | A layer can change each ball's mode (pointer / scroll / off), CPI (and scroll divisor), axes (invert X, invert Y, swap), and the automouse (on / off, its timeout) | the user |
| 2026-12-20 | A key's haptic setting is any DRV2605L effect, Off, or Transparent | the user |
| 2026-12-20 | App profiles get trackball and haptic settings in the same work (T3) | the user |
| 2026-12-20 | `DRG_TOG` wins over a layer: while it's on the right ball scrolls at the drag-scroll CPI | proposed, the doc |
| 2026-12-20 | A ball's global CPI is by its mode: pointer the right trackball's CPI; scroll the left's for the left ball, the drag-scroll CPI for the right | proposed, the doc |
| 2026-12-20 | The left ball raises the automouse only while a layer makes it a pointer | the user |
| 2026-12-20 | The popover says "Inherited" for a field the layer leaves out, not what it comes to; each trackball opens its own ball's settings (with the layer's automouse), not both; a trackball on the board lights round its edge when pointed at, as a key does | the user |

## The model

For each setting the keyboard walks the active layers from the highest down; on each, a key's own cell (haptics) and
then the layer's setting; the first that isn't transparent wins; past the bottom layer, the global setting. An app
profile sits at `_APP`'s place in that walk, as its keys and leds already do (T3).

Worked out when the layer state, the layer file or the profile changes, never per report or key press beyond a
lookup, for the scan floor (qmk-hid-host's CLAUDE.md). A CPI goes to the sensor only when it changes.

## Releases

- **T0, global** (2026-12-20, qmk-hid-host only, no firmware): the Settings tab's Keyboard section edits the three
  CPIs and the four effects (`KeyboardSettingsForm.swift`, the settings write and a restart). Checked on the keyboard
  by the user: CPI and buzz change, both halves' config screens show them, the app sees them after the restart.
- **T1, trackball per layer**: below.
- **T2, haptics per layer and per key**: a layer field `haptic` (`keys`, `ring`, `upper`, `lower`, each an effect or
  `OFF`), a part `haptics` shaped as `keys` (and `dpadHaptics`, `encoderHaptics` per turn), cells `___t___`, `OFF` or an
  effect's name (`drv2605l.h`'s without `DRV2605L_EFFECT_`); replaces `NO_HAPTIC_*`. The key editor's Haptic section.
  To design in detail when T1 is done.
- **T3, app profiles**: a profile's `trackball` (as a layer's) and a slot's `haptic`, at `_APP`'s place in the walk
  (`app-profiles.md`'s entries; `_IDENT` profiles). The trackball part built 2026-12-20 (firmware 5.37.0, `_IDENT`
  profiles 7): `profiles.json`'s profile `trackball`, pushed as entry type 6 on slot `0xFC` (the part, the field and its
  value as kind 13, only the fields set); `app_profile.c` keeps them on the master and `pointing.c`'s walk reads them
  at `_APP`'s place; its board's trackballs open the layer's popover. A slot's
  `haptic` waits for T2.

## T1: trackball per layer

### In layers.json (and the template)

A layer's `trackball`, optional, after `animation`, on one line with its keys sorted (as `animation`):

```json
"trackball": {"automouse": {"on": false}, "left": {"mode": "pointer", "cpi": 400}, "right": {"mode": "scroll", "divisor": 4, "invertY": true}}
```

- `right`, `left`: each optional, each field optional: `mode` `"pointer"`, `"scroll"` or `"off"`; `cpi` 100-12,000 in
  steps of 100 (the PMW3360's); `divisor` 1-64, sensor counts per scroll step in scroll mode; `invertX`, `invertY`,
  `swapXY` booleans, applied after the ball's mode (so in scroll mode they flip and swap the scroll).
- `automouse`: optional, `on` (whether a ball in pointer mode raises `_MOUSE` on this layer) and `timeout` (ms,
  100-10,000, how long `_MOUSE` stays up after the last movement).
- A field left out falls through. Not on a host layer (`_APP` is T3).
- The merge and sync take it as one cell, `layer.trackball`, as `layer.animation`.

The global values a field falls to: `mode` pointer (right) / scroll (left); `cpi` by mode (Decisions); `divisor` 1
(right) / `LEFT_SCROLL_DIVISOR` (left); the axes as now (`config.h`'s rotation and inversion, the right ball's scroll
X inverted); `automouse` on, `AUTO_MOUSE_TIME`.

### On the keyboard (firmware 5.36.0, `_IDENT` layers 12)

- `layers.bin` entry kind 13 (`KIND_TRACKBALL`): `[layer, 13, index, sub, value (2 bytes, big-endian)]`, index 0 the right ball, 1 the
  left, 2 the automouse; sub the field: a ball's 0 mode (0 pointer, 1 scroll, 2 off), 1 CPI (100 CPI steps), 2
  divisor, 3 invert X, 4 invert Y, 5 swap; the automouse's 0 on, 1 timeout (ms); 65535 unset (`pointing_layers.h`).
  The host sends all 14 of a layer's whenever its `trackball` is in the file (format 3
  sends it when it differs from the factory's), so a field taken out can't leave the factory's behind. Live edits
  the same.
- `gen-layers.py` compiles the template's into `layers.c`'s `layer_trackball[]` (all unset without any). The layer
  file's replace them per field.
- `pointing.c` walks the layers on a change of layer state (from `layer_state_set_user`, with the new state) or layer
  file, and hands the result to `arcboard_mk22.c` (`kb_set_layer_pointing`), which applies it on its next pass, not
  inside `layer_state_set` (QMK's automouse warns against that): the CPIs when they change, the automouse timeout.
  `pointing_device_task_combined_kb` takes each ball's mode, divisor and axes; `auto_mouse_activation` takes the
  automouse `on` and which balls are pointers.

### The app

- A click on a trackball on the base layer's board (or an app profile's) opens a popover (that ball's six fields and
  the automouse's two, each Inherited or a value; Use Default for the template's); a click on
  a trackball on the board opens its own. A change counts in the layer's changes like a key's.

### Open

- Whether a layer's scroll should also take QMK's `MOUSEKEY_WHEEL_*` tuning (proposed: no, it's the mouse keys').
- Whether the popover should dot the fields that differ from the template.

## Log

- 2026-12-20: T0 built (qmk-hid-host) and checked; the plan written; T1 started.
- 2026-12-20: T1 built: firmware 5.36.0 (compiles with -Werror), the host (`trackball.rs`, kind 13, tested; the
  format checked byte for byte against gen-layers.py), the app (the base layer page's Trackball row and popover, a
  click on a trackball on the board; rendered). Waiting for a flash and the user's check.
- 2026-12-20: 5.36.0 flashed; the user checked the left ball's CPI on NAV and its pointer mode. Their changes: "Layer
  below" reads Inherited, each trackball opens only its own settings, the trackball lights when pointed at (the
  app, after T1's commit).
- 2026-12-20: T3's trackball built: firmware 5.37.0 (compiles, the build's checks pass), the host (`profile_entries`,
  tested), the app (the profile editor's Trackball row, a click on its board's trackballs). Waiting for a flash and the
  user's check.
- 2026-12-20: the user's check of the app on 5.36.0: a profile's first change in the popover went to the other ball
  (the editor was set up only once the popover showed; fixed); the Trackball rows on the layer and profile pages
  taken out at the user's request, a click on a trackball being the way in.
