# Known issues

A running tally of open problems noticed while working on the pedals, most important first. Listing one isn't a request to fix it.

## Priority

Every row has a priority, and the table is always sorted by it: P1 first, then by ID within a priority. A new row goes in its place, not at the end. Re-rank a row (and move it) whenever its evidence changes: a symptom seen for the first time, a recurrence, a fix built and waiting for a board check.

| Priority | Meaning | What to do |
|---|---|---|
| P1 | seen, and breaks something used every day (the pedals, layers, app profiles), loses settings, or could damage the hardware | fix next. Mention every open P1 to the user when starting work here |
| P2 | seen, but with a workaround or rarely hit; or not seen yet, but would break a core path (the split link, settings, raw HID with the host, flashing) or be hard to diagnose when it happens | fix soon. Mention it when working on that subsystem |
| P3 | minor or cosmetic symptom, a fix built and waiting for a board check, or a likely problem with no symptom | fix when working nearby |
| P4 | cleanup or docs with no effect on behaviour | whenever convenient |

Rank on what's known, not what's feared: a row's priority can't rest on a symptom its text doesn't record. When torn between two, pick the higher and say why in the text. The user's ranking overrides Claude's.

## Adding an entry

- Add one when you notice a problem outside the current task. Check the code first, including the functions it calls, and look for an existing entry in all three files.
- IDs are never reused: a new one is one more than the highest in this file, `issues-fixed.md` and `wont-do.md`. They are separate from the other repos' and boards' IDs; write `mk22 #23` for the keyboard's `issues.md` and `host #5` for qmk-hid-host's. Reference symbols rather than line numbers, since lines move.
- The Issue text says what goes wrong and whether it has been seen (when, and in what: the pedals, a log, only the code), and the next step: what would confirm it, or the fix if it's known. Mark anything inferred. New evidence goes into the existing row with its date, not a new row.
- Type: `bug`, `perf`, `hardware`, `cleanup` or `docs`.
- Confidence: `confirmed` (seen directly in the code), `likely` (reasoned from the code, not tested), or `reported` (from this folder's docs, not rechecked).

## Open

| Priority | ID | Found | Type | Where | Issue | Confidence | Status |
|---|---|---|---|---|---|---|---|
| P3 | 2 | 2026-12-11 | bug | `keymap.c`, `raw_hid_receive` (before 1.1.0) | the pedals don't follow the focused app: they switched to `_FUSION` on the host's `_APPSENSE` app IDs, which qmk-hid-host stopped sending when app profiles replaced them (mk22 3.0.0, 2026-12-08), so `_FUSION` was never picked by app again. Seen in the code; the user reported app switching as broken. Fix built in 1.1.0: the pedals read the profile push (`app_profile.c`; readme "App profiles"), and Fusion's profile carries the old layer (host `dist/profiles.json`). Check: with Fusion's pedal slots in the installed `profiles.json`, focus Fusion: the ring goes orange and the left toe holds ⌘; focus Finder: the ring goes green and the toe scrolls down. Try with USB on each foot | confirmed | fix built (1.1.0), waiting for a board check |
| P3 | 3 | 2026-12-11 | bug | `keymap.c`, `raw_hid_receive` (before 1.1.0) | the mk22's `KC_PD_LAYER` does nothing: it sends type `0xBA` (`cycle_pedal_layer`), which the pedals' receive stopped handling when it was rewritten for `hid_msg_t` (02920c5bde, 2026-11-23; the old code read `data[1]`). Seen in the code. Fix built in 1.1.0: `0xBA` calls `pedal_layer_cycle()`. Check: `KC_PD_LAYER` on the mk22 steps the ring green → pink → red → green | confirmed | fix built (1.1.0), waiting for a board check |
| P3 | 4 | 2026-12-11 | bug | `keymap.c`, `toggle_keyboard_rect` (before 1.1.0) | `KC_KB_RECT` sent `_TOGGLE_KB_RECT` (`0xDF`) as the packet's type, but the mk22 reads it as a type id under `_LAYER` (`hid_functionality.c` there, mk22 5.1.2), so the mk22 ignored it. Seen in the code. Fix built in 1.1.0: sent as `_LAYER`, `_TOGGLE_KB_RECT`. Check: on `_MGMT`, the right foot's left pedal turns on the mk22's `_RECT` as a one-shot | confirmed | fix built (1.1.0), waiting for a board check |
| P3 | 5 | 2026-12-11 | bug | `hid_functionality.c`, `send_keyboard_dragscroll`; mk22 `hid_functionality.c`, `raw_hid_receive` | `KC_KB_DRAGSCROLL` (`_MGMT`, left foot left pedal) sends `_DRAGSCROLL`, but the mk22's handler for it is commented out, so it does nothing. Seen in the code. Fix: an mk22 change (its `DRG_TOG` is `kb_set_pointer_dragscroll_enabled`), or drop the key | confirmed | open |
| P3 | 9 | 2026-12-11 | bug | `keyboard.json`, `split.bootmagic` | the right half's bootmagic key was `[0, 0]`, which isn't on the right half's matrix (its row is 1), so holding a pedal while plugging in the right foot probably didn't enter the bootloader. Lint error, not seen on the pedals. Fix built in 1.1.0: `[1, 0]`, the right foot's left pedal, mirroring the left. Check: hold the right foot's left pedal while plugging it in: the `RPI-RP2` drive appears | likely | fix built (1.1.0), waiting for a board check |
| P4 | 6 | 2026-12-11 | cleanup | `arcpedals_mk2.h` | keyboard code depends on the keymap: it includes the keymap's `rgb_ledmaps.h`, declares `process_record_user_rgb_matrix`, and holds the layer enum and the colour macros, which are personal. Move them to `keymap.h` | confirmed | open |
| P4 | 7 | 2026-12-11 | cleanup | `keymap.c`, `keymap.h`, `arcpedals_mk2.h` | dead code: `KC_LAYRST` (`TO(_QWERTY)`, no such layer), `KC_TEST` and the pedals' own `KC_PD_LAYER` (on no layer), the tap dance block (not enabled), and declarations with no definition (`keyboard_post_init_transport_sync`, `housekeeping_task_transport_sync`, `matrix_init_sub_kb`, `matrix_scan_sub_kb`, `rgb_matrix_layers_enable` and `_disable` in `rgb_ledmaps.h`) | confirmed | open |
| P4 | 8 | 2026-12-11 | cleanup | `post_rules.mk`, `rules.mk`, `rgb_ledmaps.c` | `post_rules.mk` adds `-DRGB_MATRIX_ENABLE`, which `keyboard.json` already gives; `rules.mk` opens with "This file intentionally left blank"; `set_rgb_array` loops over a hard-coded 24 rather than its array's size | confirmed | open |
| P4 | 10 | 2026-12-17 | cleanup | `rules.mk` (`POINTING_DEVICE_ENABLE`), `config.h` (PMW3360, SPI, `SPLIT_POINTING_ENABLE`), `pointing.c`, `keyboard.json` (the right half's 24 ring LEDs, `split_count` `[8, 32]`), the ledmaps' ring entries | the retired trackball and its LED ring (marked retired 2026-12-16, readme "Hardware") are still compiled in: the sensor is polled for a ball that isn't fitted, the flicks still pick layers, and the right half still claims 24 LEDs it doesn't have. No symptom seen. Fix: remove them, a firmware change with a `VERSION` bump (the LED count changes what `rgb_matrix` addresses, so check whether it needs `EE_CLR`); the user's ask to keep it as a future task (2026-12-17) | confirmed | open |
