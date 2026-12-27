# Scan rate / CPU performance review

Review of the keyboard and `christrotter` keymap code for main-loop (scan rate) cost, with all functionality kept as-is. Done 2026-11-29.

Figures are estimates from reading the code, not measurements. The `SCANS` label on the display (`DEBUG_MATRIX_SCAN_RATE`) is the way to check them.

## Reporting a change

- Give every performance improvement, proposed or applied, an estimated change in master scans/s (e.g. `+250 scans`), worked out from the latest measured rate in `performance.md`. If it only helps in some states or only shortens stalls, say so (e.g. `+25 scans while APPSENSE pulses`, `~0 scans, latency only`). Put it in the `Est. scans` column when adding the item there.
- Say whether a performance claim is measured or estimated. Measured means the on-screen `SCANS` label, or since 5.23.0 the scan telemetry on the host (`./pipeline.sh scans` and `savetest` in qmk-hid-host).

## Summary

- Most of each scan was two fixed waits in QMK core, not keymap logic:
  - the matrix settle delay after every column
  - the master polling the slave over the split link
- The display and RGB code mostly cause short stalls (scan gaps) rather than lowering the average.
- Ranked suggestions are below, with status. Items 1-3b and the display SPI divisor are applied. Item 4 (2 Mbaud) was applied, then reverted.

## Where a master scan went (before changes)

| Cost | Per scan | Why |
|---|---|---|
| Matrix settle delay | ~180 µs | ROW2COL, so 6 output columns × `MATRIX_IO_DELAY` (30 µs default, `quantum/matrix_common.c`). On ChibiOS/Cortex-M4 `wait_us` is a busy-wait (`chSysPolledDelayX`), not a sleep |
| Split polling | ~120 µs | the master makes 3 serial round-trips every scan, ~40 µs each: slave matrix checksum, encoder checksum, and trackball checksum (`pointing_handlers_master`, since `POINTING_DEVICE_COMBINED` is set; `POINTING_DEVICE_TASK_THROTTLE_MS` doesn't throttle this poll) (`quantum/split_common/transactions.c`). Each byte is 12 bits on the wire (8 data + parity + start + 2 stop), so 10 µs/byte at 1.2 Mbaud |
| Everything else | tens of µs | matrix read, debounce, encoders, housekeeping, RGB chunk, timers |

Roughly 300 µs per scan, about 3,000 scans/s. (This model first counted 2 round-trips, ~80 µs; with the trackball's it's nearer 340 µs. Later sections refer to it as the ~300 µs model.)

Also worth knowing: every `timer_read32()` on ChibiOS does a 64-bit division (`__aeabi_uldivmod`, confirmed in the disassembly), and there are dozens of timer reads per loop between core and keymap. That's a core cost; the keymap can only avoid adding more.

## Measurements

Fill in from the `SCANS` label, or, from 5.23.0, from the scan telemetry: the master sends the host its scans and where the main loop's time went once a second (`telemetry.c`, `cpu_stats.c`: the file thread's, idle and other threads' time from chibios's switch hook, the longest pass, flash pages and erases, host file packets and copy rpcs), and qmk-hid-host's `./pipeline.sh scans [M]` prints each dip in the last M minutes with the host's log lines around it. Measured that way, a claim can say so.

| Build | Master scans/s | Slave scans/s | Notes |
|---|---|---|---|
| before (1.2 Mbaud, 30 µs delay on every column, `-Os`) | | | |
| after items 1-4 + SPI divisor 2 | | | |
| 2026-12-01, slave connected (tree has 1.2 Mbaud) | ~3,500 | | ~286 µs/scan |
| 2026-12-01, slave unplugged 10 s (tree has 1.2 Mbaud) | ~11,000 | n/a | ~91 µs/scan, steady |
| 2026-12-09, 3.3.0 (LittleFS thread), idle | ~100 below usual | | as reported; baseline and screen not yet pinned down, so not yet confirmed as a regression |
| 2026-12-09, 3.3.0, config screen's 10 s test-file rewrite | 300-400 below usual | | the file thread writing and reading back 8 KB flat out, with `STORAGE_FS_PAGE_GAP_MS` 2; the ~0 estimate was wrong |

The gap between the last two rows is **~195 µs/scan, about 68% of a connected master scan** (calculated from the two `SCANS` readings). It's the total saved with no slave, so treat it as an upper bound on the split link's cost: the no-connection panel also replaces the normal panel's drawing while unplugged, and that part isn't separated out. Both readings are from one session, and the flashed baud wasn't checked.

## Suggestions and status

`Est. scans` is the estimated change in master scans/s; `Actual gain` is what was seen on the board. To convert a saving:

