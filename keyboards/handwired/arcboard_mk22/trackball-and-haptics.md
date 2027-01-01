# Trackball and haptics

The trackballs' and the haptic motors' settings, moved from `config.h` and the config screen into the menu-bar app:
global, per layer, per key (haptics) and per app profile. This doc keeps the design, the decisions, what's open and the
releases. It spans this firmware and qmk-hid-host (the host, the menu-bar app). The ideas it comes from are in
`improvements.md` (Haptics and audio: "haptics set up in the menu-bar app"; Pointing: "the trackball clickable on the
menu-bar app's board"; Host and WLED: "trackball per app layer").

Status (2026-12-21): T0 (global), T1 (trackball per layer, firmware 5.36.0) and T3's trackball part (per app profile,
5.37.0) done and checked on the keyboard by the user. **T2, haptics per layer and per key, designed 2026-12-21** (the
user's answers below) and being built (firmware 5.38.0). T3's haptic part (a profile slot's `haptic`, and the profile's own) built 2026-12-21 (firmware 5.39.0).

## Where it starts from

- **Trackball** (`arcboard_mk22.c`, `pointing.c`): the right ball is the pointer, the left always scrolls
  (`convert_to_scroll`, `LEFT_SCROLL_DIVISOR` counts per step), `DRG_TOG` turns the right one to scroll at its own CPI.
  Three CPIs (right, left, drag-scroll) are saved in the kb word (`cpi_load`, with `motion_record` in its fourth byte), set from the config screen's `MOUSE`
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
| 2026-12-31 | A ball has a speed as a pointer and one for scrolling, on each layer (firmware 6.15.0, `scrollCpi`). `DRG_TOG` takes the layer's one for scrolling, and the global drag-scroll CPI where no layer has one | the user, UI review |
| 2026-12-21 | The key editor offers every effect, searchable (as the keycode search), grouped by family, with the config screen's short names and recent picks first | the user |
| 2026-12-21 | Picking an effect in the app plays it on the keyboard as a preview (a host to keyboard packet) | the user |
| 2026-12-21 | When a key buzzes (press, release or both) is a setting of its own: press by default, overridden globally (Settings), per layer and per key | the user |
| 2026-12-21 | A layer's own haptics are a Haptics button in the base layer page's top fields, beside Layer colour, opening a popover | the user |
| 2026-12-21 | A key with a haptic of its own is marked on the board with a small horizontal squiggle (a tilde with more waves), the effect in its tooltip | the user |
| 2026-12-21 | The `NO_HAPTIC_*` groups go; quiet keys are `OFF` cells | the user |
| 2026-12-21 | An encoder's haptic is per turn direction | the user |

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

## T2: haptics per layer and per key

Designed 2026-12-21: the user's answers to the questions below are in Decisions, and "Design" says what's built. The
proposal and the questions are kept for the reasoning.

### How haptics work today (read before designing)

- `keymaps/christrotter/haptics.c` (included from `keymap.c`, not a separate SRC): four "devices", `HAPTIC_RING`,
  `HAPTIC_TOP_UPPER`, `HAPTIC_TOP_LOWER`, `HAPTIC_KEYS`, each one DRV2605L effect (`haptics_effects[]`), defaulting to
  `config.h`'s `HAPTIC_*_EFFECT` and saved per half in the user datablock's `haptic_effect[4]` (stored as effect + 1,
  0 the default; settings schema field `haptic_effect`, size 4). T0 made the app's Settings edit these four.
- A buzz: core's `process_haptic` (master only, only when haptics are on and the event matches
  `HAPTIC_DEFAULT_FEEDBACK`, 0 press / 1 both / 2 release, re-applied each boot) calls our `get_haptic_enabled_key`,
  which checks `haptics_key_allowed` (a copy of core's, with the `NO_HAPTIC_*` groups, all commented out in the
  keymap's `config.h`), picks the device (`haptics_event_device`: an encoder event by its index on the half, anything
  else `HAPTIC_KEYS`) and the half (`haptics_event_side`, `HAPTICS_PER_HALF` 1: only the half the key or encoder is
  on), plays it with `haptics_play` (here: `drv2605l_pulse`; the other half: our own rpc, `RPC_ID_USER_HAPTIC_PLAY`,
  sent from `haptics_task`), and returns false so core doesn't play its own. `DRV2605L_EFFECT_CLEAR_SEQUENCE` plays
  nothing.
