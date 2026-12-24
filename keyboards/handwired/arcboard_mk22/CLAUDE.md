# arcboard_mk22

QMK firmware for a handwired split keyboard: STM32F407 per half (tinyuf2 bootloader), with a trackball, encoders, ST7789 display, WS2812 LEDs, piezo and haptics on each half.

## Where things are

- This folder is the working directory. The QMK repo root is `/Users/christrotter/git/qmk_firmware` (`../../..`). Read QMK core there (`quantum/`, `drivers/`, `platforms/chibios/`, `docs/`) instead of relying on memory or the web.
- **Never edit anything outside this keyboard folder.** The repo is a fork of QMK and the rest isn't our code: core, drivers, platforms, build system and other keyboards are read-only. Keyboard-level and keymap-level changes in this folder are fine. If a fix seems to need a core change, override it from here (weak functions, `config.h`, `_kb`/`_user` hooks), or stop and say so. `../arcboard_mk20` is the previous board, for reference only.
- `readme.md`: how each subsystem works and why. Search it for the subsystem you're about to change. "Old notes" onward is historical.
- `performance.md`: scan-rate analysis, what's been tried, and open suggestions. Read it before performance work. Its settings can lag the code; `config.h` wins.
- `issues.md`: running tally of open issues, ranked by priority (P1 first). Its header explains the format and the priorities; mention any open P1 when starting work here.
- `issues-fixed.md`: fixed issues, moved out of `issues.md`.
- `wont-do.md`: changes we've decided against, and why. Read it before proposing or starting a fix or tuning change. Its header explains the format.
- `improvements.md`: running list of the current feature set, features tried and removed, and ideas, across this repo and `~/git/qmk-hid-host`, plus the WLED features that need the keyboard or the host. wled-pipeline's own features and ideas (anything that changes only that repo) go in its `improvements.md` (`~/git/wled-pipeline/improvements.md`) instead. Its header explains the format. Keep it current in the same change as the work:
  - a feature added, changed or removed (here, in qmk-hid-host, or a WLED feature that spans repos) updates its entry
  - an idea the user mentions, or one you suggest that they don't reject, goes under Ideas right away, even mid-task and even if half-formed, so it isn't lost
  - check Ideas before proposing a feature, and move an idea to the feature set when it's done
