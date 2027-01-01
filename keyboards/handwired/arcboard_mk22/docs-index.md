# Docs index

What each doc covers, when to read it and what to keep in step with it. Moved out of `CLAUDE.md` on 2026-12-24 to keep that file short; add a new doc here, and to the table in `CLAUDE.md` if there's work it must be read before.

## Docs

- `factory-layers.md`: how the layers are kept as data, what `gen-layers.py` generates and what else depends on the format.
- `building.md`: the build checks, the build archive, the toolchain, and the rules for saved settings and `EE_CLR`.
- `readme.md`: how each subsystem works and why. Search it for the subsystem you're about to change. "Old notes" onward is historical.
- `performance.md`: scan-rate analysis, what's been tried, and open suggestions. Read it before performance work. Its settings can lag the code; `config.h` wins.
- `issues.md`: running tally of open issues, ranked by priority (P1 first). Its header explains the format and the priorities; mention any open P1 when starting work here.
- `issues-fixed.md`: fixed issues, moved out of `issues.md`.
- `wont-do.md`: changes we've decided against, and why. Read it before proposing or starting a fix or tuning change. Its header explains the format.
- `improvements.md`: running list of the current feature set, and features tried and removed, across this repo and `~/git/qmk-hid-host`, plus the WLED features that need the keyboard or the host. Ideas for every mk22 repo are in `~/git/arc-host/improvements.md`. Its header explains the format. Keep it current in the same change as the work:
  - a feature added, changed or removed (here, in qmk-hid-host, or a WLED feature that spans repos) updates its entry
  - an idea the user mentions, or one you suggest that they don't reject, goes under Ideas in arc-host's list right away, even mid-task and even if half-formed, so it isn't lost
  - check Ideas before proposing a feature, and move an idea from there to the feature set here when it's done
