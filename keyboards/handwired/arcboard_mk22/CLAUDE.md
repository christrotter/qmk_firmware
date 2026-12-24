# arcboard_mk22

QMK firmware for a handwired split keyboard: STM32F407 per half (tinyuf2 bootloader), with a trackball, encoders, ST7789 display, WS2812 LEDs, piezo and haptics on each half.

This file has the rules most tasks need. The rest is in the files it points to: read the matching one before starting that kind of work.

## Rules that always apply

- **Never edit anything outside this keyboard folder.** The QMK repo root is `../../..`; core, drivers, platforms, build system and other keyboards are read-only. If a fix seems to need a core change, override it from here (weak functions, `config.h`, `_kb`/`_user` hooks), or stop and say so. `../arcboard_mk20` is the previous board, for reference only.
- **Never flash the keyboard or the pedals yourself** (the user, 2026-12-21): no `./build.sh flash`, bootloader request, `util/uf2conv.py`, `claude-tools/flash-other.swift` or script doing their steps, even when asked to "flash". A person flashes, through the menu-bar app's Build & Flash tab. Build, say the build is ready to flash, and stop.
- Read QMK core in the repo (`quantum/`, `drivers/`, `platforms/chibios/`, `docs/`) instead of relying on memory or the web.
- The working branch is `arcboard-series`, on a fork. The working tree often has uncommitted tuning; don't revert or commit it. Don't commit or push unless asked.
- Keep diffs to what was asked. No drive-by refactors or reformatting; log other problems in `issues.md` and mention them instead of fixing them. Don't work through that list unless asked.

## Read before you touch

`docs-index.md` says what each file covers and which to keep in step with the code.

| Before touching | Read |
|---|---|
| any subsystem | `readme.md` (search it for the subsystem; "Old notes" onward is historical) |
| layers, keys, key leds, keycodes, `layers.json`, `template.json`, `gen-layers.py`, the layer enum | `factory-layers.md` |
| layer storage, layer lookups, the layer sync, `_LAYERS` | `layers-on-keyboard.md`, `layers-overlay.md` |
| the layer enum, `layers.json`'s shape, `gen-layers.py`, layer state packets | also `../arcpedals_mk2/layers-on-pedals.md` |
| bootmagic or recovery | `configuring-the-keyboard.md` (keep in step) |
| combos, tap dances, `QK_MACRO`, `layers.bin`'s format | `combos-tap-dances-macros.md` |
| app layers, raw HID app sensing | `app-profiles.md` |
| a HID feature the host uses | `ident.md` (its feature table is kept in step) |
| SPI flash, EEPROM storage, file sync | `keyboard-files.md` |
| saved settings (`user_eeprom_t`, the kb block, reset defaults), enabled rgb matrix effects | `building.md`, Saved settings |
| flashing, `build.sh`, the bootloader path | `build-and-flash.md`, `building.md` |
| tinyuf2, DFU, the factory wipe | `bootloader.md` |
| device selection, per-keyboard host files, `fw_sync` | `multiple-boards.md` |
| `_MEETING` or its helper | `meeting-controls.md` |
| `pre_process_record_user`'s gate, the per-ball hook, `DIAG`, the boot sequence | `input-test.md` |
| `rgb_ledmaps.c`'s drawing, the rgb matrix layout, encoder leds | `led-animations.md` (led positions are generated: don't edit by hand) |
| the menu-bar app's look, the board view, `_PALETTE` | `menu-bar-app-redesign.md` |
| performance, scan rate | `performance.md` |
| songs, haptics, the config screen, sleep lighting | `songs.md`, `haptics.md`, `config-screen.md`, `sleep-mode.md` in `keymaps/christrotter/` |
| scripts or Claude skills | `docs-index.md`, Scripts and skills |

## Lists to keep current

Each file's header explains its format.

- `issues.md`: open issues, P1 first. Mention any open P1 when starting work here. Fixed ones move to `issues-fixed.md`.
- `wont-do.md`: changes decided against. Read it before proposing or starting a fix or tuning change.
- `improvements.md`: features and ideas, across this repo and `~/git/qmk-hid-host`; anything that changes only wled-pipeline goes in `~/git/wled-pipeline/improvements.md`. In the same change as the work, update the entry of a feature added, changed or removed. Put an idea the user mentions, or one you suggest that they don't reject, under Ideas right away, even mid-task or half-formed. Check Ideas before proposing a feature.
- `release.md`: a change that alters the firmware bumps `VERSION` with `claude-tools/bump-version.sh` and adds its release entry, in the same change; docs and tooling changes don't. It says what is major, minor or patch.
- When behaviour or config described in `readme.md` or `performance.md` changes, update it in the same change.

## Building

