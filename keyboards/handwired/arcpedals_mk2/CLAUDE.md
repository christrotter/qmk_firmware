# arcpedals_mk2

QMK firmware for handwired split foot pedals: a Waveshare RP2040-Plus per foot, four pedals each (left, toe, ball, right), per-key WS2812 LEDs, and on the right foot a PMW3360 trackball that picks the layer, inside a 24-LED ring (retired 2026-12-16: an early prototype, no longer used; its firmware code is still there). No display, encoders, audio or haptics. They work alongside the arcboard mk22 and qmk-hid-host, and take part in the mk22's app profiles.

## Where things are

- This folder is the working directory. The QMK repo root is `/Users/christrotter/git/qmk_firmware` (`../../..`). Read QMK core there (`quantum/`, `drivers/`, `platforms/chibios/`, `docs/`) instead of relying on memory or the web.
- **Never edit anything outside this keyboard folder,** except where a cross-board doc says to (below). The repo is a fork of QMK and the rest isn't our code: core, drivers, platforms, build system and other keyboards are read-only. If a fix seems to need a core change, override it from here (weak functions, `config.h`, `_kb`/`_user` hooks), or stop and say so. `../arcpedals_mk1` and `../arcpedals_mk3` are the other pedal builds, for reference only.
- `../arcboard_mk22` is the keyboard the pedals work with. Its `app-profiles.md` ("Formats (phase 0)") is the shared protocol for app profiles; a change to the pedals' part of it updates that section and the "app profiles on the foot pedals" entry in its `improvements.md`. Its `hid_functionality.h` holds the raw HID packet types; keep `keymaps/christrotter/hid_functionality.h` in step with it.
- `../arcboard_mk22/ident.md`: `_IDENT` (`0x12`), the reply on connect giving the firmware version and each host feature's version. The pedals answer it on the same terms as the keyboard (from 1.2.0); its feature table is shared, so a pedal change the host can see bumps a feature there.
- `layers-on-pedals.md`: the pedals on the mk22's layers (built and checked 2026-12-17, 1.3.0-1.5.0): the pedal parts of its `layers.json`, following its `_LAYER_STATE`, layer keys sent to it, the layer block (`layer_block.c`, `_PEDAL_LAYERS`, `0x13`) the host writes, safe start. Read it before changing layers, `rgb_ledmaps.c`'s lookups or `layer_block.c`.
- `~/git/qmk-hid-host` is the host. It broadcasts every packet to every device and relays packets between them. Its pedal slot names are `PEDAL_SLOTS` in `src/profiles/mod.rs` and the pedals' device definition, `devices/arcpedals_mk2.json` (the menu-bar app's board and slot list; tested against `PEDAL_SLOTS` and this folder's `keyboard.json`); keep both in step with `app_profile.c`. It has its own CLAUDE.md and issue files.
- `readme.md`: how each subsystem works and why. Search it for the subsystem you're about to change. "Old notes" onward is historical (build journal, usage notes, parts).
- `issues.md`: running tally of open issues, ranked by priority (P1 first). Its header explains the format and the priorities; mention any open P1 when starting work here.
- `issues-fixed.md`: fixed issues, moved out of `issues.md`.
- `wont-do.md`: changes we've decided against, and why. Read it before proposing or starting a fix or tuning change.
- `improvements.md`: the pedals' current feature set, and features tried and removed. Keep it current in the same change as the work: a feature added, changed or removed updates its entry; an idea the user mentions, or one you suggest that they don't reject, goes under Ideas in `~/git/arc-host/improvements.md` right away, the one list for every mk22 repo. A feature that spans the mk22 or the host also gets a line in the mk22's `improvements.md`.
- `release.md`: firmware versions (semver, in `VERSION`) and what counts as major, minor or patch here. A change that alters the firmware bumps `VERSION` with `claude-tools/bump-version.sh` and adds its release entry, in the same change; docs and tooling changes don't.
- `claude-tools/`: helper scripts for Claude, one job per script; its `README.md` lists them. Check there before writing a one-off, and put new reusable ones there rather than in `build.sh`.
- Claude skills (slash commands such as `/idea`) go in `~/.claude/skills/`, one folder per skill with its scripts, never in a repo's `.claude/skills/`: a project skill loads only in sessions started in that repo, and the mk22 setup spans several repos. A skill calls its own scripts by absolute path under `~/.claude/skills/` (the user, 2026-12-22; a skills repo of their own is planned).