- So the per-press hook already exists and has the `keyrecord_t` (row / col, or the encoder): T2 changes only which
  effect it picks.
- Effect names: `drivers/haptic/drv2605l.h`'s enum (`DRV2605L_EFFECT_*`, 124 of them, 0 is `CLEAR_SEQUENCE`), and the
  keymap's `haptic_names.h` (the config screen's short names). The app has both, generated:
  `macos/HapticEffects.swift` by qmk-hid-host's `tools/gen-haptics.py` (`HapticEffect { number, id, name, screen }`).
- Related history: `haptics.md`, `haptic-issue-24.md`, `drv2605l-debugging.md` (the motor's power-up and i2c issues).

### Proposed shape (as T1's trackball)

- **Per layer**, a layer field `haptic` (`LAYER_FIELDS`, cell `layer.haptic`, one line, keys sorted, after
  `trackball`): `{"keys": E, "ring": E, "upper": E, "lower": E}`, each optional, E an effect's id (`drv2605l.h`'s name
  without `DRV2605L_EFFECT_`, e.g. `"SHARP_CLICK_100"`) or `"OFF"`. Falls through the layers to Settings' four.
- **Per key**, parts shaped as the layer's others, cells `___t___` (inherited), `OFF`, or an effect id:
  `haptics` (shaped as `keys`: keys, thumbs, paddles), `dpadHaptics` (as `dpad`), `encoderHaptics` (each encoder's ccw
  and cw, as `encoders`). A key's own cell beats its layer's `haptic` on the same layer (the Model above: "a key's own
  cell, then the layer's setting").
- **Replaces `NO_HAPTIC_*`**: quiet keys become `OFF` cells in the template (or `haptic.keys: "OFF"` on a layer).
  `haptics_key_allowed` goes, or stays as the build-time fallback; decide when building.
- **Keyboard**: `layers.bin` entry kinds 14 (a layer's `haptic`: index the device 0-3, value the effect + 1 or
  `OFF`, 65535 none) and 15 (a key's cell, by the cell's place as the other per-key kinds do); `_IDENT` layers 13;
  `gen-layers.py` compiles the template's into `layers.c`. In `get_haptic_enabled_key`, the effect is a walk of the
  active layers (as `pointing.c`'s `pointing_field`) for that key, then its device's layer field, then the global one.
  That's a lookup per press, not per scan, which the Model allows; if a walk per press is too slow (measure with
  `pipeline.sh scans` while typing fast), cache the layer part per layer change as T1 does.
- **Host**: as T1's `src/trackball.rs`: a `src/haptics.rs` (names to numbers, checks, entries; tested),
  `layer_file.rs` (`LAYER_FIELDS` plus the new parts in the per-key part lists, the formatter checked byte for byte
  against `gen-layers.py --format`), `layers.rs` (`KeyboardLayers.haptics`, one line in `errors` for an older
  keyboard, sparse format and live edits as for kind 13).
- **App**: the key editor's Haptic section (`macos/KeyEditor.swift`, next to Animate: Inherited, Off, an effect),
  for keys, dpad directions and encoder turns; the base layer's own `haptic` somewhere on the layer page or the board
  (**Q**); `BaseLayer` fields, `LayerFile.swift`'s `fields` / `parts`, `pipeline.sh render` of the new controls.
- **Profiles (T3's haptic part, after)**: a slot's `haptic` in `profiles.json`, a profile entry type 7 on the slot,
  `_IDENT` profiles 8; `app_profile.c` keeps it and the walk reads it at `_APP`'s place.

### Design (2026-12-21, from the answers)

- **`layers.json`**, all optional, not on a host layer:
  - the layer field `haptic` (`LAYER_FIELDS`, cell `layer.haptic`, one line after `trackball`, keys sorted):
    `{"keys": E, "ring": E, "upper": E, "lower": E, "when": W}`. E is an effect's id (`drv2605l.h`'s name without
    `DRV2605L_EFFECT_`, e.g. `"SHARP_CLICK_100"`) or `"OFF"`; W is `"press"`, `"both"` or `"release"`.
  - the part `haptics`, shaped as `keys` (rows of 12, 12, 12, 12, 10, 6, 10: keys, thumbs, paddles and the dpad's
    presses, which are keys): each cell `___t___`, `OFF`, an effect id, or `{"effect"?: E, "when"?: W}`. No
    `dpadHaptics`: the `dpad` part is the dpad's leds, and its presses are already in `keys`.
  - the part `encoderHaptics`, shaped as `encoders` (`[ccw, cw]` × 6): `___t___`, `OFF` or an effect id. Encoders
    buzz on each step, so they have no `when`.
- **The walk** (master, per press or release; cheap: a few lookups per active layer): effect and when are worked out
  apart. From the highest active layer down, skipping `_APP` until T3: the key's own cell (or the encoder turn's),
  then the layer's `haptic` field for the event's device (`keys`, `ring`, `upper`, `lower`; `when` for keys only);
  the first that's set wins. Past the bottom, the global setting: the four effects already in Settings, and a new
  global `when`. A combo has no cell, so only the layers' `keys` and `when` count.