- Run `./build.sh build` after every code change; it lints, checks and compiles in seconds. Lint must pass. Report any `WARN` or `FAIL`.
- For changes that shouldn't alter behaviour (comments, renames, moving code), run `claude-tools/firmware-baseline.sh` before editing and `claude-tools/firmware-compare.sh` after. Identical means no flashing or board check is needed; explain or report a difference.
- Say when a change might need `EE_CLR` (anything that changes what's saved or how it's read back; `building.md`), in the reply and in its `release.md` entry, and what it costs: it resets every saved setting on that half. A change that needs it is major.
- Don't edit or commit the `.uf2` outputs or any other build output. Don't revert, restore or delete known-good builds unless asked.
- A clean compile doesn't show that hardware behaviour works. Say what needs checking on the board, and whether flashing one half is enough: if so, which one; if not, why both are needed.
- `building.md` has the build checks, the archive commands (`revert`, `history`, `keep`, `restore`) and the ARM toolchain's path.

## Where code goes

| What | Where |
|---|---|
| pins, peripherals, hardware limits, LED chain layout | keyboard `config.h` |
| ChibiOS peripherals, timers, DMA | `halconf.h`, `mcuconf.h` |
| matrix, layout, encoder pins, split and RGB matrix setup | `keyboard.json` |
| hardware behaviour anyone's keymap would need | `arcboard_mk22.c`, in `_kb` hooks |
| preferences: colours, brightness, timeouts, CPI, feature tuning | keymap `config.h` |
| personal behaviour, layers, UI, sounds | `keymaps/christrotter/`, in `_user` hooks |
| build features and source lists | the matching level's `rules.mk` |

- Anything configurable is a named `#define` in the right `config.h`, with a short comment giving its units and effect. No magic numbers in `.c` files. Values that are purely internal to one file can stay there.
- A keymap overriding a keyboard default needs `#undef` first. Check both `config.h` files before changing a value, since the keymap's wins (e.g. `PMW33XX_CPI`).
- Keyboard code must not depend on keymap code, and `_kb` hooks must call their `_user` counterpart where QMK expects it.
- Guard optional features with their `*_ENABLE` define.

## Scope

- One subsystem per `.c` file: UI, encoders, haptics, audio, pointing, RGB and HID each get their own. Don't add a feature to a file because a hook it needs is already there; put the logic in its own file and call it from the hook.
- Keep symbol visibility small too: `static` functions and variables, function-local statics where possible, `const` tables. Expose only what another file needs, through a header.
- **The layers are data.** Edit `board-templates/arcboard-mk22/template.json` (give it a new version and a changelog line), never the generated files: `layers.c`, `layer-names.json`, `layer_files.inc`, `factory_keycodes.h`. `keymaps/christrotter/layers.json` is the user's own board, synced by the host. The format is shared with qmk-hid-host and the pedals: read `factory-layers.md` first.
- `ui.c`, `piezo.c`, `layers.c`, `pointing.c` and `haptics.c` are `#include`d by `keymap.c`, so they share one translation unit: don't add them to `SRC`, and keep names unique across them. `input_map.c` is `#include`d by `ui.c`, likewise. `hid_functionality.c` and `rgb_ledmaps.c` are compiled separately through `rules.mk`.
- Before defining a `_user` or `_kb` hook, grep for it. Each can exist only once, and they're spread across files (e.g. `keyboard_pre_init_user` is in `piezo.c`). `keyboard_post_init_user` and `housekeeping_task_user` are in `keymap.c` and only call each subsystem's `*_post_init` and `*_task`, so disabling one feature doesn't drop another's.

## Fixing issues

Before changing code for an issue, tell the user:

- **Hypothesis:** what is wrong, the mechanism, and what symptom it causes on this board. If there's no observed symptom, say so: being out of spec or unlike QMK's default isn't a symptom.
- **Data:** what supports it (code, datasheet, schematic, a measurement, something the user saw) and where it came from. Mark anything inferred or not rechecked. An `issues.md` entry is a lead, not evidence. For a claim that something is missing (a check, guard, throttle or init), read the functions it calls, down into QMK core, before believing it. Differing from similar code in this folder isn't evidence: the other copy may be redundant.
- **Why it's like this now:** check `git log -S`, `../arcboard_mk20` and the docs for why the current value or code was chosen. If nothing explains it, say that.
- **Test:** what to check on the board, and what result would show the hypothesis is wrong.

If the change affects hardware behaviour (SPI, I2C, serial, clocks, pins, timing, power) and there's no symptom or the data is thin, stop there and ask before editing. For simple cleanup and docs issues, a sentence or two is enough.

