# Fixed issues

Issues moved here from `issues.md` once fixed. Entries keep their ID, and their text describes the problem as it was found.

- The status gives the date or commit, and what was done if it isn't obvious.
- Hardware and behaviour fixes only move here after the user confirms them on the board.
- If a problem comes back, add a new entry to `issues.md` that refers to the old ID.

| ID | Found | Type | Where | Issue | Confidence | Status |
|---|---|---|---|---|---|---|
| 2 | 2026-12-01 | bug | `arcboard_mk22.c`, `is_mouse_record_kb` | `default: return false` makes the final `is_mouse_record_user` call unreachable, so a keymap can't add mouse keycodes | confirmed | fixed 2026-12-01: `default` now breaks, so the user hook is reached; mouse layer behaviour checked on the board |
| 5 | 2026-12-01 | cleanup | `ui.c`, `keyboard_post_init_user` | sets the haptic mode, so haptic setup lives in the UI file and is lost if Quantum Painter is disabled | confirmed | fixed 2026-12-01: moved to the keymap's `haptics.c`; `keymap.c` now owns `keyboard_post_init_user` and calls `haptics_post_init` and `ui_post_init` |
| 10 | 2026-12-01 | cleanup | `hid_functionality.c`, `raw_hid_receive` | product ID `0xF002` was hardcoded (mk19's; this board is `0xF022`), while the send functions use `PRODUCT_ID`, so the rebroadcast filter never matched | confirmed | fixed 2026-12-01 |
| 12 | 2026-12-01 | cleanup | several `.c`/`.h` files | missing license headers, so `qmk lint` fails on every build | confirmed | fixed 2026-12-01 |
| 13 | 2026-12-01 | docs | `performance.md` | says `SERIAL_USART_SPEED` is applied at 2,000,000; the working tree has 1,200,000 (uncommitted) | confirmed | fixed 2026-12-01: `performance.md` now records the revert |
| 21 | 2026-12-05 | bug | `hid_functionality.c`, `send_wled_layer` and `wled_mouse_task` | `send_wled_layer` reports layer 1 only while `is_auto_mouse_active()`. Any other layer change while the mouse layer is up but fading (e.g. an appsense app switch) sends the app layer, whose wled preset turns the mouse segment off, and `wled_mouse_task` has already sent its fade so it never turns it back on: wled goes dark while the fin keeps fading. Most likely after `ALT_TAB`/`SFT_ALT_TAB`, which hold Cmd for 1000 ms, so the app switches after the key is released. Not observed | likely | fixed 2026-12-05, checked on the board: `send_wled_layer` leaves out the mouse layer, `wled_mouse_task` alone turns the mouse segment on, off or fading, and wled-pipeline's layer presets leave that segment alone |
| 23 | 2026-12-05 | bug | `arcboard_mk22.h`, layer enum | the app layers (`_VSCODE` etc.) were numbered above `_SYMBOLS`/`_NAV`/`_RECT`, and appsense keeps one on, so holding nav or symbols in an app left the screen label, layer fin and wled on the app layer, and the app layer's keys (e.g. `KC_MULTILNE` on the thumb) won over the held layer's. Observed | confirmed | fixed 2026-12-05, checked on the board: app layers moved just above `_QWERTY`, `_MOUSE` above them; layer colours keyed by layer name; the screen label and layer fin leave out the mouse layer (it has its own fin) |