- `release.md`: firmware versions (semver, in `VERSION`) and what counts as major, minor or patch here. A change that alters the firmware bumps `VERSION` with `claude-tools/bump-version.sh` and adds its release entry, in the same change; docs and tooling changes don't.
- `app-profiles.md`: design and phased plan for app profiles, a single `_APP` layer that takes on each app's or tab's controls from a host-side file, replacing the per-app layers. Read it before touching app layers, raw HID app sensing, or the matching parts of `~/git/qmk-hid-host`.
- `keyboard-files.md`: design and phased plan for keyboard files: LittleFS on the SPI flash, host files backed up to the board and pulled on another Mac, the fin progress bar, and settings storage. Read it before touching the SPI flash, EEPROM storage or file sync.
- `configuring-the-keyboard.md`: the user's guide to how the keyboard is configured (the factory layers, the keyboard's layer file, app profiles, home base and away), its failure cases and recovery, against stock QMK and VIA. Keep it in step when layer storage, bootmagic or recovery changes; its Status table says what's built.
- `layers-overlay.md`: design and formats of the layers overlay (`layers_overlay.c`): `/host/layers.bin`, read over the compiled layers, without flashing; since 5.18.0 built from the layer file rather than an overlay (its header says what stayed). Read it before touching layer lookups, `layers.json`'s shape, `_LAYERS` or the storage hook.
- `layers-on-keyboard.md`: the keyboard's own `layers.json` as the one source of truth (built and checked 2026-12-16, firmware 5.18.0): seeded from the factory file compiled into the image, `LAYERS_RESET`, home base and away Macs in the host app; replaced the overlay split. Read it before changing layer storage, `gen-layers.py` or the layer sync.
- `../arcpedals_mk2/layers-on-pedals.md`: the foot pedals on this keyboard's layers (built and checked 2026-12-17, firmware 5.19.0, pedals 1.5.0): the pedal parts of `layers.json`, `_LAYER_STATE` (`0x14`) and the pedals' layer keys (`_LAYER` `0x10`/`0x11`) through the relay, the pedals' layer block (`_PEDAL_LAYERS`, `0x13`, reserved here). Read it before changing the layer enum, `layers.json`'s shape, `gen-layers.py` or the layer state packets.
- `combos-tap-dances-macros.md`: design for combos, tap dances and macros made in the menu-bar app and kept in the layers overlay's files, without flashing. Read it before touching combos, tap dances, `QK_MACRO` or `layers.bin`'s format.
- `build-and-flash.md`: design for the menu-bar app's Build & Flash tab: the cases it handles (casual update, QMK update, an accidental or broken flash), the `_FIRMWARE` HID type, and flashing both halves without `QK_BOOT`. Read it before touching flashing, `build.sh` or the bootloader path.
- `multiple-boards.md`: design and phases for more than one mk22 (or set of pedals) plugged into one Mac: the USB serial (the chip id), the board id across both halves, the active board picked in Settings, per-board host state. Read it before touching device selection, the host's per-keyboard files or `fw_sync`.
- `bootloader.md`: design for the Build & Flash tab's Bootloader sub-tab: tinyuf2 built from `~/git/tinyuf2` and written with a firmware build through the ROM DFU bootloader, one half at a time, with a wipe that can keep the settings and files. Read it before touching tinyuf2, DFU or the factory wipe.
- `ident.md`: design of `_IDENT` (`0x12`), the reply on connect giving a device's firmware version and each host feature's version (the keyboard and the pedals alike), and how the host uses it. Read it before adding or changing a HID feature the host uses: its feature table and rules are kept in step.
- `meeting-controls.md`: design and phases for the meeting mute and camera keys (`meeting.c`), toggled through qmk-hid-host's `qmk-meeting` helper in Zoom, Teams, Slack and Meet. Read it before touching `_MEETING` or the helper.
- `input-test.md`: design and phases for the self-test (`selftest.c`, built 5.44.0) and input test (`input_test.c`, `input_map.c`, built 5.46.0), both on the config screen's `DIAG` tab: a check at boot and on demand of what can answer back (trackball, haptic driver, SPI flash, split link, stuck keys), then a map on each half's screen lighting each key, encoder direction and ball direction as it's used, with input to the Mac off; it also starts by itself after a factory wipe. Read it before touching `pre_process_record_user`'s gate, the per-ball hook, `DIAG`'s lines or the boot sequence.
- `led-animations.md`: design, decisions, open questions and releases for animated leds (board, layer and key presets, the layer's fin and WLED, encoders, demo mode), and the led positions in `keyboard.json` (R0, written by qmk-hid-host's `tools/led-positions.py` from its device definition: don't edit them by hand). Read it before touching `rgb_ledmaps.c`'s drawing, `keyboard.json`'s rgb matrix layout or the encoders' leds.
- `menu-bar-app-redesign.md`: the menu-bar app's redesign (8-bit looks, the board view of the keyboard and pedals in App Profiles, palette sync with the keyboard): decisions, what's built, how the theme works and what's next. Read it before touching `~/git/qmk-hid-host/macos`'s look, the board view or `_PALETTE`.
- `claude-tools/`: helper scripts for Claude, one job per script; its `README.md` lists them. Check there before writing a one-off, and put new reusable ones there rather than in `build.sh`.
- Claude skills (slash commands such as `/idea`) go in `~/.claude/skills/`, one folder per skill with its scripts, never in a repo's `.claude/skills/`: a project skill loads only in sessions started in that repo, and the mk22 setup spans several repos. A skill calls its own scripts by absolute path under `~/.claude/skills/` (the user, 2026-12-22; a skills repo of their own is planned).
- `tools/`: the pipeline's tools, scripts that `build.sh` or the menu-bar app run (building tinyuf2, cutting a firmware `.bin`); its `README.md` lists them. Anything the app or the build depends on goes here, never in `claude-tools/`, which is only for Claude's helpers (less token spend, faster and more reliable work). Builds and other outputs are temporary files, never committed: a temporary folder or the gitignored firmware archive (the user, 2026-12-22).
- `keymaps/christrotter/songs.md`: read before touching piezo songs, and check songs with `song_tool.py`.
- `keymaps/christrotter/haptics.md`: the haptic settings worth tuning; keep it in step with the keymap `config.h`'s haptic block.
- `keymaps/christrotter/config-screen.md`: every line on the config screen, what it should read and what it means when it doesn't; keep it in step with `draw_config` and `config_live_task` in `ui.c`.
- `keymaps/christrotter/sleep-mode.md`: the sleep lighting patterns and settings, and which QMK effects work on this board; keep it in step with the keymap `config.h`'s sleep block and `rgb_matrix_user.inc`.

## Building

- `./build.sh build` lints and compiles in seconds. Run it after every code change. It runs `keymaps/christrotter/build-checks.py` before and after the compile, like a pre-commit hook: each check prints `PASS`, `WARN` or `FAIL`, and a `FAIL` stops the build without archiving it (the root `.uf2` is put back). Before: the factory layers' way out, a `release.md` section for `VERSION`, `VERSION` against the archive, uncommitted changes; then lint; after: size, the settings layout against the last archived build, the split link. Each archived build keeps its `.elf` and a sidecar `<name>.json` (image crc, settings schema, the checks), which the menu-bar app's Build & Flash reads; `./build.sh checks` prints the current build's checks again. Report any `WARN` or `FAIL`.
- Never flash the keyboard or the pedals yourself (the user, 2026-12-21): no `./build.sh flash`, bootloader request, `util/uf2conv.py`, `claude-tools/flash-other.swift` or script doing their steps, even when asked to "flash". A flash is always done by a person, through the menu-bar app's Build & Flash tab. Build (`./build.sh build`), say the build is ready to flash, and stop.
- `./build.sh revert` puts the previous archived build in the root `.uf2`, and `flash` then flashes it without building; `build` returns to the latest; `history` lists the archive (in `~/git/keyboards/qmk_userspace/firmware-history/`). `keep [label]` copies the current build into `firmware-history/known-good/`, which is never pruned, and `restore [name]` puts a known-good build back for `flash` (the newest if no name). Don't revert, restore or delete known-good builds unless asked.
- Lint must pass: since 5.12.0 a lint failure stops the build.
- For changes that shouldn't alter behaviour (comments, renames, moving code), run `claude-tools/firmware-baseline.sh` before editing and `claude-tools/firmware-compare.sh` after. Identical means no flashing or board check is needed. A difference isn't necessarily a bug, but explain it or report it. Skip this for behaviour changes.
- **Settings schema** (`keymaps/christrotter/settings_schema.c`): every saved setting is listed there by name, offset, size and format, so a flash can keep or carry them over (`build-and-flash.md`). Its asserts stop the build when QMK or the keymap adds a field that isn't listed. Bump a field's format when the meaning of its bytes changes; a field moved or changed in the user datablock needs a new `EECONFIG_USER_DATA_VERSION` (the build fails without one); the kb word has no version, so add a new field rather than change one. A new field goes on the end of `user_eeprom_t`.
- Say when a change might need `EE_CLR` (on `_MGMT`), in the reply and in its `release.md` entry: anything that changes what's saved or how it's read back, such as `user_eeprom_t` or the kb block's layout, a default that's only written at reset (`eeconfig_init_*`), or the enabled rgb matrix effects (the saved mode is an index into them, so adding or removing one can change which effect a saved mode means). `EE_CLR` resets every saved setting on that half, so say what it costs. If a change needs it, it's major (see `release.md`).
- The script's `.uf2` outputs (repo root and `~/git/keyboards/qmk_userspace`) are build products; don't edit or commit them.
- The ARM toolchain isn't on `PATH`; it's in `~/Library/Application Support/qmk/bin` (e.g. `arm-none-eabi-size` on `.build/handwired_arcboard_mk22_christrotter.elf` in the repo root).
- A clean compile doesn't show that hardware behaviour works. Say what needs checking on the board, and whether it can be tested by flashing only one half: if so, which one (e.g. the half with USB); if not, why both are needed (see Split).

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
- **The layers** (keys, key and dpad leds, encoders and their leds, for every layer) are data: the board template, `board-templates/arcboard-mk22/template.json` (versioned, with its `CHANGELOG.md`; [`board-templates.md`](board-templates.md), phase 1, 2026-12-19). `keymaps/christrotter/layers.json` is a board, home base's working copy, which the host syncs with the keyboard: not the image's source any more. `gen-layers.py` in the keymap generates `layers.c` (`keymaps[]`, `ledmaps[]`, `dpadmaps[]`, `encoder_map[]`, `encoder_ledmaps[]`), which `keymap.c` `#include`s; `build.sh` runs it before each build. Edit the template (give it a new version and a changelog line), never `layers.c`. A led cell is a colour name, or `[hue, sat]` for a colour with no name (the app's Custom…), which it writes as `LED_HS(h, s)` (`rgb_ledmaps.h`); `[255, 255]` and `[254, 255]` are refused, being `___t___` and `___o___`. It also writes `layer-names.json` (the colour names, the keymap's own keycodes and keycode `#define`s, read from the headers as qmk-hid-host's app reads them; `layers-on-keyboard.md`), also generated and committed, and `build.sh` archives both files beside each build. It also writes both files as C data into `layer_files.inc` (generated, committed), which `layers_seed.c` compiles into the image and writes to the keyboard's flash. The image's factory file is the template as a board holds it (`gen-layers.py --factory`: `version`, `template: {id, version}`, the layers and keycodes), so a board seeded from it records its template. `gen-layers.py --check` says whether all three are current, `--format` rewrites the template one row per line, `--format-board [path]` a board. Its docstring has the format. `_APP` is `"host": true` there, all transparent. A layer can also carry the foot pedals' cells (`pedalKeys`, `pedalLeds`, a row per foot), which this keyboard ignores: `gen-layers.py` writes the pedals' `layers.c` from them too (the pedals' `build.sh` runs it), and the host sends them to the pedals (`../arcpedals_mk2/layers-on-pedals.md`), so a layer added, removed or renamed here changes the pedals' firmware as well. The layer enum stays in `arcboard_mk22.h`, colour names in `rgb_ledmaps.h` / `keymap.h`, the keyboard actions (`CUSTOM_KEYCODE_LIST`) in `keymap.h`; every other custom keycode is `layers.json`'s `keycodes` ([`custom-keycodes.md`](custom-keycodes.md)), which `gen-layers.py` writes into `factory_keycodes.h` (the names, generated and committed) and `layers.c` (the text, macros and tap / holds `custom_keycodes.c` runs). These are the factory layers: the keyboard keeps its own `layers.json` on the SPI flash (seeded from this one, `layers_seed.c`), which the host builds into `layers.bin` and `layers_overlay.c` reads over them (`layers-on-keyboard.md`), so `layers.json`'s shape (rows, cell order, the optional `template` and `homeBase`) and the layer names are also a format qmk-hid-host depends on: its `layer_file.rs` and the app's `LayerFile.swift` write it exactly as `--format` does.
- `ui.c`, `piezo.c`, `layers.c`, `pointing.c` and `haptics.c` are `#include`d by `keymap.c`, so they share one translation unit: don't add them to `SRC`, and keep names unique across them. `input_map.c` is `#include`d by `ui.c`, likewise. `hid_functionality.c` and `rgb_ledmaps.c` are compiled separately through `rules.mk`.
- Before defining a `_user` or `_kb` hook, grep for it. Each can exist only once, and they're spread across files (e.g. `keyboard_pre_init_user` is in `piezo.c`). `keyboard_post_init_user` and `housekeeping_task_user` are in `keymap.c` and only call each subsystem's `*_post_init` and `*_task`, so disabling one feature doesn't drop another's.
- Keep diffs to what was asked. No drive-by refactors or reformatting; log other problems in `issues.md` and mention them instead of fixing them. Don't work through that list unless asked. If the requested change fixes an entry, move its row to `issues-fixed.md`.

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
- Give every performance improvement, proposed or applied, an estimated change in master scans/s (e.g. `+250 scans`), worked out from the latest measured rate in `performance.md`. If it only helps in some states or only shortens stalls, say so (e.g. `+25 scans while APPSENSE pulses`, `~0 scans, latency only`). Put it in the `Est. scans` column when adding the item there.
- Say whether a performance claim is measured or estimated. Measured means the on-screen `SCANS` label, or since 5.23.0 the scan telemetry on the host (`./pipeline.sh scans` and `savetest` in qmk-hid-host).
- The scan floor (the user, 2026-12-18): typing and mousing need at least 1,000 master scans/s; under that, they're affected. Background work (storing files, copying to the other half, syncing) must keep every second at 1,000 or more. Down to 800 is acceptable only in a burst of 1-2 s. Scans matter more than how fast background work finishes: slow it down or defer it rather than go under the floor. qmk-hid-host's `./pipeline.sh savetest` checks a save against it.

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
- When behaviour or config described in `readme.md` or `performance.md` changes, update it in the same change.
- The working branch is `arcboard-series`, on a fork. The working tree often has uncommitted tuning; don't revert or commit it. Don't commit or push unless asked.