- Change one thing at a time, so a board test has one explanation.
- When an issue is fixed, move its row from `issues.md` to `issues-fixed.md` with the date or commit. Don't move a hardware or behaviour issue until the user confirms it on the board. A clean compile isn't confirmation.
- If a change fails on the board, undo it and report what was observed separately from what's guessed. Don't try another value without a new hypothesis.
- When a change is rejected, with the user's agreement add it to `wont-do.md` with its issue ID, then remove its row from `issues.md`. Reopen one only if its "look again if" condition is met or the user asks.

## Performance

Scan rate matters. Everything in the main loop, and every SPI write, blocks the matrix scan.

- In per-scan paths (`matrix_scan_*`, `housekeeping_task_*`, `encoder_driver_task`, pointing tasks), throttle work with timers and return early when nothing changed. Avoid redundant timer reads; `timer_read32()` does a 64-bit division here.
- No blocking waits after init. The existing exceptions are the matrix settle delay and the bootloader screen.
- Display: redraw only what changed, in small pieces per frame. Whole-screen draws are for one-off screens only.
- Screen layouts can be checked without flashing: `claude-tools/render-screen/render.sh <scene>` renders the keymap's drawing code on the Mac with QMK's own painter and fonts, pixel for pixel. Render before and after a layout change and look at the PNG. A screen it can't reach yet needs its drawing in a file of its own (as `input_map.c`) and a scene file (`claude-tools/README.md`).
- RGB: `rgb_matrix_indicators_user` runs every RGB frame, so keep per-LED work cheap.
- The scan floor (the user, 2026-12-18): typing and mousing need at least 1,000 master scans/s; under that, they're affected. Background work (storing files, copying to the other half, syncing) must keep every second at 1,000 or more. Down to 800 is acceptable only in a burst of 1-2 s. Scans matter more than how fast background work finishes: slow it down or defer it rather than go under the floor. qmk-hid-host's `./pipeline.sh savetest` checks a save against it.
- Give every performance change an estimated effect in master scans/s, and say whether a claim is measured or estimated (`performance.md`, Reporting a change).

## Split

- The same firmware runs on both halves, and either half can be the master. Consider both roles and both sides for every change: `is_keyboard_master()` (has USB) and `is_keyboard_left()` (handedness pin) are different questions.
- `process_record_*` and host/HID state exist only on the master. To show or use that state on the slave, sync it with an RPC.
- New RPCs go in `SPLIT_TRANSACTION_IDS_KB` or `SPLIT_TRANSACTION_IDS_USER`. Prefer adding a field to an existing sync struct. Payloads must fit the RPC buffer.
- Sync on change plus a slow periodic resend, not every scan.
- `transaction_rpc_exec`/`_send` already return false without touching serial when the link is down, so RPC callers don't need their own `is_transport_connected()` check. The link only counts as down after 10 consecutive failed scans (~2 s, estimated). Until then, a failed RPC blocks for at least one 20 ms timeout.
- RPC handlers on the slave run on the serial thread, mid-transaction: copy the data and return. No drawing, EEPROM writes or waiting in them.
- Changing a synced struct, an RPC ID or the serial settings means flashing both halves.
- A new RPC needs an entry in `keymaps/christrotter/build_info.py`'s `RPC_PAYLOADS` (what it carries), or the build stops. That feeds the split fingerprint, which the build compares with the last archived build's to warn that the halves won't talk until both are flashed.
- Each half checksums its own image after boot and the halves swap version and checksum (`firmware.c`, `RPC_ID_USER_FW_SYNC`); different builds put a blinking FIRMWARE MISMATCH band on both panels.

## Hardware

- Don't guess pins, nets or electrical behaviour. Every PCB design relevant to this board lives in `~/git/kicad`: `arcboard-stm32-mk2` is the mainboard (MCU, SPI flash, power, peripherals; its `schematic.pdf` and `.kicad_sch` are the reference for any pin or net), `arcboard-mk22-ffc` is the loom, plus the encoder boards.
- Other boards are at `github.com/christrotter` (linked from `readme.md`); clone what you need into `~/git/kicad`. Treat KiCad files as read-only.
- Net names and pin order can change between the mainboard and the loom, so trace a signal through both.
- Before assigning a timer, DMA stream or alternate function, check it against the existing ones in `mcuconf.h`, `halconf.h` and `config.h`, and against the STM32F407 reference manual.
- Keep values and comments that record hardware workarounds (settle delay, encoder filter, DRV2605L standby, power-up order) unless asked to change them.

## Conventions

- Match the surrounding code's style. Comments are lowercase, and explain why rather than what.
- Generated assets in `graphics/` (`*.qgf.c`, `*.qff.c`) are never hand-edited; `readme.md` has the commands. New assets also need a `SRC` line in the keymap's `rules.mk`.
