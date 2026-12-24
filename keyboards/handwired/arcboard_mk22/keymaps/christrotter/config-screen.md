# config screen

`UI_CONFIG` (on `_MGMT`, C position) swaps both displays to the config screen. `UI_CONFIG` again goes back to the normal layout, and so does `_MGMT` going off (any other layer key, or `TG(_MGMT)`); other keys do what they normally do and leave the screen up. The master syncs the toggle to the slave, and **each half shows its own state**: its own settings, flash chip and scan rate. The exceptions are `SYNCFAILS`, which only the master counts and syncs over, and the settings the dpad changes (haptic effects, CPIs, palette), which the slave takes from the master and saves to its own EEPROM.

Drawn by `draw_config` (fixed lines, read once on entering the screen), `config_draw_tabs` (the tab strip) and `config_live_task` (live lines, redrawn when they change; the rows, when the tab or scroll changes) in `ui.c`. Keep this page in step with them.

## Navigating

The right dpad on `_MGMT` (`UI_CFG_UP`/`DOWN`/`LEFT`/`RIGHT`) drives the screen; outside it the four keys do nothing.

- The top row is a strip of tabs: `GENERAL`, `HAPTIC`, `MOUSE`, `DIAG` (a tab whose feature isn't built isn't there). The current tab is inverted while the highlight is on the strip, and underlined while it's on one of the tab's lines. If the strip ever gets wider than the screen, it scrolls just enough to show the current tab whole. The screen opens on `GENERAL`, with the strip highlighted.
- **up/down** move an inverted highlight from the strip down the tab's lines, stopping at the strip and the tab's last line. A tab with more than the eight rows between the strip and the version scrolls: only once the highlight would leave it, and then by one line. `DIAG` does since 5.44.0. The master syncs the tab, the highlight and the scroll, so both halves show the same rows.
- **left/right** on the strip go to the tab on either side, stopping at the ends. On a line they step its setting, on the lines that have one; on the others they do nothing.
  - `HAPTIC` tab: the device's effect, one at a time through the DRV2605L's library (0 `off` to 123), round in either direction. The new effect plays on both halves as it changes (unless haptics are off). It takes effect straight away, and is saved to both halves' EEPROM (the user datablock, `haptics.c`).
  - `R BALL`, `L BALL`, `DRAGSCRL`: the CPI, by the sensor's increment (100 on the PMW3360), from 100 to 12000, stopping at the ends. It takes effect straight away, no restart: the master sets its own trackball and QMK's split CPI sync sets the other's. Saved to both halves' EEPROM (the kb block, `arcboard_mk22.c`).
  - `SPARKLE`: the palette, round in either direction, saved to both halves' EEPROM like `UI_PALETTE`. The fins follow straight away; the line shows the palette once it's saved.

## Layout

```
 GENERAL HAPTIC MOUSE DIAG  the tab strip
--------------------------
(the tab's lines, up to eight rows)
--------------------------
v5.0.0+<hash>             version and git hash
```

`GENERAL` (which board this is; since 5.41.0, `multiple-boards.md`):

```
SERIAL   4C00 4100 1651   this half's usb serial, the chip id's first 6 bytes
         3533 3837 3037   and its last 6
HALF     LEFT  USB        which half, and USB on the one with the cable
HOST     active           live: active, INACTIVE or none
OTHER    RIGHT            live: the other half, or "link down"
SERIAL   2E00 3100 1851   live: its usb serial, swapped over the split link
         3334 3836 3136
```

`DIAG` (`GENERAL`'s lines until 5.41.0; the self-test's since 5.44.0, `input-test.md`):

```
EEPROM   SPI RIGHT        where the settings live, and which half
SELFTEST ok      >run     live: the self-test's summary; right runs it again on both halves
BALL     ok               live, one line per check
HAPTIC   ok
LINK     ok
KEYS     ok
INPUTS   not run  >run    live: the input test's last result; right starts it
SPARKLE  <palette>        live; left/right change it
EE 1400 L12 B0 R0 V0      (only with STORAGE_EEPROM)
FLASH    ok 46ms          live
FILES    2b 28K 252ms     live
SYNCFAILS 0               live
SCANS    3500             live
APPSENSE on <app>         live
GLITCH   L0 F0 M0 S0      live, since boot (issue 44)
LINK GAP 250 ms           live, since boot
```

`HAPTIC` (only with `HAPTIC_ENABLE`):

```
RING   sharp click 100    live; left/right change it
TOP UP sharp click 100    live; left/right change it
TOP LO sharp click 100    live; left/right change it
KEYS   sharp click 100    live; left/right change it
```

`MOUSE` (only with `POINTING_DEVICE_ENABLE`):

```
R BALL   500              live; left/right change it
L BALL   100              live; left/right change it
DRAGSCRL 100              live; left/right change it
```

## Lines