- time per scan: `1,000,000 / (286 - µs saved) - 3,500`, so 1 µs is about +12 scans
- share of loop time: about +35 scans per 1%

Both start from the measured ~3,500 scans/s (286 µs). Estimates for items 1-5a were back-filled on 2026-12-01, after their actual gains were known; they're worked from the cost figures here, not fitted to the results. Item 1 uses the original ~300 µs model, the rest use 3,500. Gains aren't additive.

| # | Change | Where | Est. gain | Est. scans | Actual gain | Status |
|---|---|---|---|---|---|---|
| 1 | settle delay only after columns with a key down | `arcboard_mk22.c` | ~180 µs/scan idle (~2× scan rate), both halves | +5,000 idle (see item 1) | +1200 |**applied** |
| 2 | `OPT = 2` (`-O2`) | `rules.mk` (keyboard level) | speeds all compute parts; not the busy-waits | ~+60 (rough guess: 10% of ~50 µs compute) | +100 | **applied** |
| 3a | `FORCED_SYNC_THROTTLE_MS 500` | `config.h` | ~1% avg, removes a ~1 ms burst every 100 ms | ~+30 | +50 | **applied** |
| 3b | matrix mirroring off (`sync_matrix_state` / `sync.matrix_state`) | `keyboard.json` | small | ~+10 (rough guess) | +30 | **applied** |
| 3c | `indicators` sync off | `keyboard.json` | small | ~+5 to +10 (rough guess) | n/a | open |
| 4 | `SERIAL_USART_SPEED` 1.2M → 2M | `config.h` | ~25 µs/scan | ~+340 | +500 | **reverted** to 1,200,000: slave-side instability, see `wont-do.md` |
| 5a | `DISPLAY_SPI_DIVISOR` 4 → 2 (21 → 42 MHz) | `config.h` | halves every draw | ~+5 idle; ~+100 while APPSENSE pulses | +25 | **applied** |
| 5b | APPSENSE pulse: don't send the text area twice | `keymaps/christrotter/ui.c` | ~25% of each pulse redraw | ~+25 while APPSENSE pulses, otherwise 0 | n/a | open |
| 5c | sparkle: spread cells across loop passes | `keymaps/christrotter/ui.c` | max stall 2-3 ms → ~0.4 ms (latency, not average) | ~0 (latency only) | n/a | open |
| 5d | `QUANTUM_PAINTER_PIXDATA_BUFFER_SIZE 4096` | keymap `config.h` | minor | ~+1 while APPSENSE pulses, otherwise ~0 | n/a | open |
| 6 | RGB indicators: convert colours once, cache on layer change | `keymaps/christrotter/rgb_ledmaps.c` | ~0.5% | ~+10, at most +18 (likely less: the calls are at most ~60, not ~130) | n/a | open |
| 7 | Flush only this half's LEDs (133, not 266) | override not yet found | ~0.9%; ~150 µs off the RGB flush stall | ~+33 | n/a | open |
| 8a | find the ~100 idle drop seen after 3.3.0 (LittleFS thread) | `storage_fs.c`, or code layout | ~8 µs/scan if real | up to +100 | n/a | open, parked: negligible |
| 8b | `STORAGE_FS_PAGE_GAP_MS` 2 → 10 | keyboard `config.h` | fewer page writes per second while the file thread writes | ~+200 while writing, otherwise 0 | n/a | open |



### 1. Settle delay only after columns with a key down (applied)

QMK passes `key_pressed` to `matrix_output_unselect_delay()` (`quantum/matrix.c`). A column with nothing pressed never pulled a row low, so the rows have nothing to recover from. The full 30 µs is kept exactly where it's needed.

```c
void matrix_output_unselect_delay(uint8_t line, bool key_pressed) {
    if (key_pressed) {
        wait_us(30);
    }
}
```

- The ~300 µs model gives +5,000 scans, but the board gave +1,200, so that model was too low. Working back from ~3,500 and the recorded gains, the real starting point was probably ~2,100 scans/s (~476 µs), where 180 µs is ~+1,275. Inferred, not measured.
- Saves ~180 µs/scan when idle, ~150 µs while one key is held.
- Don't lower `MATRIX_IO_DELAY` globally instead: `keyboards/kinesis/kint41` found 5 µs caused ghost presses on long wires, and these looms are long.

### 2. `-O2` (applied)

- Test build: `.text` grew from 100,304 to 113,476 bytes (+13 KB), well within the F407's flash.
- Speeds Quantum Painter font/pixel conversion, RGB, split transaction bookkeeping and `timer_read32`'s maths.
- Doesn't help the busy-waits or SPI/serial transfer time.

### 3. Fewer split syncs

