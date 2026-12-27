# Self-test and input test: proving a build is wired right

Two checks for a newly built or repaired board, both on the keyboard itself, both under the config screen's `DIAG` tab:

1. **The self-test** checks everything that can answer back, with no help from the user: the chips on the loom (trackball sensor, haptic driver, SPI flash), the split link, and stuck or shorted keys. It runs at every boot and on demand from `DIAG`, takes a few seconds at most, and shows nothing unless something failed. The qmk console gets the results too, as a backup to the screens.
2. **The input test** covers what only use can prove: every key pressed, every encoder turned both ways, each trackball rolled four ways, drawn as a map on each half's screen, with the keyboard's input to the Mac off until it ends.

A third check, the outputs (leds, screens, piezo, haptic motor), needs eyes and ears and comes later (Phases).

Status: **phase 1 (the self-test) built 2026-12-23, firmware 5.44.0, checked on the board 2026-12-24 (both halves flashed, every line `ok`; the fault cases not yet tried). Phase 2 (the input test) built 2026-12-24, firmware 5.46.0, checked on the board the same day (both halves flashed; works); its success sounds, first-boot start and new map in 5.47.0, checked on the board the same day (both halves flashed; works; the first-boot start itself not yet tried).** Firmware only for phases 1-2. Replaces the first plan of the same day, which put the input test in the menu-bar app: the user agreed (2026-12-23) to put the self-test first and keep both on the keyboard. The board then needs no host to be checked, which matters on a first build, and needs no new `_IDENT` page (its 20 feature bytes are full). The app view is kept as a later phase.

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

As built (`keymaps/christrotter/input_test.c`, the map in `input_map.c`, which `ui.c` includes).

### What it tests

Every input the master sees:

| Input | Per half | Both halves | Counts as tested when |
|---|---|---|---|
| keys: 24 + 5 thumbs + 3 paddles + 5 dpad (`LAYOUT`) | 37 | 74 | pressed once |
| encoder directions: 2 top + 1 ring, each way | 6 | 12 | turned at least one detent that way |
| trackball directions: up, down, left, right | 4 | 8 | rolled `INPUT_TEST_BALL_MM` (5) that way, net: counts at the sensor's cpi now, so the scroll ball's low cpi needs no setting of its own |
| **total** | **47** | **94** | |

Each direction counts on its own: a broken encoder line or a bad sensor axis often shows as one direction working and not the other.

### Starting and ending

