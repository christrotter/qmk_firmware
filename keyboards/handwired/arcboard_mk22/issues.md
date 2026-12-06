# Known issues

A running tally of problems noticed while working on this board. Listing one isn't a request to fix it.

- Add an entry when you notice a problem outside the current task. Check the code first, including the functions it calls, and look for an existing entry in all three files.
- IDs are never reused: a new one is one more than the highest in this file, `issues-fixed.md` and `wont-do.md`. Reference symbols rather than line numbers, since lines move.
- Type: `bug`, `perf`, `hardware`, `cleanup` or `docs`.
- Confidence: `confirmed` (seen directly in the code), `likely` (reasoned from the code, not tested), or `reported` (from this repo's docs, not rechecked).
- Status is `open`; only open issues stay here. When one is fixed, move its row to `issues-fixed.md` with the date or commit (hardware and behaviour fixes need a board check first). When one is `wontfix`, add an entry with its ID to `wont-do.md` with the user's agreement, then delete its row here.
- Performance ideas that are only optimisations stay in `performance.md`.

| ID | Found | Type | Where | Issue | Confidence | Status |
|---|---|---|---|---|---|---|
| 6 | 2026-12-01 | cleanup | `ui.c`, `user_config_t` and `eeconfig_init_user` | the keymap's EEPROM block is owned by the UI file, so any other feature's saved settings would have to go through it | confirmed | open |
| 7 | 2026-12-01 | cleanup | `hid_functionality.c` | layer switching, AppSense state and raw HID transport share a file (a comment there already suggests splitting it) | confirmed | open |
| 8 | 2026-12-01 | cleanup | `arcboard_mk22.c`, `keymap.c` | tunables hardcoded outside `config.h`: 500 ms kb sync, 30 µs settle delay, alt-tab timeouts (1000 and 50 ms) | confirmed | open |
| 9 | 2026-12-01 | cleanup | `arcboard_mk22.c`, `ENCODER_FILTER_MS` | default is defined in the `.c` file rather than `config.h` | confirmed | open |
| 11 | 2026-12-01 | cleanup | `arcboard_mk22.h` | `keyboard_post_init_transport_sync`, `housekeeping_task_transport_sync`, `matrix_init_sub_kb` and `matrix_scan_sub_kb` are declared but not defined in this folder | confirmed | open |
| 14 | 2026-12-01 | docs | `readme.md`, display section | lists wpm graph and blank panel modes; `ui_panel_mode` only has sparkle and bongocat | confirmed | open |
| 15 | 2026-12-01 | docs | `readme.md`, ledmaps section | refers to `get_color_from_layer_stack`; the function is `layer_stack_color` | confirmed | open |
| 16 | 2026-12-01 | docs | `readme.md`, display section | says a full-screen fill is ~50 ms; `performance.md` estimates ~25 ms since `DISPLAY_SPI_DIVISOR` became 2 | reported (`performance.md`) | open |
| 17 | 2026-12-01 | docs | `performance.md`, split polling row | says ~80 µs from 2 round-trips per scan; `pointing_handlers_master` adds a third (trackball checksum), since `POINTING_DEVICE_COMBINED` is set and `POINTING_DEVICE_TASK_THROTTLE_MS` doesn't throttle that poll | confirmed (round-trip count, from the code) | open |
| 18 | 2026-12-01 | docs | `performance.md`, item 6 | says ~130 `hsv_to_rgb` calls per frame, 60 of them for the panel; the 40 white panel LEDs and every uncoloured key/dpad LED return before converting, so the panel makes 20 and the total is well under 130 | confirmed (from the code) | open |
| 19 | 2026-12-01 | docs | `performance.md`, item 5b | says the APPSENSE cell is 150×44; `ROW_C_H` is 36, so the cell is 36 px high | confirmed (height, from the code) | open |
| 20 | 2026-12-01 | cleanup | keymap `rules.mk`, display assets | the `graphics/*.qff.c`/`*.qgf.c` `SRC` lines aren't guarded by `QUANTUM_PAINTER_ENABLE`, so building with QP disabled fails (`qp.h: No such file`) | confirmed (built with `-e QUANTUM_PAINTER_ENABLE=no`) | open |
| 22 | 2026-12-05 | bug | `hid_functionality.c`, `wled_mouse_task` | sends the mouse segment's state only when it changes. If WLED or the host restarts while the mouse is lit or fading, WLED boots with the segment off (wled-pipeline's `boot` preset) and stays off until the next change, while the fin stays lit. The layer half has the same gap until the next layer change. Not observed | likely | open |
| 25 | 2026-12-05 | bug | `keymap.c`, `SUP_ALT_TAB` (left paddle) | super alt-tab on the left paddle stopped working, broke several builds before the issue 24 work started, so none of that is the cause. Not investigated; commit `c94eb491ff` (layer renumbering, same day) is one suspect | reported | open |
| 26 | 2026-12-05 | hardware | mainboard (`arcboard-stm32-mk2`), R4/R7, U15 | the I2C pull-ups (R4/R7) go to the always-on +3V3 while the DRV2605L sits on switched `HAPTIC_3V3`, so with `HAPTIC_ON` off the chip is half-powered through SDA/SCL and doesn't reset (cause of issue 24; worked around in firmware with `HAPTIC_POWER_OFF_MS`). next revision: move R4/R7 to `HAPTIC_3V3` (J6 then loses its pull-ups while haptics are off), or drop U15 and run the DRV2605L from +3V3 with EN/standby. keep the firmware workaround either way. confirm first by measuring `HAPTIC_3V3` at C4 with the switch off and SDA/SCL high | likely (from register behaviour, not measured) | open |
| 27 | 2026-12-05 | hardware | mainboard (`arcboard-stm32-mk2`), U9, U7/U18, U4 | same pattern as issue 26, worth checking on the next layout: signals held high into a chip whose supply is switched off. LCD (`LCD_3V3`, U9) while the MCU drives SPI/CS/DC; RGB (`+5V` via U7) while U18, on always-on +5V, drives the LED data line; amp (`AMP_3V3`, U4) while the DAC drives its inputs. no symptoms seen | likely (from the netlist) | open |