- **When**: core's feedback is set to both at boot, and `get_haptic_enabled_key` picks press or release itself, so
  every press and release goes through the walk. Encoders play on the press only. The global `when` is a new byte at
  the end of `user_eeprom_t`, `haptic_when` (stored + 1; 0 is `HAPTIC_DEFAULT_FEEDBACK`, press), in the settings
  schema, so the Settings tab's Keyboard section can write it.
- **`layers.bin`**: kind 14, a layer's `haptic` (index 0 ring, 1 upper, 2 lower, 3 keys, as `enum haptic_device`, 4
  when; sub 0); kind 15, a key's cell (index its `LAYOUT` place, sub 0 effect, 1 when); kind 16, an encoder turn's
  (index the encoder, sub the direction, 0 ccw). The value: an effect's number (0, `CLEAR_SEQUENCE`, is `OFF`), a
  when's 0 press, 1 both, 2 release, or 65535 none (a cell put back to `___t___` over a compiled one). `_IDENT`
  layers 13. `gen-layers.py` compiles the template's into `layers.c` (`layer_haptics`, `key_haptics`,
  `encoder_haptics`, each value + 1, 0 unset).
- **Preview** (and since 6.3.0, with byte 3 at 2, one with a motor's values: `haptics.md`): `_HAPTIC` (`0x17`, host to keyboard): `BA CE 17 01 <effect> <half: 0 left, 1 right, 2 both>`, played
  as a buzz is (`haptics_play`) while haptics are on; `_IDENT` byte 18 (1 = 5.38.0). The menu-bar app writes
  `haptic-request.json` next to the config, `{"effect", "half"}`; the host takes it as `demo-request.json` is taken.
- **App**: the key editor's Haptic section (keys, thumbs, paddles, dpad directions, encoder turns: Transparent, Off,
  or an effect from a search with its list grouped by family, recent picks first; a key's When as Transparent, press,
  both, release); a picked effect plays on the key's half. The base layer page's Haptics button (beside Layer
  colour) opens the layer's five. A key or turn with its own cell has a small squiggle on its cap, the effect and when
  in its tooltip. Settings' Keyboard section gains When.

### Questions for the user (Q)

