# Known issues

A running tally of problems noticed while working on this board. Listing one isn't a request to fix it.

- Add an entry when you notice a problem outside the current task. Check the code first, including the functions it calls, and look for an existing entry.
- IDs are never reused. Reference symbols rather than line numbers, since lines move.
- Type: `bug`, `perf`, `hardware`, `cleanup` or `docs`.
- Confidence: `confirmed` (seen directly in the code), `likely` (reasoned from the code, not tested), or `reported` (from this repo's docs, not rechecked).
- Status: `open`, `fixed` (add the date or commit; hardware and behaviour fixes need a board check first) or `wontfix` (add the reason, and an entry in `wont-do.md` if it was tried or needs explaining). Keep closed entries.
- Performance ideas that are only optimisations stay in `performance.md`.

| ID | Found | Type | Where | Issue | Confidence | Status |
|---|---|---|---|---|---|---|
| 1 | 2026-12-01 | perf | `arcboard_mk22.c`, `housekeeping_task_kb` | `last_sync` only updates on a successful RPC and there's no `is_transport_connected()` check, so with the other half missing it retries on every loop after 500 ms. `ui_sync_task` already avoids both | likely | wontfix: `transaction_rpc_exec` already checks the link. Measured 2026-12-01: ~11,000 `SCANS`, steady, with the slave unplugged for 10 s. See `wont-do.md` |
| 2 | 2026-12-01 | bug | `arcboard_mk22.c`, `is_mouse_record_kb` | `default: return false` makes the final `is_mouse_record_user` call unreachable, so a keymap can't add mouse keycodes | confirmed | open |
| 3 | 2026-12-01 | bug | `rgb_ledmaps.c`, `set_rgb_range` and `set_rgb_from_layer_stack` | hue 0 + sat 0 is treated as off, which also skips white, so white LEDs show the base effect and ignore their brightness setting (`PANEL_BRIGHTNESS` etc.) | confirmed | open |
| 4 | 2026-12-01 | hardware | `config.h`, `PMW33XX_SPI_DIVISOR` | 16 gives a 5.25 MHz SPI clock; the PMW3360's maximum is 2 MHz | reported (`performance.md`) | wontfix: the trackball stopped working at 64, see `wont-do.md` |
| 5 | 2026-12-01 | cleanup | `ui.c`, `keyboard_post_init_user` | sets the haptic mode, so haptic setup lives in the UI file and is lost if Quantum Painter is disabled | confirmed | open |
| 6 | 2026-12-01 | cleanup | `ui.c`, `user_config_t` and `eeconfig_init_user` | the keymap's EEPROM block is owned by the UI file, so any other feature's saved settings would have to go through it | confirmed | open |
| 7 | 2026-12-01 | cleanup | `hid_functionality.c` | layer switching, AppSense state and raw HID transport share a file (a comment there already suggests splitting it) | confirmed | open |
| 8 | 2026-12-01 | cleanup | `arcboard_mk22.c`, `keymap.c` | tunables hardcoded outside `config.h`: 500 ms kb sync, 30 µs settle delay, alt-tab timeouts (1000 and 50 ms) | confirmed | open |
| 9 | 2026-12-01 | cleanup | `arcboard_mk22.c`, `ENCODER_FILTER_MS` | default is defined in the `.c` file rather than `config.h` | confirmed | open |
| 10 | 2026-12-01 | cleanup | `hid_functionality.c`, `raw_hid_receive` | product ID `0xF002` was hardcoded (mk19's; this board is `0xF022`), while the send functions use `PRODUCT_ID`, so the rebroadcast filter never matched | confirmed | fixed 2026-12-01 |
| 11 | 2026-12-01 | cleanup | `arcboard_mk22.h` | `keyboard_post_init_transport_sync`, `housekeeping_task_transport_sync`, `matrix_init_sub_kb` and `matrix_scan_sub_kb` are declared but not defined in this folder | confirmed | open |
| 12 | 2026-12-01 | cleanup | several `.c`/`.h` files | missing license headers, so `qmk lint` fails on every build | confirmed | fixed 2026-12-01 |
| 13 | 2026-12-01 | docs | `performance.md` | says `SERIAL_USART_SPEED` is applied at 2,000,000; the working tree has 1,200,000 (uncommitted) | confirmed | fixed 2026-12-01: `performance.md` now records the revert |
| 14 | 2026-12-01 | docs | `readme.md`, display section | lists wpm graph and blank panel modes; `ui_panel_mode` only has sparkle and bongocat | confirmed | open |
| 15 | 2026-12-01 | docs | `readme.md`, ledmaps section | refers to `get_color_from_layer_stack`; the function is `layer_stack_color` | confirmed | open |
| 16 | 2026-12-01 | docs | `readme.md`, display section | says a full-screen fill is ~50 ms; `performance.md` estimates ~25 ms since `DISPLAY_SPI_DIVISOR` became 2 | reported (`performance.md`) | open |
| 17 | 2026-12-01 | docs | `performance.md`, split polling row | says ~80 µs from 2 round-trips per scan; `pointing_handlers_master` adds a third (trackball checksum), since `POINTING_DEVICE_COMBINED` is set and `POINTING_DEVICE_TASK_THROTTLE_MS` doesn't throttle that poll | confirmed (round-trip count, from the code) | open |