- `release.md`: firmware versions (semver, in `VERSION`) and what counts as major, minor or patch here. A change that alters the firmware bumps `VERSION` with `claude-tools/bump-version.sh` and adds its release entry, in the same change; docs and tooling changes don't.
- `app-profiles.md`: before 6.0.0, app layers (`profiles.json`, `_PROFILE`). The pedals took `_PROFILE` until their 2.0.0. Read it for why `_APP` is where it is.
- `keyboard-files.md`: design and phased plan for keyboard files: LittleFS on the SPI flash, host files backed up to the board and pulled on another Mac, the fin progress bar, and settings storage. Read it before touching the SPI flash, EEPROM storage or file sync.
- `configuring-the-keyboard.md`: the user's guide to how the keyboard is configured (the factory layers, the keyboard's layer file, app profiles, home base and away), its failure cases and recovery, against stock QMK and VIA. Keep it in step when layer storage, bootmagic or recovery changes; its Status table says what's built.
- `layer-files.md`: how every layer, `_APP` too, is kept, sent and looked up since 6.0.0: cells, the files on the SPI flash, `_LAYERS`, the link to the other half. Read it before touching layer lookups, layer storage, `_LAYERS`, `_APP` or the storage hooks.
- `layers-overlay.md`: before 6.0.0, `layers.bin`. Its tables of cell kinds and values still hold.
- `layers-on-keyboard.md`: before 6.0.0, `layers.json` on the keyboard, and `live-layer-edits.md`: edits sent before the files. The template compiled into the image, `layers-factory.json` and `layer-names.json` are still as it says.
- `../arcpedals_mk2/layers-on-pedals.md`: how the foot pedals have this keyboard's layers (pedals 2.0.0): the same packets, three shared files, `_LAYER_STATE` (`0x14`) and the pedals' layer keys (`_LAYER` `0x10`/`0x11`). Read it before changing the layer enum, `layer_store.c`, `layers_slots.c`, `layers_split.c`, the pedals' part of `gen-layers.py` or the layer state packets.
- `combos-tap-dances-macros.md`: design for combos, tap dances and macros made in the menu-bar app and kept in the layers overlay's files, without flashing. Read it before touching combos, tap dances, `QK_MACRO` or `layers.bin`'s format.
- `build-and-flash.md`: design for the menu-bar app's Build & Flash tab: the cases it handles (casual update, QMK update, an accidental or broken flash), the `_FIRMWARE` HID type, and flashing both halves without `QK_BOOT`. Read it before touching flashing, `build.sh` or the bootloader path.
- `multiple-boards.md`: design and phases for more than one mk22 (or set of pedals) plugged into one Mac: the USB serial (the chip id), the board id across both halves, the active board picked in Settings, per-board host state. Read it before touching device selection, the host's per-keyboard files or `fw_sync`.
- `bootloader.md`: design for the Build & Flash tab's Bootloader sub-tab: tinyuf2 built from `~/git/tinyuf2` and written with a firmware build through the ROM DFU bootloader, one half at a time, with a wipe that can keep the settings and files. Read it before touching tinyuf2, DFU or the factory wipe.
- `ident.md`: design of `_IDENT` (`0x12`), the reply on connect giving a device's firmware version and each host feature's version (the keyboard and the pedals alike), and how the host uses it. Read it before adding or changing a HID feature the host uses: its feature table and rules are kept in step.
- `meeting-controls.md`: design and phases for the meeting mute and camera keys (`meeting.c`), toggled through qmk-hid-host's `qmk-meeting` helper in Zoom, Teams, Slack and Meet. Read it before touching `_MEETING` or the helper.
- `input-test.md`: design and phases for the self-test (`selftest.c`, built 5.44.0) and input test (`input_test.c`, `input_map.c`, built 5.46.0), both on the config screen's `DIAG` tab: a check at boot and on demand of what can answer back (trackball, haptic driver, SPI flash, split link, stuck keys), then a map on each half's screen lighting each key, encoder direction and ball direction as it's used, with input to the Mac off; it also starts by itself after a factory wipe. Read it before touching `pre_process_record_user`'s gate, the per-ball hook, `DIAG`'s lines or the boot sequence.
- `led-animations.md`: design, decisions, open questions and releases for animated leds (board, layer and key presets, the layer's fin and WLED, encoders, demo mode), and the led positions in `keyboard.json` (R0, written by qmk-hid-host's `tools/led-positions.py` from its device definition: don't edit them by hand). Read it before touching `rgb_ledmaps.c`'s drawing, `keyboard.json`'s rgb matrix layout or the encoders' leds.
- `menu-bar-app-redesign.md`: the menu-bar app's redesign (8-bit looks, the board view of the keyboard and pedals in App Profiles, palette sync with the keyboard): decisions, what's built, how the theme works and what's next. Read it before touching `~/git/qmk-hid-host/macos`'s look, the board view or `_PALETTE`.
- `keymaps/christrotter/songs.md`: read before touching piezo songs, and check songs with `song_tool.py`.
- `keymaps/christrotter/haptics.md`: the haptic settings worth tuning; keep it in step with the keymap `config.h`'s haptic block.
- `keymaps/christrotter/config-screen.md`: every line on the config screen, what it should read and what it means when it doesn't; keep it in step with `draw_config` and `config_live_task` in `ui.c`.
- `keymaps/christrotter/sleep-mode.md`: the sleep lighting patterns and settings, and which QMK effects work on this board; keep it in step with the keymap `config.h`'s sleep block, `sleep_leds.c`, `sleep_fade.c` (shared with the pedals) and `rgb_matrix_user.inc`.

- `stuck.h`: what the `stuck:` lines in the log are, from the main loop's watcher (`stuck.c`, 6.13.0, issue 49).

## Scripts and skills

- `claude-tools/`: helper scripts for Claude, one job per script; its `README.md` lists them. Check there before writing a one-off, and put new reusable ones there rather than in `build.sh`.
- Claude skills (slash commands such as `/idea`) go in `~/.claude/skills/`, one folder per skill with its scripts, never in a repo's `.claude/skills/`: a project skill loads only in sessions started in that repo, and the mk22 setup spans several repos. A skill calls its own scripts by absolute path under `~/.claude/skills/` (the user, 2026-12-22; a skills repo of their own is planned).
- `tools/`: the pipeline's tools, scripts that `build.sh` or the menu-bar app run (building tinyuf2, cutting a firmware `.bin`); its `README.md` lists them. Anything the app or the build depends on goes here, never in `claude-tools/`, which is only for Claude's helpers (less token spend, faster and more reliable work). Builds and other outputs are temporary files, never committed: a temporary folder or the gitignored firmware archive (the user, 2026-12-22).
