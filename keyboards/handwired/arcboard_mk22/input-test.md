# Self-test and input test: proving a build is wired right

Two checks for a newly built or repaired board, both on the keyboard itself, both under the config screen's `DIAG` tab:

1. **The self-test** checks everything that can answer back, with no help from the user: the chips on the loom (trackball sensor, haptic driver, SPI flash), the split link, and stuck or shorted keys. It runs at every boot and on demand from `DIAG`, takes a few seconds at most, and shows nothing unless something failed. The qmk console gets the results too, as a backup to the screens.
2. **The input test** covers what only use can prove: every key pressed, every encoder turned both ways, each trackball rolled four ways, drawn as a map on each half's screen, with the keyboard's input to the Mac off until it ends.

A third check, the outputs (leds, screens, piezo, haptic motor), needs eyes and ears and comes later (Phases).

Status: **phase 1 (the self-test) built 2026-12-23, firmware 5.44.0, not yet checked on the board.** Phase 2 planned. Firmware only for phases 1-2. Replaces the first plan of the same day, which put the input test in the menu-bar app: the user agreed (2026-12-23) to put the self-test first and keep both on the keyboard. The board then needs no host to be checked, which matters on a first build, and needs no new `_IDENT` page (its 20 feature bytes are full). The app view is kept as a later phase.

## Why two checks

Each half runs almost everything through one 60-pin FFC loom (`arcboard-mk22-ffc`): matrix rows and columns, encoders, trackball SPI, display, led data, haptic I2C, piezo. A badly seated or damaged FFC usually breaks several things at once. The faults fall into kinds:

| Fault | Found without the user? | By |
|---|---|---|
| a chip missing or miswired: trackball, haptic driver, SPI flash | yes | the self-test, reading each chip's ID (the trackball's at boot only) |
| the split cable | yes | the self-test (link up, both halves on one build) |
| a row shorted to a column, a stuck switch | yes | the self-test, every position open with nothing pressed |
| a broken row or column line, a dead switch or socket, a bad encoder line, a dead ball axis | no: needs use | the input test (encoders: see "Why encoders aren't in the self-test") |
| two rows or two columns shorted together | no: shows only on a press | the input test (one press lights two positions) |
| leds, screen, piezo, haptic motor | no: needs eyes and ears | the output check (later) |

A self-test showing several failures on one half points at that half's loom.

## 1. The self-test

### The checks

As built (`keymaps/christrotter/selftest.c`). Each half checks its own hardware. Each check gives `ok`, `FAIL` with a short reason, `wait` (not known yet), or `--` (not built).