- **3a, forced resyncs (applied).** Every `FORCED_SYNC_THROTTLE_MS` (default 100) the master resends about 10 state blocks, even when unchanged: matrix, layers, mods, RGB config, WPM, activity, etc. Real changes are always sent immediately; the resend only repairs a lost packet. At 500 ms, recovery after a dropped packet is a little slower, and nothing else changes.
- **3b, matrix mirroring (applied).** The master sent its matrix to the slave on every master-side key change. Only reactive RGB effects use it, and only `SOLID_COLOR` is compiled in.
- **3c, indicators (open).** `split.transport.sync.indicators` syncs host LED state (caps lock etc.), and nothing in the keymap reads it. Set it to `false` in `keyboard.json`.

### 4. Faster split link (reverted to 1,200,000)

- USART1 runs off the 84 MHz APB2 clock. 2,000,000 (BRR 42) and 2,625,000 (BRR 32) are both exact divisors; the max with 16× oversampling is 5,250,000.
- At 2 Mbaud a byte takes 6 µs instead of 10 µs. This also speeds the three periodic RPCs (piezo poll, kb_config, UI sync).
- 2 Mbaud was tried and gained about +500 scans/s, but caused slave-side instability: flickering RGB, shift/cmd indicators flickering on, and random commands firing. See `wont-do.md` before raising the speed.

### 5. Display

Quantum Painter's SPI writes block the main loop, so draw time is scan time lost.

- **5a, SPI divisor 2 (applied).** SPI1 is on APB2 (84 MHz), so the display bus goes from 21 MHz to 42 MHz, the F4's SPI maximum.
  - An APPSENSE pulse step drops from ~7 ms to ~3.5 ms.
  - A full-screen fill drops from ~50 ms to ~25 ms.
  - Watch for corrupted pixels; if they appear, go back to 4.
- **5b, APPSENSE pulse (open).** For the first `UI_APPSENSE_PULSE_TIMEOUT_MS` (5 s) without qmk-hid-host's heartbeat (after that the cell is solid red and costs nothing), `labels_task` (on the master only; the slave leaves the cell blank) redraws the 150×36 APPSENSE cell about 8 times/s through `filled_cell`.
  - `filled_cell` fills the whole cell, then draws "APPSENSE" over it with an opaque background, so the text box (~2.3k px) is sent twice.
  - Before 5a that was ~5% of loop time and a ~7 ms scan gap per step.
  - Fix: fill only the bands above, below, left and right of the text box (`qp_textwidth()` + `font->line_height`), then draw the text. Same look, ~25% less data.
- **5c, sparkle (open).** `panel_sparkle` paints `SPARKLE_MIN + wpm / SPARKLE_WPM_DIV` cells (up to 24), plus the settling glints, in one go every 33 ms frame.
  - Each 8×8 cell is its own `qp_rect`: SPI start/stop, three viewport commands, then 128 bytes of pixels. That's roughly 60-100 µs per cell at 21 MHz.
  - Fast typing therefore stalls scanning for 2-3 ms per frame, exactly when latency matters.
  - Fix: queue the frame's cells and paint at most ~4 per `housekeeping_task_user` pass. The average stays the same, every cell still lands within the frame, and the worst-case stall drops to ~0.4 ms.
- **5d, pixdata buffer (open).** `QUANTUM_PAINTER_PIXDATA_BUFFER_SIZE` defaults to 1024. At 4096 (+3 KB RAM), large fills go out in fewer, bigger DMA transfers. Minor; mostly helps the one-off full-screen draws and the APPSENSE cell.

### 6. RGB indicators (open)

`rgb_matrix_indicators_user` runs once per RGB frame (`RGB_MATRIX_LED_FLUSH_LIMIT`, 16 ms). Each run does at most about 60 `hsv_to_rgb()` calls on its half, fewer when keys are uncoloured: an LED whose colour is hue 0 + sat 0 (white, or transparent all the way down) returns before converting.

