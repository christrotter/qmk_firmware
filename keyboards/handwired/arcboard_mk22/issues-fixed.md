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