| Check | How | `ok` when | Notes |
|---|---|---|---|
| `BALL` | QMK's pointing init result (`pointing_device_get_status()`); its init (`pmw33xx_init`) ends by checking the sensor's `Product_ID` and `Inverse_Product_ID` | the init succeeded | from boot only. Reading the signature again at runtime was left out: QMK's driver resets its burst-mode flag only on a register write, so a read between burst reads might leave the sensor out of burst mode and the pointer jumping (inferred from the driver, not tried). A replug checks it again |
| `HAPTIC` | the DRV2605L's status register (`0x00`) over I2C, a 10 ms timeout | it answers and the device id (bits 7:5) is 7 | the id from TI's datasheet (3 DRV2605, 4 DRV2604, 6 DRV2604L, 7 DRV2605L); check on the board that a working chip reads 7. Its supply (`HAPTIC_ON`) stays on after boot. Read only, nothing written (issue 24's power-up order stays as it is) |
| `FLASH` | the storage test that already runs at boot (`storage.c`: JEDEC id against `STORAGE_FLASH_JEDEC_ID`, then an erase and write) | its result is ok | no new code: counted in `SELFTEST`, shown on its existing `FLASH` line. Not run again: the file thread owns the chip by then |
| `LINK` | `firmware_other_connected()` and `firmware_match()` (the halves' version and checksum swap), live | link up, both halves on the same build | `wait` for 10 s after boot while the link and the checksums come up; then `FAIL link down` or `FAIL mismatch` |
| `KEYS` | this half's matrix rows, with no key held | every key up for 0.5 s | a run waits for every key on the half to be up for `SELFTEST_QUIET_MS` (500), showing `wait: let go`. A position closed through the whole of `SELFTEST_KEYS_TIMEOUT_MS` (5000) is `FAIL R<row>C<col>` (`+<n>` more): a stuck switch or a row shorted to a column. Row and column are the half's own, in `keyboard.json`'s pin order |

Not checked, because the board can't tell: the display (the ST7789 can only be read back if its read line is wired, not checked in the schematic), the leds (WS2812s give nothing back), the piezo, the LRA itself (the driver answering doesn't prove the motor is connected), the RTC crystal (perhaps later: `RCC_BDCR_LSERDY` says whether the LSE started), and the encoders (below).

### Why encoders aren't in the self-test

The idea was to read each encoder's two lines at rest: a line stuck at the wrong level would read wrong. It doesn't hold up on this board:

- **Two rest states.** `ENCODER_RESOLUTIONS` is 2, so each detent is half a quadrature cycle and an encoder rests alternately at both lines high (`11`) and both low (`00`). Both are normal, so the check could only flag `01` or `10`.
- **A stuck line passes half the time.** A line shorted low reads `00` at one detent, which looks normal; it's caught only at the other detent, so whether the check fails depends on where the knob was left.
- **A broken line isn't caught reliably.** The encoder boards pull A and B up themselves, and the MCU's pull-up is off on purpose (`encoder_quadrature_init_pin`, to keep a closed contact's low below VIL over the long loom). A line broken in the loom floats, and reads whatever it drifts to.
- **False alarms.** A knob resting between detents, or being touched, reads `01` or `10` with nothing wrong.
- A stronger test (switching on the MCU's pull-down for a moment to see whether the board's pull-up wins) is marginal: 10k + 10k against ~40k puts a good line near the input threshold, and a closed contact reads low anyway.

So at best it catches some faults some of the time and can cry wolf. Turning each encoder both ways in the input test catches every one of these for certain, so the encoders are left to that. Look again if an encoder fault turns up that the input test can't show.

### When it runs

- **At boot**, on each half: after the matrix settle and the storage test, from the housekeeping task with a timer, never a blocking wait.
- **On demand**, from `DIAG` (below), on both halves: the master starts it and the slave hears it through the ui sync (a run counter in `ui_state_t`, so the slave starts its own run when the counter changes). A run repeats `HAPTIC` and `KEYS`; `BALL` and `FLASH` are the boot's, and `LINK` is always current.
- The checks run every `SELFTEST_TASK_PASSES` (64) main loop passes, so most passes read no timer.

### When keys are held

Pressing the dpad to start a run from `DIAG` holds a key, and at boot the bootmagic key (`[11, 0]`) or a resting hand may be down. So `KEYS` waits until every position on its half has been open for `SELFTEST_QUIET_MS` (500). Meanwhile it keeps the positions closed in every sample since the run began: any still in that set after `SELFTEST_KEYS_TIMEOUT_MS` (5000) were closed all along, and are reported stuck. A key held through the whole 5 s on purpose reads as stuck too; release it and run again.

### Where it shows

- **`DIAG`**: a line per check on each half's own screen (below).
- **At boot, only on failure**: a red band in place of the normal screen's panel, `SELF-TEST` / `2 FAILED` / `CONFIG > DIAG`, like the FIRMWARE MISMATCH band (behind it and the no-link one), until the config screen is opened or `SELFTEST_BAND_MS` (60000) from the startup passes. Each half shows its own. A clean boot shows nothing.
- **The qmk console** (`qmk console`), the backup: the master prints one line per half when its results are complete, and again when they change (a run, the link going down):
  `selftest: right (usb), run 0: BALL ok, HAPTIC ok, LINK ok, KEYS ok, FLASH ok: all ok`.
  Only the half with USB has a console, so the master fetches the other half's results over firmware.c's sync rpc (`RPC_ID_USER_FW_SYNC`, told apart by its size and a tag, as the layers overlay's live edits are: QMK's 32 split transactions are all taken), every `SELFTEST_POLL_MS` (500) until they're complete for the current run, and again whenever the link comes back. The boot's lines may come before `qmk console` has attached; a run from `DIAG` prints them again.
- Results aren't saved: each boot and each run starts fresh. Nothing in EEPROM changes.

## 2. The input test

### What it tests

Every input the master sees:

| Input | Per half | Both halves | Counts as tested when |
|---|---|---|---|
| keys: 24 + 5 thumbs + 3 paddles + 5 dpad (`LAYOUT`) | 37 | 74 | pressed once |
| encoder directions: 2 top + 1 ring, each way | 6 | 12 | turned at least one detent that way |
| trackball directions: up, down, left, right | 4 | 8 | rolled past `INPUT_TEST_BALL_COUNTS` that way |
| **total** | **47** | **94** | |

Each direction counts on its own: a broken encoder line or a bad sensor axis often shows as one direction working and not the other.

### Starting and ending

- **Starts** from `DIAG`'s `INPUTS` line (below), and by itself on the first boot after a factory wipe (`bootloader.md`; the user, 2026-12-23), since that's a new or rebuilt board. Then both screens say why (`INPUT TEST` / `after a factory wipe` over the map), and the qmk console says so too (`inputtest: started after a factory wipe`), with how to leave it.
- **Ends** when:
  - every input on both halves has registered: `ALL 94 OK` on both screens for `INPUT_TEST_DONE_MS` (5000), then back to the config screen;
  - any one key is held for `INPUT_TEST_EXIT_HOLD_MS` (3000): it still counts as tested. This needs only one working key, so a board with dead keys can still leave;
  - a replug or reset (the test isn't saved).
- Ending clears every mark, so the next run starts dark.
- **The qmk console**, the backup as for the self-test: a line when the test starts (and why), a line for each input as it first registers (`inputtest: left R2C3`, `inputtest: right ring cw`, `inputtest: left ball up`), the count every 10, and a closing line: all 94 ok, or what was left untested when it ended (by name, up to a line's worth, then a count).

### Dropping input

While the test is on, nothing reaches the Mac and nothing on the keyboard acts on input.

- **Keys and encoders:** `pre_process_record_user` (keymap.c) returns false for every record, first thing, before `custom_keycodes_pre_process`. QMK calls it from `action_exec` before tap-hold (`action_tapping_process`) and combos (`pre_process_record_quantum`, in `quantum/action.c` and `quantum/quantum.c`), and encoder map turns go through `action_exec` too (`quantum/encoder.c`). So keycodes, tap/holds, combos, macros, layers, haptics, the piezo's key clicks and `ui_keypress` all stop. Each dropped record is also the test's report: `event.type` and `event.key` give the matrix position, or the encoder and its direction, with no tap-hold delay. Only the master sees records, and it sees both halves' (the slave's rows and encoders come over the split link).
- **Trackballs:** `pointing_device_task_combined_kb` (`arcboard_mk22.c`) sees each ball's report separately, after QMK's rotation and inversion, before `apply_ball`. A new weak keyboard hook `bool kb_ball_report_user(uint8_t ball, report_mouse_t *report)` is called for each ball first. `input_test.c` defines it, notes the motion and returns false while the test is on, and the keyboard then empties that ball's report and `report_for_auto_mouse`: no pointer, no scrolling, no drag-scroll, no auto mouse layer. Keyboard code stays independent of the keymap (the hook's default returns true).
- **Entry and exit:** `clear_keyboard()` on both (no stuck keys, mods or mouse buttons), and the layer state saved at entry and put back at exit, so `_MGMT` (on, to reach the config screen) comes back as it was.
- **Shorts:** two positions going down in the same scan, more than once, mark both `?` on the map: likely a row-to-row or column-to-column short (or two fingers, so not a fail).

### The screens

Each half draws its own half, mirrored for the left as on the board (the left's paddles run outer to inner):

```
 INPUT TEST    keys off
 [][][][][][]              4 x 6 keys
 [][][][][][]
 [][][][][][]
 [][][][][][]
 [ ][ ][ ][ ][ ]           thumbs
 | | |                     paddles
   ^       <(T)>   <(R)>   dpad, top encoders, ring
 < o >       ^
   v       < @ >           trackball, four ways
             v
 41 / 47    hold a key 3s to quit
```

- untested: an outline; held now: filled bright; tested: filled dim green; suspected short: `?`.
- An encoder is two arrows, one each way. The ball is four arrows around it.
- The geometry is a table in the drawing's file, laid out from `LAYOUT`'s rows as the app's `LayerBoardView.swift` does. The final look is decided on the board.
- Drawn whole once on entry (a one-off screen, which `CLAUDE.md`'s display rule allows). After that only a changed cell is redrawn, a few per frame. Back to the normal screen in full on exit.
- The slave's map: the master sends the slave its half's held and tested bits on change, with a resend every 500 ms. That's 47 + 47 bits plus a short flag per position. QMK's 32 split transactions are all taken, so it rides an existing rpc told apart by size and tag, as the self-test's does (firmware.c's sync, or the ui sync; an entry in `build_info.py`'s `RPC_PAYLOADS` either way). With the link down, the slave's screen says `link down: this half can't be tested`, and the master's map still works.

### Settings

In the keymap `config.h`, each with units: `INPUT_TEST_BALL_COUNTS` (counts in one direction before it lights; set on the board so a deliberate roll lights it and a resting hand doesn't), `INPUT_TEST_EXIT_HOLD_MS`, `INPUT_TEST_DONE_MS`, and the `SELFTEST_*` above.

## `DIAG` on the config screen

The self-test's lines come after `EEPROM` (which stays first, for the cracked panel), before the lines there before. `DIAG` now has more than eight rows, so it scrolls, which the config screen already supports (`config-screen.md`):

```
EEPROM   SPI RIGHT
SELFTEST 1 FAIL  >run     right: run again (both halves)
BALL     ok
HAPTIC   FAIL no answer
LINK     ok
KEYS     ok
INPUTS   start        >   right: start the input test (phase 2)
SPARKLE  <palette>
...                       the lines there before
FLASH    ok 46ms          (the existing line, counted in SELFTEST)
```

Each half shows its own results. `SELFTEST` counts this half's checks, `FLASH` included. `config-screen.md` has a row for each line.

## Where it goes

| What | Where |
|---|---|
| the checks, their results, the boot and on-demand runs, the console lines, the rpc for the slave's results | keymap `selftest.c` / `.h`, compiled through `rules.mk` (built) |
| the rpc's hook | firmware.c's `fw_sync_handler`, calling `selftest_rpc` (built) |
| the input test: state, the gate, the ball hook, the slave sync | keymap `input_test.c` / `.h`, compiled through `rules.mk` |
| the per-ball hook | `arcboard_mk22.c`'s `pointing_device_task_combined_kb`, weak `kb_ball_report_user` |
| the gate | `pre_process_record_user` in keymap.c, a call into `input_test.c` |
| the `DIAG` lines, the failure band, the map screen | `ui.c` for the lines and band; the map in its own drawing file if it grows past a screen's worth (decided at build) |
| the run counter for the slave | `ui_state_t` (already in the ui sync; built) |
| settings | keymap `config.h` |

## Cost

- **At boot:** one I2C read and a matrix sample every 64 passes for about half a second: **~0 scans** (estimated).
- **Every pass:** a counter; every 64th pass a timer read and the live checks (LINK, FLASH: a few comparisons): **~0 scans** (estimated). On the master, while the other half's results are outstanding, one split transaction every 500 ms: ~0 scans averaged, a ~1 ms stall each (estimated).
- **Normal use:** a bool check per key record and per pointing task: **~0 scans** (estimated).
- **During the input test:** cell redraws on change, and the slave sync on change. Typing and mousing are off, so the 1,000 scans/s floor doesn't apply. Estimated **-50 to -150 scans while inputs change**, ~0 while idle.

## Release

Minor for each phase: phase 1 is 5.44.0. Nothing saved changes: **no `EE_CLR`**. Both halves must be flashed: the ui sync's struct changes and firmware.c's rpc carries a new payload (phase 1), and phase 2 adds another payload.

## Phases

1. **Self-test**: `selftest.c`, the `DIAG` lines and `SELFTEST` run, the boot failure band, the ui sync run counter, the console lines. **Built 2026-12-23 (5.44.0), not yet checked on the board.**
2. **Input test**: `input_test.c`, the gate, the ball hook, the map, the slave's map over an existing rpc, `DIAG`'s `INPUTS`, the start after a factory wipe, the console lines.
3. **Output check** (later): from `DIAG`, step through each led segment (keys, thumbs, dpads, encoders, fins, wing panel) in white, a screen pattern, a piezo tone and a haptic buzz on each half, the user answering each with a key (yes/no), the input test's gate still on.
4. **In the menu-bar app** (later, if wanted): the self-test results and the input test map in a tab, from a keyboard-to-host packet. Needs `_IDENT` page 2 first: a flag bit (`0x04` in byte 10) saying there's a page 2, and `BA CE 12 02` to ask for it, so older firmware costs no timeout. The foot pedals could join here.

## Testing on the board

Both halves flashed.

- **Self-test, clean:** boot: no band; `DIAG` shows every line `ok`, both halves (`HAPTIC ok` also confirms the DRV2605L's id is 7). Run it again from `DIAG`: both halves show `running`, then `ok`. `qmk console` prints a line for each half after each run.
- **Self-test, faults** (one at a time, unplugged before each change):
  - unplug one half's trackball board, if it has its own connector, or note what the loom allows, and boot: `BALL FAIL init 1` on that half;
  - the same for the haptic board: `HAPTIC FAIL no answer`;
  - hold a key through a `DIAG` run: `KEYS wait`, then `FAIL R?C?` after 5 s;
  - unplug the split cable: `LINK FAIL link down` on both;
  - the band shows at boot with a failure and goes when the config screen opens.
- **Input test:** start it from `DIAG`. Typing, encoders, both balls and the paddles do nothing on the Mac (a text field open, the pointer still, the fins' layer unchanged). Each input lights its mark on its own half's screen. Both reach 47, `ALL 94 OK`, and the keyboard works again. Then start it again and hold a key 3 s: it ends and the keyboard works. Unplug the split cable mid-test: the slave says it can't be tested.
- **Wrong if:** a working chip reads `FAIL` (a working DRV2605L reading `FAIL id <n>` means the id is wrong, not the chip); one unplugged reads `ok`; a key held at boot is reported stuck after being released; the console misses a half; any input reaches the Mac during the test; the keyboard stays dead after the test ends; a ball direction lights with the ball untouched.

## Open questions

- Whether the display's read line is wired, for a display check: `arcboard-stm32-mk2`'s schematic.
- Leaving the input test after a factory wipe: holding any key 3 s, or a replug. Is that enough on a new build, where a half's keys may all be dead (its loom unplugged)? The other half's keys still work, so probably yes.