1. **Picking an effect**: 124 effects, most named by number and strength (`SHARP_CLICK_100`, `_60`, `_30`...).
   All of them in a searchable list, or a short list of favourites with More…? Should picking one play it on the
   keyboard as a preview (the config screen does; it'd need a host to keyboard "play effect" packet)?
2. **When**: press only, or also release / hold per key? Today it's one global setting (`HAPTIC_DEFAULT_FEEDBACK` 0,
   press). Per key would add a field to each cell.
3. **The layer's own setting**: where on the layer page (a row, as Animate, or a click on something on the board)?
   The trackball row was taken out at the user's request (2026-12-20), so probably not a row.
4. **On the board**: should a key with its own haptic show it (a mark, as the changed-key dots), or only in the key
   editor?
5. **`NO_HAPTIC_*`**: drop them for `OFF` cells, or keep them as a build-time fallback?
6. **Encoders**: one cell per turn direction, or one per encoder?

### Files T1 and T3 touched (the pattern to follow)

- Firmware (this repo): `keymaps/christrotter/pointing_layers.h` (field enums, `tb_valid`), `pointing.c` (the layer
  walk), `layers_overlay.c` / `.h` (kind 13: `take_entry`, the overlay array, the lookup, `pointing_layers_changed()`
  after `live_apply` and `swap_task`), `gen-layers.py` (`check_trackball`, `trackball_c`, the format's field list),
  `app_profile.c` / `.h` (entry type 6, `app_profile_trackball`), `ident.c`, `ident.md`, `layers-overlay.md`,
  `app-profiles.md`, `VERSION` (`claude-tools/bump-version.sh minor`), `release.md` (a summary row and a `### x.y.z`
  section, or `./build.sh build`'s checks fail).
- qmk-hid-host: `src/trackball.rs`, `src/layer_file.rs` (`LAYER_FIELDS`, `trackball_formats_as_gen_layers`),
  `src/layers.rs` (`TRACKBALL_FROM_IDENT`, `KeyboardLayers.trackball`, `compile_layers`' empty-means-unset rule),
  `src/profiles/mod.rs`, `macos/Trackball.swift`, `macos/Layers.swift`, `macos/LayerFile.swift`,
  `macos/ProfilesWindow.swift`, `macos/ProfileForm.swift`, `macos/DeviceBoardView.swift`,
  `tools/render-board/main.swift`, `CLAUDE.md`. Commits: host da2ec19, d057ac9; firmware b0a1d1a9d4, 8e05ea0fad.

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
- 2026-12-20: 5.37.0 flashed; the user checked a profile's trackball on the keyboard ("profile trackball works"). T1
  and T3's trackball part done; next, T2 (haptics per layer and per key), to design first.
- 2026-12-20: T2's starting point written up (the section above): today's haptics code, a proposed shape after T1's,
  and six questions for the user. The user picks it up 2026-12-21.
- 2026-12-21: the user answered the six (Decisions); "Design" written; building starts (firmware 5.38.0).
- 2026-12-21: T2 built: firmware 5.38.0 (compiles; kinds 14-16, `_HAPTIC` preview, `haptic_when`, `NO_HAPTIC_*`
  gone), the host (`haptics.rs`, kinds 14-16 and the preview provider, tested) and the app (the key editor's Haptic
  section with its effect list and When, the layer's Haptics… popover, the board's squiggle, Settings' Keys buzz on;
  `pipeline.sh render`). Waiting for build.sh's checks, a flash and the user's check on the keyboard.
- 2026-12-21: 5.38.0 flashed; the user checked T2 on the keyboard ("haptics work", the preview click felt). They
  found no way to set a haptic on an app profile, which was T3's part still to come; built the same day: firmware
  5.39.0 (profile entry type 7 on key and encoder direction slots and slot `0xFD`, `_IDENT` profiles 8), the host
  (`haptics::profile_*`, tested) and the app (the key editor's Haptic section on a profile slot, the profile's
  Haptics… beside Layer colour, the squiggle on its board).
