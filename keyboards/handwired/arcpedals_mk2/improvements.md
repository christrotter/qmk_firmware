# Improvements: made, tried, ideas

A running list of what the pedals do, what was tried and taken out, and ideas not yet done. Features that span the mk22 or qmk-hid-host also get a line in the mk22's `improvements.md`, which is the shared list for the keyboard and the host.

How to keep it up to date:

- Update this file in the same change as the work: a new feature goes under **Current feature set**; a feature taken out moves to **Tried and removed**; an idea raised in conversation goes under **Ideas** straight away, even if it's half-formed.
- One line per entry, with the date (or commit), and the repo when it isn't this one. The detail lives in `readme.md` or the other repo; link to it rather than repeating it.
- This file is about features. Bugs go in `issues.md`, rejected changes in `wont-do.md`.
- When an idea is done, move it to the feature set. When it's dropped, move it to **Tried and removed** (if it was tried) or delete it with a note in `wont-do.md` (if it was ruled out without trying).

Dates before 2026-12-11 come from git history and the readme's old notes.

## Current feature set

### Hardware

- RP2040-Plus per foot, four pedals each (left, toe, ball, right), per-key LEDs and four indicators per foot (2023; readme "Hardware", "Old notes")
- half-duplex serial between the feet on PIO1 (2023)

### Layers and input

- layers `_SCROLL`, `_APP`, `_MOUSE`, `_MGMT` (readme "Layers"); `_APP` replaced `_FUSION` in 1.1.0 (2026-12-11)
- the ball pedals cycle `_SCROLL` → `_MOUSE` → `_MGMT`, keeping `_APP` (2023; skips `_APP` since 1.1.0)
- `_MGMT`: `EE_CLR`, `QK_BOOT`, and three keys that act on the mk22 through the host's relay (rect layer, oneshot ⌘, drag-scroll; 2026-11-23)

### App profiles

- the `_APP` layer takes the focused app's pedal slots (`PEDAL_*`, `0xE0`–`0xE7`) from the same push the mk22 gets: keycodes and LED colours per pedal, the profile's colour on the indicators (and the retired ring); swapped in once every pedal is up, synced to the slave; never replies on the wire (1.1.0, 2026-12-11; readme "App profiles", the mk22's `app-profiles.md`)
- qmk-hid-host side: the pedal slot names, mouse keycodes (`MS_*`) as profile keycodes, a "Foot pedals" section in the App Profiles editor, and Fusion's old pedal layer in `dist/profiles.json` (qmk-hid-host, 2026-12-11)

### Raw HID

- the mk22's `KC_PD_LAYER` cycles the pedal layer through the host's relay (2025-11-30; broken 2026-11-23, back in 1.1.0)
- `_IDENT`, `_FIRMWARE` info and the profile ack, on the same terms as the mk22, once the host has asked `_IDENT` (1.2.0, 2026-12-13; built, not yet checked on the pedals; the mk22's `ident.md`)

### RGB

- per-layer ledmaps for the pedals and indicators (2023)

### Tooling and process

- `build.sh`: lint and build both halves' firmware (each has its own handedness), archive every build as a pair, `flash left|right`, `revert`, `history`, `keep`, `restore` (2026-12-11; readme "Building and flashing")
- `VERSION` and `release.md`, `claude-tools/` (version bump, firmware baseline and compare), `CLAUDE.md`, and the issue, won't-do and improvement files, after the mk22's (2026-12-11)

## Tried and removed

| What | Removed | Why | Replaced by |
|---|---|---|---|
| `_FUSION` layer, picked by the host's `_APPSENSE` app ID for Fusion and by a flick up | 2026-12-11 (1.1.0) | the host stopped sending app IDs when app profiles replaced them on the mk22 (2026-12-08), so it was never picked by app any more | Fusion's app profile, with pedal slots |
| PMW3360 trackball in a 24-LED ring on the right foot, and its flicks picking a layer (right `_SCROLL`, left `_MOUSE`, down `_MGMT`; the ring in the layer's or profile's colour) | 2026-12-16 (hardware; the firmware code is still there) | an early prototype, no longer used: fun, but too far to reach, and layers didn't change often enough (readme "Old notes") | the ball pedals and the mk22's `KC_PD_LAYER` |
| sending the layer colour to the host for WLED (`send_layer_colour`) | 2026-11-23 | layer control and WLED moved to the mk22 (2025-11-30) | the mk22's `_WLED` packets |

## Ideas

| Idea | Notes | Raised |
|---|---|---|
| base layers from a JSON layer file the host sends, instead of `keymap.c`, so the menu-bar app's base layer view edits the pedals as it does the mk22 (its `layers-on-keyboard.md`); decided 2026-12-17: the pedals' layers become the keyboard's (a `pedals` part per layer in the mk22's `layers.json`, the pedals following the keyboard's layer state), sent the pedals' own way as an EEPROM block over a new `_PEDAL_LAYERS` (`0x13`), `_IDENT` byte 14; design in [`layers-on-pedals.md`](layers-on-pedals.md), every question answered; phase 1 built and checked on both feet 2026-12-17, 1.3.0: the keyboard's layers from its layers.json; phase 2 built 2026-12-17, 1.4.0 with the mk22 5.19.0: following the keyboard's layer state, layer keys sent to it; phase 3 built 2026-12-17, 1.5.0: the layer block in eeprom, `_PEDAL_LAYERS`, flashed and checked on both feet with phase 2 (qmk-hid-host `ui-change-proposal.md`, phase 2b) | the user's ask | 2026-12-16 |
| flash from the menu-bar app's Build & Flash | the mk22's `improvements.md` (Host and WLED) has the plan: the USB foot through the RP2040 ROM bootloader, the other by moving the cable | 2026-12-17 |
| the pedals' own keycodes in profiles | pedal slots only take plain QMK keycodes; the host would need the pedals to list theirs, which means a per-device push (`wont-do.md`) | 2026-12-11 |
| show the profile's label somewhere | the pedals have no display; maybe a short indicator animation on a profile change | 2026-12-11 |
| bypass on the pedals | the mk22's app-profiles bypass idea doesn't apply while pedal slots aren't typing keys | 2026-12-11 |