## Building

- `./build.sh build` lints and compiles both halves (each has its own firmware; see Split) in under a minute. Run it after every code change.
- Never flash the pedals yourself (the user, 2026-12-21; the mk22's CLAUDE.md). A person flashes, through the menu-bar app's Build & Flash › Pedals or `./build.sh flash left|right`. Build, say it's ready to flash, and stop.
- `./build.sh revert` puts the previous archived pair in the root `.uf2`s, and `flash` then flashes it without building; `build` returns to the latest; `history` lists the archive (in `~/git/keyboards/qmk_userspace/firmware-history/arcpedals_mk2/`). `keep [label]` copies the current pair into `known-good/`, which is never pruned, and `restore [name]` puts a known-good pair back for `flash` (the newest if no name). Don't revert, restore or delete known-good builds unless asked.
- Lint should pass; report any lint error. The script carries on to compile even if lint fails, so check both results.
- For changes that shouldn't alter behaviour (comments, renames, moving code), run `claude-tools/firmware-baseline.sh` before editing and `claude-tools/firmware-compare.sh` after. Identical means no flashing or board check is needed. A difference isn't necessarily a bug, but explain it or report it. Skip this for behaviour changes.
- Say when a change might need `EE_CLR` (on `_MGMT`), in the reply and in its `release.md` entry: anything that changes what's saved or how it's read back (the RGB matrix mode, hue, brightness), or the enabled RGB matrix effects (the saved mode is an index into them). `EE_CLR` also erases the half's handedness; that half's own firmware writes it back on the next boot. If a change needs it, it's major (see `release.md`).
- The `.uf2` outputs (repo root and `~/git/keyboards/qmk_userspace`, `handwired_arcpedals_mk2_christrotter_left.uf2` and `_right.uf2`) are build products; don't edit or commit them.
- The ARM toolchain isn't on `PATH`; it's in `~/Library/Application Support/qmk/bin` (e.g. `arm-none-eabi-size` on `.build/handwired_arcpedals_mk2_christrotter_left.elf` in the repo root).
- A clean compile doesn't show that hardware behaviour works. Say what needs checking on the pedals, and whether it can be tested by flashing only one half: if so, which one (e.g. the half with USB); if not, why both are needed (see Split).

## Where code goes

| What | Where |
|---|---|
| pins, peripherals, hardware limits | keyboard `config.h` |
| ChibiOS peripherals | `halconf.h`, `mcuconf.h` |
| matrix, layout, split and RGB matrix setup, LED order | `keyboard.json` |
| hardware behaviour anyone's keymap would need | `arcpedals_mk2.c`, in `_kb` hooks |
| preferences: colours, brightness, timeouts, feature tuning | keymap `config.h` |
| personal behaviour, layers, LEDs, raw HID | `keymaps/christrotter/`, in `_user` hooks |
| build features and source lists | the matching level's `rules.mk` |

- Anything configurable is a named `#define` in the right `config.h`, with a short comment giving its units and effect. No magic numbers in `.c` files. Values that are purely internal to one file can stay there.
- A keymap overriding a keyboard default needs `#undef` first. Check both `config.h` files before changing a value, since the keymap's wins.
- Keyboard code must not depend on keymap code (it does today: issue 6), and `_kb` hooks must call their `_user` counterpart where QMK expects it.
- Guard optional features with their `*_ENABLE` define (`APP_PROFILE_ENABLE`, `RAW_ENABLE`, `RGB_MATRIX_LEDMAPS_ENABLED`, `POINTING_DEVICE_ENABLE`).

## Scope

- One subsystem per `.c` file: raw HID (`hid_functionality.c`), app profiles (`app_profile.c`), LEDs (`rgb_ledmaps.c`), pointing (`pointing.c`). `pointing.c` is `#include`d by `keymap.c`, so they share one translation unit; the rest are compiled separately through the keymap's `rules.mk`.
- Keep symbol visibility small: `static` functions and variables, function-local statics where possible, `const` tables. Expose only what another file needs, through a header.
- Before defining a `_user` or `_kb` hook, grep for it. `keyboard_post_init_user` and `housekeeping_task_user` are in `keymap.c` and only call each subsystem's `*_post_init` and `*_task`, so disabling one feature doesn't drop another's.
- Change layers with `pedal_layer_move()` (`keymap.c`), never `layer_move()`: it keeps `_APP` as the host left it. While the pedals follow the keyboard (`hid_functionality.c`, 1.4.0) its `_LAYER_STATE` sets the layers, so a local change lasts only until the next one (2 s at most).
- The layers are the mk22's (`layers-on-pedals.md`): `keymaps/christrotter/layers.h` and `layers.c` are generated by the mk22's `gen-layers.py` from its `layers.json`'s pedal parts, which is where a pedal's keys and leds are edited. Don't edit the generated files. From 1.5.0 a layer block from the host (`layer_block.c`, in eeprom) is asked before them, so what runs may not be the compiled layers: `claude-tools/pedal-layers.swift info` says.
- Keep diffs to what was asked. No drive-by refactors or reformatting; log other problems in `issues.md` and mention them instead of fixing them. Don't work through that list unless asked. If the requested change fixes an entry, move its row to `issues-fixed.md`.

## Fixing issues

Before changing code for an issue, tell the user:

- **Hypothesis:** what is wrong, the mechanism, and what symptom it causes on the pedals. If there's no observed symptom, say so: being out of spec or unlike QMK's default isn't a symptom.
- **Data:** what supports it (code, a measurement, something the user saw) and where it came from. Mark anything inferred or not rechecked. An `issues.md` entry is a lead, not evidence. For a claim that something is missing (a check, guard, throttle or init), read the functions it calls, down into QMK core, before believing it.
- **Why it's like this now:** check `git log -S`, the other pedal builds and the docs for why the current value or code was chosen. If nothing explains it, say that.
- **Test:** what to check on the pedals, and what result would show the hypothesis is wrong.

If the change affects hardware behaviour (SPI, serial, pins, timing, power) and there's no symptom or the data is thin, stop there and ask before editing. For simple cleanup and docs issues, a sentence or two is enough.

- Change one thing at a time, so a board test has one explanation.
- When an issue is fixed, move its row from `issues.md` to `issues-fixed.md` with the date or commit. Don't move a hardware or behaviour issue until the user confirms it on the pedals. A clean compile isn't confirmation.
- If a change fails on the pedals, undo it and report what was observed separately from what's guessed. Don't try another value without a new hypothesis.
- When a change is rejected, with the user's agreement add it to `wont-do.md` with its issue ID, then remove its row from `issues.md`.

## Performance

Everything in the main loop blocks the matrix scan, so per-scan paths (`housekeeping_task_*`, `matrix_scan_*`, the pointing task) throttle work with timers or pass counters and return early when nothing changed. `rgb_matrix_indicators_advanced_user` runs every RGB frame, so keep per-LED work cheap. There's no scan-rate display on the pedals, so performance claims here are estimates; say so.

## Split

- The same code runs on both halves, and either half can be the master. Consider both roles and both sides for every change: `is_keyboard_master()` (has USB) and `is_keyboard_left()` (handedness, from EEPROM) are different questions.
- Handedness is `EE_HANDS`: each half's firmware is built with `PEDAL_HAND=left|right` (the keymap's `rules.mk`), which writes it to EEPROM at boot. So the two halves' `.uf2`s differ, and flashing the wrong one swaps the feet.
- `process_record_*` and raw HID (host state, app profiles) exist only on the master. To show that state on the slave, sync it with an RPC. The layer state is already synced (`SPLIT_LAYER_STATE_ENABLE`).
- New RPCs go in `SPLIT_TRANSACTION_IDS_USER` (keymap `config.h`). Prefer adding a field to an existing sync struct. Payloads must fit the 32-byte RPC buffer.
- Sync on change plus a slow periodic resend, not every scan. RPC handlers on the slave run mid-transaction: copy the data and return.
- Changing a synced struct, an RPC ID or the serial settings means flashing both halves.

## Hardware

- Handwired: no PCB design files. Pins are in `config.h` and `keyboard.json`; `readme.md`'s "Parts information" lists the boards. Don't guess pins or wiring; ask.
- Serial is half-duplex on `GP1` through PIO1 (PIO0 dropped packets). Keep that and other hardware workaround comments unless asked.

## Conventions

- Match the surrounding code's style. Comments are lowercase, and explain why rather than what.
- When behaviour or config described in `readme.md` changes, update it in the same change.
- The working branch is `arcboard-series`, on a fork. The working tree often has uncommitted tuning; don't revert or commit it. Don't commit or push unless asked.