| line | shows | healthy | when it isn't |
|---|---|---|---|
| `SERIAL` | this half's chip id as hex, in memory order: the USB serial QMK sends (`SERIAL_NUMBER_USE_HARDWARE_ID`), which the menu-bar app's Host devices list shows grouped the same way (its trailing zeros dropped). Each half shows its own; the host sees the one with the cable | the serial the app lists for the board you mean | it doesn't match any in the app: you're looking at the other half (check `HALF`), or the host has another board open |
| `HALF` | `LEFT` or `RIGHT` (the handedness pin), and `USB` on the master | the half you expect | a wrong side means the handedness pin reads wrong |
| `HOST` | `active` while qmk-hid-host's heartbeat arrives; `INACTIVE` while its `_INACTIVE` arrives instead (it sees this board, but another is the active one: Settings' Keyboard row picks it); `none` with neither | `active` on the board you're using | `INACTIVE`: pick this board in the app if you meant to use it. `none`: the host isn't running, or isn't talking to this board |
| `OTHER` | the other half (`LEFT` or `RIGHT`) while the split link is up, from the halves' identity swap (`firmware.c`, every second; up means one arrived in the last 5 s, as FIRMWARE MISMATCH goes by); `link down` without it | the other half | `link down` with both halves plugged in: the link cable, or the other half isn't running |
| other `SERIAL` | the other half's chip id, its USB serial when the cable is in it, which the halves swap over `RPC_ID_USER_FW_SYNC` (told apart from the identity swap by its size): once the link is up, then every 10 s. `asking` for a moment after the link comes up. Blank while the link is down | the serial the app lists when the cable is in that half | `asking` that stays: the other half runs firmware older than 5.41.0 |
| `EEPROM` | `SPI LEFT`/`RIGHT` with settings on the SPI flash (`STORAGE_EEPROM`, on since 4.0.0), `MCU LEFT`/`RIGHT` with them in the MCU's flash. The screen's title until 5.0.0 | the half you expect | a wrong side means the handedness pin reads wrong |
| `SELFTEST` | the self-test's summary for this half (`selftest.c`, since 5.44.0): `running` while a check waits, then `ok` or `<n> FAIL`, counting the four lines below and `FLASH`. It runs at boot; right on this line runs it again on both halves (`>run`). Each half shows its own. The master prints both halves' results on the qmk console too, a line per half (`selftest: right (usb), run 0: BALL ok, ...`) | `ok` | `<n> FAIL`: the lines below say which. A failure at boot also puts a red band in place of the panel (`SELF-TEST` / `<n> FAILED` / `CONFIG > DIAG`) until this screen opens or 60 s pass |
| `BALL` | the trackball sensor: QMK's pointing init result, which checks the PMW3360's signature. From boot (not read again) | `ok` | `FAIL init <n>`: the sensor didn't answer at boot, QMK's `pointing_device_status_t` (1 init failed). The loom or the trackball board's connector; a replug checks it again |
| `HAPTIC` | the DRV2605L: its status register over I2C, which carries the chip's id (7 for a DRV2605L) | `ok` | `FAIL no answer`: nothing on the I2C bus at its address (the loom, the haptic board, its supply). `FAIL id <n>`: something answered that isn't a DRV2605L |
| `LINK` | the split link: the other half there and on the same build (`firmware.c`'s swap), live. `wait` for 10 s after boot while it comes up | `ok` | `FAIL link down`: the split cable, or the other half isn't running. `FAIL mismatch`: flash both halves |
| `KEYS` | this half's keys with nothing held: each run waits for every key to be up for 0.5 s; `wait: let go` until then | `ok` | `FAIL R<row>C<col>`: that position read closed for the whole 5 s, a stuck switch or a row shorted to a column (`+<n>` more). Row and column are this half's own, 0-10 and 0-5, in `keyboard.json`'s pin order (the left half's matrix rows; the right's minus 11) |
| `INPUTS` | the input test (`input_test.c`, since 5.46.0): right on this line starts it, taking both screens over with a map of each half and turning input to the Mac off until it ends (every input registered, or any key held 3 s). Then the last result: `not run`, `all ok`, or how far it got of 94. Each half shows the same count | `not run`, or `all ok` after a test | `<n>/94`: the test ended with inputs untested; the qmk console's closing line names them |
| `SPARKLE` | the saved sparkle palette, redrawn when it changes | the one you picked | `?`: a saved number past the end of the palette list |
| `EE` | issue 35's diagnostic (since 4.3.1, to come out once it's solved): `EE <keymap> L<entries> B<erases> R<reads> V<writes>`, below | `1400`, `L` about 7 or more, the rest `0` | see below |
| `FLASH` | this half's SPI flash self-test, a few seconds after boot (`storage.c`) | `ok <ms>`: a 4 KB erase took that long (45-46 ms when it was first checked) | `testing` until it runs. `id <hex>`: wrong or no chip. `stuck busy`, `erase slow`, `not blank`, `write slow`, `verify bad`: the step that failed |
| `FILES` | LittleFS on the flash (`storage_fs.c`): `<boots>b <used>K <write ms>` (boots counted on this chip, space used, the last test-file write) | the boot count goes up by one per replug | `mounting` or `testing` briefly after boot. `<step> <error>`: the step that failed (`mount`, `boots`, `write`, `read`, `check`) and LittleFS's error, e.g. `-5` I/O, `-84` corrupt, `-28` no space |
| `SYNCFAILS` | failed host syncs, counted on the master, cleared after 3 good syncs in a row (RAM only) | `0` | a sync didn't finish; `keyboard-files.md` has the sync design |
| `SCANS` | this half's matrix scans per second | about what `performance.md`'s measurements table shows (~3,500 on the master with the slave connected, 2026-12-01) | lower while something blocks the main loop. This is the only measured scan rate, and only you can read it |
| `GLITCH` | since 5.45.0, for issue 44 (the slave's screen flickering for a moment): how many times since boot the normal screen's panel was swapped out, counted when it happens on the normal screen. `L` the no-connection panel (no state from the other half for `UI_NO_LINK_TIMEOUT_MS`, 2 s), `F` the flash run's stripes from a live panel, `M` the FIRMWARE MISMATCH band, `S` the self-test band. Each puts the panel back by blanking and redrawing it, so one that lasts a single frame is a flash. RAM only | `L0 F0 M0` (`L` goes up once per unplug of the other half, `S` once per failed boot self-test) | `L` going up with both halves plugged in: the other half went quiet for over 2 s; `LINK GAP` says how long. `F` or `M` going up with no flash running and the halves on one build: a wrong value in the synced state |
| `LINK GAP` | since 5.45.0: the longest wait since boot between answers from the other half, in ms. On the slave the master's ui state arriving, on the master a send to it succeeding. RAM only, and an unplug counts as one long gap | about `250 ms` (the master resends every 250 ms), a little more on a busy master | near or past `2000 ms` with the halves plugged in all along: the master stalled or its sends failed for that long, which is what shows the no-connection panel. A flash of the other half from this one also counts: the master's main loop is blocked for the whole flash, so its `LINK GAP` reaches about `75000 ms` (seen 2026-12-24) and stays there until the next boot. Unplug and replug (or reset) to start counting again |
| `APPSENSE` | `on <app>` while qmk-hid-host's heartbeat arrives, with the app profile's label (`-` without one), else `off` (also while the board is inactive: `HOST` says so) | `on` with the front app | `off`: qmk-hid-host isn't running or isn't talking to this keyboard |
| `RING`, `TOP UP`, `TOP LO`, `KEYS` | the effect each plays: the ring encoder's steps, the upper and lower top encoders' steps (both halves' encoders share a setting), and every key and combo. Names are shortened to fit; `haptic_names.h` says how, and `haptics.md` has the effects by number. `HAPTIC_*_EFFECT` in the keymap `config.h` until changed here | what you set | `off`: that device doesn't buzz. a value you didn't set: the saved one is lost, or `EE_CLR` put the `config.h` default back |
| `R BALL` | the right trackball's CPI as a mouse (`PMW33XX_CPI` until changed here) | what you set | a value you didn't set: the saved one is lost, or `EE_CLR` put the `config.h` default back |
| `L BALL` | the left trackball's CPI, always scroll (`LEFT_SCROLL_CPI` until changed) | what you set | as `R BALL` |
| `DRAGSCRL` | the right trackball's CPI while `DRG_TOG` is on (`DRAGSCROLL_CPI` until changed) | what you set | as `R BALL` |
| version | `v<semver>+<first 6 of the git hash>` of the firmware on this half | the same on both halves | different halves on different builds |

### The `EE` line

Settings on the SPI flash are kept as a log of small writes, which QMK's wear leveling reads back at boot (`storage_eeprom.c`, issue 35). The counters cover this half since its last boot, in RAM, and stop at 255.

| field | meaning | look for |
|---|---|---|
| `EE <hex>` | QMK's keymap settings (`keymap_config`) in use. `1400` after a reset: oneshot and autocorrect on | `0000`: oneshot is off, so `OSL` taps do nothing (issue 35) |
| `L` | log entries read back at boot. A reset writes about 7 (estimated), and each setting changed since adds one | 1 or 2: the read-back stopped early. Right after `EE_CLR` it's low anyway, so read it after a normal replug |
| `B` | erases during that boot read: QMK found a garbled entry and kept only what it had read before it | anything but `0` |
| `R` | reads that gave up after every retry | anything but `0` |
| `V` | writes that read back different from what was sent: the chip ignored or garbled a write | anything but `0` |

If oneshot breaks, note this line on the half with USB **before** pressing `EE_CLR`, which resets the settings and these counters both.