- The wing panel converts once per part, the logo and its surround (2), since 5.28.0 (`set_panel`, which also walks the layer stack once per part a frame for `panelLeds`); it was 20, one per logo LED. Estimated ~+0 scans (RGB frames are off the scan path's critical work), not measured.
- 29 key/thumb + 4 dpad LEDs walk the layer stack (`layer_stack_color`) every frame, but only change when `layer_state` does: cache their `rgb_t`s and rebuild on layer change.
- The ring and both encoders convert once per range (3), and the fins once per fin (4).
- The fins must stay per-frame (oneshot / auto-mouse fades).

The cached path has to keep the hue 0 + sat 0 skip: see issue 3 in `wont-do.md`.

Optional: `RGB_MATRIX_LED_FLUSH_LIMIT 33` (30 Hz) would halve the RGB work (~+40 scans, estimated from ~300 µs flush + ~80 µs indicators per frame; less if item 7 is done). The only animation is the fin fades, so it would barely be visible, but it is a small visual change.

### 7. WS2812 flush length (open)

`WS2812_LED_COUNT` is 266 (`RGB_MATRIX_LED_COUNT`, both halves), but each half only drives its own 133. `ws2812_flush` has no dirty check, so every RGB frame it encodes all 266 LEDs (~6,400 halfword writes) in one blocking burst.

- Estimated, not measured: ~300 µs per flush, so 133 would save ~150 µs per 16 ms frame (~0.9%, ~33 scans/s at ~3,500). The bigger gain is halving that stall.
- The buffer sizes and the circular DMA length also come from that count, so RAM use and the time per chain refresh should halve too.
- Not checked: how to do it from this folder. `drivers/led/ws2812.h` is core and defines the count without a guard; a custom driver here is one possibility.

### 8. File thread (open)

Measured 2026-12-09 on 3.3.0 (`SCANS`, by the user): ~100 lower idle, 300-400 lower during the config screen's 10 s test-file rewrite. On 3.4.0, a 2.5 KB `keyboard-files.swift put` (0.4 s, stop-and-wait over raw HID) took `SCANS` to ~3,100 while it ran: about the same dip.

- **8a, idle drop (parked).** Nothing in 3.3.0's idle path explains ~8 µs/scan: the thread wakes 20 times/s (~0.1 ms/s, under 1 scan, estimated) and `storage_task` returns at once. Code layout (19 KB of new code moving the main loop's functions) or different conditions fit better; inferred, not measured. The user judged it negligible (2026-12-09). To look again: A/B 3.2.0 against 3.3.0 on the same half and screen, then 3.3.0 with the thread never started.
- **8b, page gap.** While writing, each page costs several SPI start/stop cycles (each sets SPI up again) on a thread above the main loop, the main loop waits for the bus during transfers, and the test also reads 8 KB back each pass. A real sync writes far less (~0.15 s for a 3 KB file). A 10 ms rest per page instead of 2 ms should cut the dip to ~100-150 (estimated), and 8 KB would take ~0.5 s instead of ~0.25 s. The config screen's stress run, which this was measured with, was removed in 4.2.0 (it stalled host syncs, issue 40); measuring this again needs another way to keep the thread writing.

- **8c, the minute check of both halves' files (built 2026-12-27, 6.10.0; issue 50).** Measured in Arc Host's telemetry on 6.9.0: of every ~80 s, 5-6 s at ~1,300-1,350 scans/s, 10 s at ~2,550 and 3 s at ~2,000, against ~3,100. Now one checksum per half, kept until a file changes. Estimated: +~1,750, +~550 and +~1,100 in those seconds, about +250 on average, and nothing left of the check. Not yet measured on a board.

## Checked, not worth changing

The scans figure is the estimated ceiling: what removing the cost entirely would gain.

- **Trackball read:** `pmw33xx_read_burst` costs ~60 µs every `POINTING_DEVICE_TASK_THROTTLE_MS` (10 ms), about 0.6%. ~+20 scans.
- **Encoder filter:** `encoder_driver_task` reads 6 pins plus a timer per encoder each scan. Cheap. ~+25 scans at most (rough guess: 2 µs).
- **Periodic split RPCs:** piezo poll (250 ms), kb_config (500 ms) and UI sync (250 ms) add up to ~10 RPCs/s, ~0.25% total. Merging them isn't worth the complexity. ~+9 scans.
- **Console / raw HID prints:** these are on layer change only. Console output is buffered, and `usb_endpoint_in_send` short-circuits endpoints that have already timed out (no listener), so there are no repeated stalls. ~0 scans.
- **Audio (`dac_basic`):** the DAC/GPT timers stop when nothing is playing. 0 scans when silent.
- **Backlight pin:** `housekeeping_task_user` writes it every loop. Trivial. ~+1 scan.

## Found along the way (not performance)

- **The panel's white LEDs are never set.** `HSV_WHITE` is `0, 0, 255`, and both `set_rgb_range` and `set_rgb_from_layer_stack` treat h = 0, s = 0 as "off" and skip it. So the wing panel's non-logo LEDs, and any white ledmap entries, show the base `SOLID_COLOR` effect and ignore `PANEL_BRIGHTNESS`. Accepted; see issue 3 in `wont-do.md`.
- **The trackball SPI clock is out of spec.** `PMW33XX_SPI_DIVISOR 16` puts it at 84 MHz / 16 = 5.25 MHz; the PMW3360's datasheet maximum is 2 MHz (QMK's default `PMW33XX_CLOCK_SPEED`). It works today, but it's the first suspect if the shared SPI bus (display + sensor) gets flaky. Lowering it to 64 stopped the trackball working; see `wont-do.md`.
