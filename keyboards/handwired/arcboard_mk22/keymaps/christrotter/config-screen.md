# config screen

`UI_CONFIG` (on `_MGMT`, C position) swaps both displays to the config screen. `UI_CONFIG` again goes back to the normal layout, and so does `_MGMT` going off (any other layer key, or `TG(_MGMT)`); other keys do what they normally do and leave the screen up. The master syncs the toggle to the slave, and **each half shows its own state**: its own settings, flash chip and scan rate. The exception is `SYNCFAILS`, which only the master counts and syncs over.

Drawn by `draw_config` (fixed lines, read once on entering the screen) and `config_live_task` (live lines, redrawn when they change) in `ui.c`. Keep this page in step with them.

## Navigating

The right dpad on `_MGMT` (`UI_CFG_UP`/`DOWN`/`LEFT`/`RIGHT`) drives the screen; outside it the four keys do nothing.

- **up/down** move an inverted highlight over the lines between the title and the version, stopping at the top and bottom. There are more lines than the eight rows between the title and the version, so the middle scrolls: only once the highlight would leave it, and then by one line. The screen opens at the top, on `HAPTIC`. The master syncs the highlight and the scroll, so both halves show the same rows.
- **left/right** step the highlighted line's setting, on the lines that have one; on the others they do nothing.
  - `R BALL`, `L BALL`, `DRAGSCRL`: the CPI, by the sensor's increment (100 on the PMW3360), from 100 to 12000, stopping at the ends. It takes effect straight away, no restart: the master sets its own trackball and QMK's split CPI sync sets the other's. Saved to both halves' EEPROM (the kb block, `arcboard_mk22.c`).
  - `SPARKLE`: the palette, round in either direction, saved to both halves' EEPROM like `UI_PALETTE`. The fins follow straight away; the line shows the palette once it's saved.

## Layout

Eleven lines and eight rows, so the middle scrolls (below).

```
SPI EEPROM RIGHT          title: where the settings live, and which half
HAPTIC  SHARP_CLICK_100
R BALL   500              live; left/right change it
L BALL   100              live; left/right change it
DRAGSCRL 100              live; left/right change it
SPARKLE  <palette>        live; left/right change it
EE 1400 L12 B0 R0 V0      (only with STORAGE_EEPROM)
FLASH    ok 46ms          live
FILES    2b 28K 252ms     live
SYNCFAILS 0               live
SCANS    3500             live
APPSENSE on <app>         live
v4.6.0+<hash>             version and git hash
```

## Lines

| line | shows | healthy | when it isn't |
|---|---|---|---|
| title | `SPI EEPROM LEFT`/`RIGHT` with settings on the SPI flash (`STORAGE_EEPROM`, on since 4.0.0), `EEPROM LEFT`/`RIGHT` with them in the MCU's flash | the half you expect | a wrong side means the handedness pin reads wrong |
| `HAPTIC` | the saved haptic effect, by name without `DRV2605L_EFFECT_` | the effect in the keymap `config.h` | `off`: haptics off in the saved settings. `mode N`: a saved effect that isn't the configured one (number in `haptics.md`'s table) |
| `R BALL` | the right trackball's CPI as a mouse (`PMW33XX_CPI` until changed here) | what you set | a value you didn't set: the saved one is lost, or `EE_CLR` put the `config.h` default back |
| `L BALL` | the left trackball's CPI, always scroll (`LEFT_SCROLL_CPI` until changed) | what you set | as `R BALL` |
| `DRAGSCRL` | the right trackball's CPI while `DRG_TOG` is on (`DRAGSCROLL_CPI` until changed) | what you set | as `R BALL` |
| `SPARKLE` | the saved sparkle palette, redrawn when it changes | the one you picked | `?`: a saved number past the end of the palette list |
| `EE` | issue 35's diagnostic (since 4.3.1, to come out once it's solved): `EE <keymap> L<entries> B<erases> R<reads> V<writes>`, below | `1400`, `L` about 7 or more, the rest `0` | see below |
| `FLASH` | this half's SPI flash self-test, a few seconds after boot (`storage.c`) | `ok <ms>`: a 4 KB erase took that long (45-46 ms when it was first checked) | `testing` until it runs. `id <hex>`: wrong or no chip. `stuck busy`, `erase slow`, `not blank`, `write slow`, `verify bad`: the step that failed |
| `FILES` | LittleFS on the flash (`storage_fs.c`): `<boots>b <used>K <write ms>` (boots counted on this chip, space used, the last test-file write) | the boot count goes up by one per replug | `mounting` or `testing` briefly after boot. `<step> <error>`: the step that failed (`mount`, `boots`, `write`, `read`, `check`) and LittleFS's error, e.g. `-5` I/O, `-84` corrupt, `-28` no space |
| `SYNCFAILS` | failed host syncs, counted on the master, cleared after 3 good syncs in a row (RAM only) | `0` | a sync didn't finish; `keyboard-files.md` has the sync design |
| `SCANS` | this half's matrix scans per second | about what `performance.md`'s measurements table shows (~3,500 on the master with the slave connected, 2026-12-01) | lower while something blocks the main loop. This is the only measured scan rate, and only you can read it |
| `APPSENSE` | `on <app>` while qmk-hid-host's heartbeat arrives, with the app profile's label (`-` without one), else `off` | `on` with the front app | `off`: qmk-hid-host isn't running or isn't talking to this keyboard |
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