- **Starts** from `DIAG`'s `INPUTS` line (below), and by itself on the first boot after a factory wipe (`bootloader.md`; the user, 2026-12-23), since that's a new or rebuilt board. It also starts by itself on a board's first boot (the user, 2026-12-24): the master's file system on boot 1, a new or wiped SPI flash, known a few seconds in once it has mounted. Then both screens' titles say why (`AFTER WIPE: INPUT TEST`, `FIRST BOOT: INPUT TEST`), and the qmk console says so too (`inputtest: started after a factory wipe: ...`), with how to leave it.
- **After a wipe that keeps the settings** (the Bootloader run's default), the host writes the settings back and reboots the half on USB a few seconds later (`bootloader.md`). So the wipe boot leaves a marker in CCM RAM (`INPUT_TEST_MARKER_ADDR`, `0x1000FFF4`, beside the wipe's and rom_link.c's words; kept over a reset, not a power cut), and the test starts again on that reboot rather than vanishing. The test's end clears it. Only the master starts the test; the slave follows its map.
- **Ends** when:
  - every input on both halves has registered: `ALL` / `INPUTS OK` on both screens for `INPUT_TEST_DONE_MS` (5000), then back to the config screen (or the normal screen, after a wipe or a first boot);
  - any one key is held for `INPUT_TEST_EXIT_HOLD_MS` (3000): it still counts as tested. This needs only one working key, so a board with dead keys can still leave;
  - a replug or reset (the test isn't saved).
- **Success sounds** (the user, 2026-12-24): when a half's 47 inputs are all in (and the other's aren't), that half shows `THIS HALF` / `INPUTS OK` and plays `INPUT_OK_HALF` (`piezo_songs.h`), an upward trill in A major (C#-D, E-F#, G#-A, settling on A), 559 ms, alone. When both are, `INPUT_OK_ALL`: the same trill at half speed, 1119 ms, as a duet in thirds, the master the melody and the slave the harmony. The master sends the slave the news at once and starts its voice as the send returns; the slave starts its voice as the news lands, so they start together, as the boot chime does. The slave plays its own sounds from its map; the console says `inputtest: left half all ok`.
- Ending clears every mark, so the next run starts dark. Input stays off after the end until every key is up (`let go of keys`), so QMK sees no release of a press it never had.
- **The qmk console**, the backup as for the self-test (the half on USB): a line when the test starts (and why), a line for each input as it first registers, with the count (`inputtest: left key R2C3, 12/94`, `inputtest: right ring cw, 13/94`, `inputtest: left ball up, 14/94`; matrix inputs with their half-local position), a line for a matrix position that isn't a key going down (`... R7C3 went down, which isn't a key: a short?`; for a place where only the other half has a paddle it asks about the left/right switch instead, from 6.1.0), one per suspected short, and a closing line: `all 94 ok`, or `ended at 80/94; untested:` and the first 8 by name, then `+N more`.

### Dropping input

While the test is on, nothing reaches the Mac and nothing on the keyboard acts on input.

- **Keys and encoders:** `pre_process_record_user` (keymap.c) returns false for every record, first thing, before `custom_keycodes_pre_process`. QMK calls it from `action_exec` before tap-hold (`action_tapping_process`) and combos (`pre_process_record_quantum`, in `quantum/action.c` and `quantum/quantum.c`), and encoder map turns go through `action_exec` too (`quantum/encoder.c`). So keycodes, tap/holds, combos, macros, layers, haptics, the piezo's key clicks and `ui_keypress` all stop. Each dropped record is also the test's report: `event.type` and `event.key` give the matrix position, or the encoder and its direction, with no tap-hold delay. Only the master sees records, and it sees both halves' (the slave's rows and encoders come over the split link).
- **Trackballs:** `pointing_device_task_combined_kb` (`arcboard_mk22.c`) sees each ball's report separately, after QMK's rotation and inversion, before `apply_ball`. A weak keyboard hook `bool kb_ball_report_user(kb_ball_t ball, uint16_t cpi, const report_mouse_t *report)` is called for each ball first, with the sensor's cpi now. `pointing.c` defines it (from 6.6.0) and asks `input_test_ball` first, which notes the motion and returns false while the test is on, and the keyboard then empties that ball's report before `apply_ball`, so `report_for_auto_mouse` is empty too: no pointer, no scrolling, no drag-scroll, no auto mouse layer. Keyboard code stays independent of the keymap (the hook's default returns true). A ball rolled during the test doesn't count as activity for the screen timeout (keys and encoders do).
- **Entry and exit:** `clear_keyboard()` at both (no stuck keys, mods or mouse buttons). The layers aren't touched: no record reaches them, so `_MGMT` (on, to reach the config screen) is still on at the end. The first plan saved and restored the layer state; that would have brought back an auto mouse layer that timed out meanwhile.
- **Shorts:** a key going down in the same ms as the key before it, twice for the same pair, marks both orange on the map: likely a row-to-row or column-to-column short (or two fingers, so not a fail). A matrix position with no key going down is reported on the console only.

### The screens

Each half draws its own half, the right as seen from above (inner side to the left), the left its mirror, as the app does. Laid out after the app's device definition (qmk-hid-host `devices/arcboard_mk22.json`) but schematic: the dpad, the ball and the display overlap there, so they're spread out here. As built (the right half, 240 x 280):

```
        INPUT TEST           (AFTER WIPE: / FIRST BOOT: INPUT TEST), centred
 ────────────────────────
  ▢     (  ▢▢▢▢▢▢            dpad, upper wheel (a split thick arc), keys (outer columns lower)
 ▢▢▢    (  ▢▢▢▢▢▢
  ▢     (  ▢▢▢▢▢▢            lower wheel
        (  ▢▢▢▢▢▢
              ▬ ▬ ▬          paddles, 16 px
    ( ▬ )
 ▢  (   ) ▢                  the ball: a circle with a thick arc inside for each way, gaps between, the thumbs round it
    ( ▬ )
   ▢     ▢
       ▢
  ╰────╯ ╰────╯              the ring: two thick arcs under the thumbs, across their width
  hold any key 3s to quit    (link down: other half: no link; at the end: let go of the keys), centred
```

- untested: an outline; down now: filled white; registered: filled green; suspected short: orange.
- An encoder is a thick arc split in two with a gap, one piece each way: each top wheel a `(`, its upper piece clockwise (which way is clockwise on the board isn't checked: the map only needs both to light); the ring under the thumbs, its left piece clockwise (the bottom of a ring turned clockwise moves left). In the left half's mirror the ball's arcs and the ring's pieces keep their meaning (left stays left, clockwise stays left).
- No count on the map (the user, 2026-12-24); the console counts.
- The geometry is a table in `input_map.c`. `claude-tools/render-screen/render.sh input-map` renders it on the Mac, pixel for pixel, with QMK's own painter and the board's fonts: use it when changing the map.
- Drawn whole once on entry (a one-off screen, which `CLAUDE.md`'s display rule allows). After that only a changed cell is redrawn, up to `INPUT_TEST_CELLS_PER_FRAME` (6) a frame. The screen it came from comes back in full on exit, after the usual fade.
- `THIS HALF` / `INPUTS OK` (dim green), `ALL` / `INPUTS OK` (green) and `NO LINK` (red) are bands across the middle; the cells under one are drawn when it goes.
- The slave's map: the master sends the slave its half's view (`input_test_view_t`, 22 bytes: state, reason, total, and the held, registered and suspect bits) on change (at most every 30 ms) and every `INPUT_TEST_SYNC_MS` (500) while the test is on, then once more when it's over. QMK's 32 split transactions are all taken, so it rides firmware.c's sync rpc, told apart by size and tag, as the self-test's does (`build_info.py`'s `RPC_PAYLOADS` lists it). With none for `INPUT_TEST_SLAVE_TIMEOUT_MS` (1500) mid-test, the slave says `NO LINK` / `can't test this half` while the link is down; if the link is up and nothing comes, the master was reset, and the slave leaves the test. The master's map works with the link down, its footer saying `other: no link`.

### Settings

In the keymap `config.h`, each with units: `INPUT_TEST_BALL_MM` (5: mm rolled one way, net, before it lights; set on the board so a deliberate roll lights it and a resting hand doesn't), `INPUT_TEST_EXIT_HOLD_MS` (3000), `INPUT_TEST_DONE_MS` (5000), `INPUT_TEST_SYNC_MS` (500), `INPUT_TEST_SLAVE_TIMEOUT_MS` (1500), `INPUT_TEST_CELLS_PER_FRAME` (6), `INPUT_TEST_MARKER_ADDR`, and the `SELFTEST_*` above. The map's colours (`INPUT_TEST_*_COLOUR`) default in `input_map.c`.

## `DIAG` on the config screen

The self-test's lines come after `EEPROM` (which stays first, for the cracked panel), before the lines there before. `DIAG` now has more than eight rows, so it scrolls, which the config screen already supports (`config-screen.md`):

```
EEPROM   SPI RIGHT
SELFTEST 1 FAIL  >run     right: run again (both halves)
BALL     ok
HAPTIC   FAIL no answer
LINK     ok
KEYS     ok
INPUTS   not run  >run    right: start the input test; then the last result (all ok, or 80/94)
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
| the input test: state, the gate, the ball hook, the slave sync, the console lines, the post-wipe start | keymap `input_test.c` / `.h`, compiled through `rules.mk` (built) |
| the per-ball hook | `arcboard_mk22.c`'s `pointing_device_task_combined_kb`, weak `kb_ball_report_user` (built) |
| the gate | `pre_process_record_user` in keymap.c, a call into `input_test.c` (built) |
| the slave's map rpc's hook | firmware.c's `fw_sync_handler`, calling `input_test_rpc` (built) |
| the `DIAG` lines, the failure band, the map screen | `ui.c` for the lines, the band and the screen; the map in `input_map.c`, `#include`d by `ui.c` (built) |
| the run counter for the slave | `ui_state_t` (already in the ui sync; built) |
| settings | keymap `config.h` |

## Cost

- **At boot:** one I2C read and a matrix sample every 64 passes for about half a second: **~0 scans** (estimated).
- **Every pass:** a counter; every 64th pass a timer read and the live checks (LINK, FLASH: a few comparisons): **~0 scans** (estimated). On the master, while the other half's results are outstanding, one split transaction every 500 ms: ~0 scans averaged, a ~1 ms stall each (estimated).
- **Normal use:** a bool check per key record and per pointing task: **~0 scans** (estimated).
- **Normal use, the input test's part:** a state check per record and per ball report, a branch per pass: **~0 scans** (estimated).
- **During the input test:** a timer read per pass, cell redraws on change (a filled arrow is a line per pixel row, so up to ~100 small SPI writes a frame at 6 cells), and the slave sync on change. Typing and mousing are off, so the 1,000 scans/s floor doesn't apply. Estimated **-50 to -150 scans while inputs change**, ~0 while idle.

## Release

Minor for each phase: phase 1 is 5.44.0, phase 2 5.46.0. Nothing saved changes: **no `EE_CLR`**. Both halves must be flashed: the ui sync's struct changes and firmware.c's rpc carries a new payload (phase 1), and phase 2 adds another payload.

## Phases

1. **Self-test**: `selftest.c`, the `DIAG` lines and `SELFTEST` run, the boot failure band, the ui sync run counter, the console lines. **Built 2026-12-23 (5.44.0), checked on the board 2026-12-24 (all ok; the fault cases not yet tried).**
2. **Input test**: `input_test.c`, the gate, the ball hook, the map, the slave's map over an existing rpc, `DIAG`'s `INPUTS`, the start after a factory wipe, the console lines. **Built 2026-12-24 (5.46.0), checked on the board the same day.**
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
- **Input test** (checked on the board 2026-12-24: works): start it from `DIAG` (`INPUTS`, right), with `qmk console` open. Typing, encoders, both balls and the paddles do nothing on the Mac (a text field open, the pointer still, the fins' layer unchanged). Each input lights its mark on its own half's screen, white while held, then green, and the console prints it with the count. Every key on its own half's map in the right place (the left mirrored), each wheel's two arcs and the ring's two, each ball's four arcs. One half done: `THIS HALF` / `INPUTS OK` and the short trill on that half. All 94: `ALL` / `INPUTS OK` and the long trill on both halves together, then back to the config screen and the keyboard works; `INPUTS` reads `all ok`. Then start it again and hold a key 3 s: it ends (the console lists what was untested), the keyboard works once the key is let go, and no stray key or layer change reaches the Mac. Unplug the split cable mid-test: the slave says `NO LINK`, the master's footer `other: no link`; plug it back: the slave's map comes back.
- **After a wipe:** a factory wipe from the Bootloader sub-tab (on the bench board, never the active one): the test starts by itself with `AFTER WIPE: TEST INPUTS`, and again after the settings reboot if the run kept them. Holding a key 3 s ends it; a reset afterwards doesn't start it again.
- **Tuning:** `INPUT_TEST_BALL_MM`: a hand resting on a ball shouldn't light anything; a deliberate roll should.
- **Wrong if (input test):** a key lights another position, or its mirror; a direction lights with the ball untouched; anything reaches the Mac; the keyboard stays dead after the end; the slave stays on its map after the master is replugged.
- **Wrong if:** a working chip reads `FAIL` (a working DRV2605L reading `FAIL id <n>` means the id is wrong, not the chip); one unplugged reads `ok`; a key held at boot is reported stuck after being released; the console misses a half; any input reaches the Mac during the test; the keyboard stays dead after the test ends; a ball direction lights with the ball untouched.

## Open questions

- Whether the display's read line is wired, for a display check: `arcboard-stm32-mk2`'s schematic.
- Leaving the input test after a factory wipe: holding any key 3 s, or a replug. Is that enough on a new build, where a half's keys may all be dead (its loom unplugged)? The other half's keys still work, so probably yes.
