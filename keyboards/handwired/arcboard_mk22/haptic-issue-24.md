# Issue 24: right half's haptics stop after a soft reset

Investigation log, 2026-12-05. **Fixed and confirmed on the board the same day.** The row in `issues.md` is the short version; this file holds the detail: what was seen, what was tried, and what each result ruled out.

## Symptom

- With USB on the **right** half, pressing `EE_CLR` restarts that half in software. Afterwards the right half's DRV2605L doesn't play, so keys on the right half don't buzz.
- Keys on the left half (the slave) still buzz. The master still decides to buzz and sends the effect over the split link.
- Unplugging and replugging USB fixes it.
- The left half as master doesn't break after `EE_CLR`. Looking back, it never did in any test.
- When broken, the right half's DRV2605L MODE register reads `0x03` (PWM/analog input mode) instead of `0x00` (internal trigger). It's already `0x03` straight after boot. I2C reads succeed and STATUS is normal.

## Background: how a key press reaches the motor

- Core's `process_haptic` runs early in `process_record_quantum` on the master, before any `process_record_*` code. It calls the keymap's `get_haptic_enabled_key` (`haptics.c`), which picks the motor:
  - **A key on the master's half:** `drv2605l_pulse()` directly. Three I2C writes: GO=0, sequencer 1 = effect, GO=1. QMK's driver ignores the I2C result of each write.
  - **A key on the slave's half:** sets core's `split_haptic_play`. The slave's `haptic_handlers_slave` (`quantum/split_common/transactions.c`) plays it on every slave scan until the master's next haptic sync clears it.
- `drv2605l_pulse()` only plays if MODE is `0x00` (internal trigger, out of standby).
- Boot order for the haptic chip:
  1. `keyboard_pre_init_kb`: drive `HAPTIC_TRIG_PIN` (D14) low, then switch `HAPTIC_ON` (C8) high to power the chip through the TPS22918 load switch.
  2. `quantum_init`: rebuilds the EEPROM if it's marked invalid. That includes `haptic_reset()`.
  3. `haptic_init` → `drv2605l_init`: MODE=0x07 (auto-calibration), the configuration registers, GO=1 (starts calibration), MODE=0x00, GO=0, sequencer 1 = greeting (cleared), GO=1.
  4. `keyboard_post_init_kb`: MODE=0x40 (standby, which aborts calibration), then MODE=0x00.
  5. The keymap's `haptics_post_init`: re-applies the effect and feedback timing.

## Hardware facts used (from the `arcboard-stm32-mk2` netlist)

- `HAPTIC_3V3` (the DRV2605L's VDD and EN) comes from U15, a TPS22918 load switch.
- `HAPTIC_ON` (C8 → U15 ON) has a 100k pull-down (R16). The switch turns off whenever the MCU isn't driving C8 high, including during a reset.
- U15's QOD pin goes through 1k (R18) to `HAPTIC_3V3`, so the output discharges when the switch is off. `HAPTIC_3V3` has 1 µF (C4).
- **The I2C pull-ups R4 (SDA) and R7 (SCL), 4.7k each, go to the always-on `+3V3`, not to `HAPTIC_3V3`.**
- The only devices on I2C2 (B10/B11) are the DRV2605L and the J6 header.

## Timeline

### 1. First report: "haptics only work reliably on the slave"

- Report: haptics were reliable only on the slave half, whichever half had USB.
- Code reading: the master pulses its own chip once, through I2C writes whose results are ignored. The slave replays the effect on each scan until the master's next sync. So the slave gets more than one try per press.
- Hypotheses: a write that occasionally doesn't take is masked by the slave's retries; or I2C failing only on the master (the F4's I2C is sensitive to interrupt timing, and only the master handles USB).
- Not acted on: the next report changed the picture.

### 2. Report: "it seems to be related to EEPROM"

- Observed: a half that had never run as slave had broken haptics. Running it as slave once made it work afterwards as either role. Clearing the EEPROM broke it again.
- Code reading: the slave saves the master's haptic config to its own EEPROM (`haptic_set_mode` in the slave handler). Before the first sync it also saves a config of all zeros. But every path through `haptic_reset`/`haptic_init` gives the same RAM state: enabled, effect 4, feedback on press.
- **Diagnostic added:** an `HP <live> <saved>` hex line on the config screen (`UI_CONFIG`). It was moved to the top of the page because the left screen is cracked across the bottom half.
- **Result:** `00000009 00000009` on both halves, cleared or not. That's enabled, effect 4, every other field 0.
- **Ruled out:** the haptic EEPROM config.

### 3. Hypotheses A and B

- A: the first boot after an EEPROM clear is what breaks it.
- B: the soft reset (`EE_CLR` → `soft_reset_keyboard`) doesn't properly power-cycle the chip, unlike unplugging or a reflash (seconds in the bootloader).
- Test 1: clear the EEPROM, then unplug and replug without moving USB. **Result: works.** So the EEPROM contents aren't the cause.
- Test 2: reflash. **Result: still works.** In hindsight this only showed a reflash doesn't break a working chip.
- Test 3: bootmagic (cold boot with the EEPROM cleared). Bootmagic only worked on the left half. The right half had no working bootmagic key, because `keyboard.json` didn't set `split.bootmagic`, so the right half checked the left half's row 0, which it can't see at boot. **Result on the left: works.** This seemed to rule out A, but the left half never broke anyway, so it ruled out nothing.
- **Side fix, kept:** right-half bootmagic added as `split.bootmagic.matrix: [11, 0]` (right Space, the first key of the right thumb row). Documented in `readme.md`.

### 4. Attempt 1: hold `HAPTIC_ON` low for 20 ms at boot (reverted)

- Change: in `keyboard_pre_init_kb`, C8 low, `wait_ms(20)`, then high (`HAPTIC_POWER_OFF_MS`).
- Results:
  - `EE_CLR` with USB on each side: broken. Unplug and replug: both working.
  - USB on the right, `EE_CLR` on the master side: broken on that side only.
  - USB on the right, `EE_CLR` pressed on the left key: the left kept working.
- **Result: no improvement. Reverted.**
- Finding from the schematic: the I2C pull-ups are on the always-on `+3V3`, so with only `HAPTIC_ON` low, the chip may be fed through SDA/SCL.

### 5. Attempt 2: also hold SDA/SCL low during the 20 ms (reverted)

- Change: in `keyboard_pre_init_kb`, C8, B10 and B11 all driven low for 20 ms, then B10/B11 released to inputs and C8 high. `i2c_init()` takes the pins back later; core was checked.
- Results:
  - USB on the left, `EE_CLR`: fine. But the left never broke before either.
  - USB on the right, `EE_CLR`: broken.
  - Both halves confirmed on the same build (17:41 on the config screen).
- **Result: no improvement on the right. Reverted.**
- Conclusion: the problem is specific to the right half. "The chip keeps bad state across the reset" is unlikely, since it should have lost power completely here.

### 6. Hypothesis A on the right half

- Test: right-half bootmagic (hold Space while plugging in), then replug. **Result: works.**
- Also observed: while the right half is broken as master, keys on the left still buzz.
- **Ruled out:** first boot after an EEPROM clear. The soft reset on the right half is the trigger.

### 7. Diagnostic: read the chip on the config screen

- Change: the config line shows the DRV2605L's STATUS, MODE and GO registers, read live, and the I2C result.
- Results:
  - Broken: `S E0, M 03, G 00, E 0`
  - After another `EE_CLR`, still broken: `S E0, M 40, G 00, E 0`
  - After unplug and replug, working: `S E0, M 00, G 00, E 0`
- Reading: I2C works, the chip reports device ID 7 with no faults, and it isn't calibrating. But MODE isn't `0x00`. `0x40` is standby (also the power-on default and the abort's first write). `0x03` is PWM/analog input, which nothing in QMK or this folder ever writes.

### 8. Diagnostic: MODE at the end of boot

- Change: `haptics_post_init` (which runs right after `keyboard_post_init_kb`) reads MODE into `B`.
- Results: after `EE_CLR`, `B03 M03` twice (broken). After unplug and replug, `B00 M00` (working).
- **Finding:** boot itself leaves MODE at `0x03`. The abort's final MODE=0x00 write doesn't end up in the register. Nothing changes it later.

### 9. Attempt 3: read MODE back and retry (reverted)

- Change: in `keyboard_post_init_kb`, repeat the 0x40/0x00 writes, read MODE back, and wait 10 ms between tries, up to 5 times (`HAPTIC_MODE_RETRIES`, `HAPTIC_MODE_RETRY_MS`).
- Results: after two `EE_CLR`s, `B03 M03` both times. The user also reported that haptics on the right half (with USB) stopped working entirely. Not yet clarified whether that includes after an unplug and replug.
- **Result: MODE writes over about 50 ms didn't take. Reverted.**

### 10. Diagnostic: does any write reach the chip?

- Change: at boot, `haptics_post_init` writes `0x5A` to the RTP input register (0x02, unused outside RTP mode), records the `i2c_transmit` result, and reads it back.
- Config line: `W<write result> R<read back> B<boot MODE> M<live MODE> E<live read result>`. Results: 0 = ok, 1 = error, 2 = timeout.
- Results, right half with USB:
  - before `EE_CLR`: `W0 R5A B00 M00 E0`
  - after `EE_CLR`: `W0 R00 B03 M03 E0` (broken)
  - after unplug and replug: `W0 R5A B00 M00 E0`
- **Finding:** after a soft reset, the chip acknowledges writes but doesn't store them, while reads still work. That explains attempt 3: retried MODE writes were ignored like every other write. A `DEV_RESET` write would most likely be ignored too.
- New hypothesis: the right half's DRV2605L never actually loses power during a soft reset (or during attempts 1 and 2). Possible causes are its load switch not turning off, or another supply path. It then carries a bad state into the next boot. On the left, the chip presumably does power down, so it starts clean.

### 11. Diagnostic: does switching `HAPTIC_ON` off actually power the chip down?

- Change: after the step 10 test, `haptics_post_init` also:
  1. drives `HAPTIC_ON` low for 100 ms (SDA/SCL left as I2C, idle high);
  2. tries a STATUS read with a 10 ms timeout (`A`);
  3. switches `HAPTIC_ON` back on and waits 30 ms;
  4. reads the RTP register again (`K`);
  5. re-runs `drv2605l_init()` and the 0x40/0x00 abort, so the chip ends up set up the same way boot leaves it.
- Config line: `W R B M A K`. The live I2C result was dropped to fit; it was always 0.
- What it decides, best read on both halves after a cold boot first:
  - **`A1`/`A2` and `K00`:** the chip really loses power when `HAPTIC_ON` is low.
  - **`A0` and/or `K5A`:** the chip stays powered with its switch off, either through the load switch or back-fed through the I2C pull-ups. If the left half shows `A1 K00` and the right shows `A0 K5A`, that's a hardware difference on the right half's mainboard.
- Results:
  - USB on the left, cold boot: `W0 R5A B00 M00 A2 K00`
  - USB on the right, cold boot: `W0 R5A B00 M03 A2 K00`
  - after `EE_CLR` on the right: `W0 R00 B03 M03 A2 K00`
- **Ruled out:** the chip not losing power. Both halves' chips stop answering when `HAPTIC_ON` is low (`A2`) and come back reset (`K00`).
- **New finding:** on the right half's cold boot, boot's own setup worked (`B00`). Then this test power-cycled the chip and re-ran `drv2605l_init()` plus the abort, which left it in mode 3 (`M03`), the broken state. The same sequence on the left gives `M00`. So the right half's chip can be left broken by QMK's init sequence on a freshly powered chip, with no soft reset involved.
- New hypothesis (inferred): `drv2605l_init()` starts auto-calibration (MODE=0x07, GO=1), then changes MODE and starts a playback while calibration is still running, and `keyboard_post_init_kb` aborts it with standby. Depending on where calibration is when this happens, which may depend on timing and on the motor itself, the chip may be left stuck in mode 3, ignoring writes. Why the right half's chip is affected and the left's isn't is unknown: a motor, mounting or component difference is possible.

### 12. Diagnostic: do writes stick before and after QMK's init on a fresh chip?

- Change: the step 11 power test now:
  1. switches `HAPTIC_ON` off for 100 ms, then on for 30 ms;
  2. writes `0x5A` to RTP and reads it back (`F`);
  3. runs `drv2605l_init()` and the 0x40/0x00 abort;
  4. writes `0xA5` to RTP and reads it back (`Z`).
- Config line: `R<boot write read back> B<boot MODE> F<fresh> Z<after init> M<live MODE>`.
- What it decides:
  - **`F5A` but `ZA5` missing, with `M03`:** the chip is fine until QMK's init + abort runs, and that sequence breaks it. The fix would be to take the chip's setup away from QMK's init. Keep it unpowered while `haptic_init()` runs, so those writes fail harmlessly, then power it in `keyboard_post_init_kb` and write the same configuration without the half-cancelled calibration (or with a calibration that's left to finish).
  - **`F` not `5A`:** the fresh chip already ignores writes 30 ms after power-on, so the init sequence isn't to blame. Timing after power-up, or the chip's supply, becomes the suspect.
- Results, right half (with this build the right half's haptics were broken on every boot, as expected):
  - cold boot: `R5A B00 F00 Z00 M03`
  - after `EE_CLR`: `R00 B03 F00 Z00 M03`
- **Finding:** after the firmware's 100 ms power-off, the right chip comes back already broken, before QMK's init runs (`F00`). **Ruled out:** QMK's init sequence as the cause. Step 11's `K00` didn't show a clean reset after all: a broken chip reads RTP as `00` too.
- New hypothesis (inferred): the chip doesn't get a clean power-on reset after a short power-off. A clean one would leave MODE at its default `0x40`; it comes back at `0x03`. A possible reason is the 1 µF on the DRV2605L's internal regulator output (`REG`, C2). Nothing discharges it when `HAPTIC_3V3` is cut, so the chip's internal logic may hold enough charge through 100 ms to come back corrupted instead of reset. Unplugging for 2 to 3 s works. It's unknown why the left chip copes; part-to-part variation is possible.

### 13. Diagnostic: is it the off time or the settle time?

- Change: the power-cycle test now runs two cycles in one boot, reading MODE after each (`0x40` = clean reset):
  - `F`: off 100 ms (I2C lines idle), on, 300 ms settle. Tests whether more settle time helps.
  - `G`: off 1500 ms with SDA/SCL driven low, on, 30 ms settle. Tests whether a longer off time helps.
  - Then QMK's init + abort, and the RTP write test (`Z`, `A5` if it sticks).
- Config line: `R B F G Z M`. Boot takes about 2 s longer while this is in.
- What it decides:
  - `F03 G40`: the off time is the knob, so the fix is a longer power-off. Next: bisect the minimum.
  - `F40`: the settle time is the knob, so the fix is waiting longer before the first write.
  - `F03 G03`: neither, up to 1.5 s off. That would point at a hardware fault on the right half.
- Result, right half, cold boot after flashing both: `R5A B00 F03 G40 ZA5 M00`.
- **Finding: the off time is the knob.** 100 ms off with 300 ms to settle still came back broken. 1.5 s off with SDA/SCL low came back clean, and QMK's init then worked (`ZA5`, `M00`). **Ruled out:** settle time after power-on. Attempt 2 (20 ms, SDA/SCL low) failed, so the minimum lies between 20 ms and 1.5 s. Whether SDA/SCL need holding low is still open.

### 14. Diagnostic: off-time sweep

- Change: on the master only, `haptics_post_init` runs six trials. Each trial first breaks the chip the known way (100 ms off, I2C lines idle), then powers it off for the trial's time and reads MODE after 30 ms:
  - 50, 100, 200 and 400 ms with SDA/SCL low;
  - 800 ms with SDA/SCL low;
  - 800 ms with them idle.
  It then finishes with a 1.5 s clean power-off and QMK's init + abort. It's master only because it blocks boot for about 5 s, longer than the slave's 3 s split watchdog.
- Config line: `R B T<six characters> Z M`. Per trial: `Y` clean reset, `N` still broken, `-` the break step didn't break it (trial invalid), `?` other.
- What it decides: the first `Y` gives the minimum off time, with a margin to add. The last two trials show whether holding SDA/SCL low is needed. The fix would then be that off time, at boot, in `keyboard_pre_init_kb`.
- Result, right half, cold boot: `R5A B00 TYYYYYN ZA5 M00`.
- **Finding: holding SDA/SCL low is the key; the off time barely matters.** Every off time from 50 ms to 800 ms with the lines low gave a clean reset. 800 ms with the lines left high didn't.

## Cause

The I2C pull-ups (R4 on SDA, R7 on SCL, 4.7k) go to the always-on `+3V3`, while the DRV2605L's supply is switched by `HAPTIC_ON`. With `HAPTIC_ON` low and the I2C lines high, the chip stays partly powered through SDA/SCL. It stops answering I2C, but it doesn't reset. When its supply comes back, it's in a corrupted state: MODE `0x03`, and writes are acknowledged but not stored.

That happens on every soft reset (`EE_CLR`): the MCU's pins float, `HAPTIC_ON` drops through R16, and the pull-ups keep SDA/SCL high. A cold boot or an unplug cuts `+3V3` too, which is why those always worked. The left half's chip doesn't get stuck this way. Why is unknown; part-to-part variation is possible.

Attempt 2 had the right idea but held the lines low for only 20 ms. The shortest time tested since was 50 ms. 20 ms may well have been too short, but that wasn't tested on its own.

## Fix (2026-12-05, confirmed on the board)

- In `keyboard_pre_init_kb`, `HAPTIC_ON` and SDA/SCL are all held low for `HAPTIC_POWER_OFF_MS` (100 ms, twice the shortest that worked). Then SDA/SCL are released and the chip is powered. `i2c_init()` reclaims the pins later.
- Adds 100 ms to boot. No effect on the scan rate.
- Documented in `readme.md`'s haptic section.
- Confirmed: `EE_CLR` repeatedly with USB on the right, cold boots, and the left half as master all leave haptics working.

## Ruled out

| Idea | How |
|---|---|
| The haptic EEPROM config differs | `HP` line: `0x09` everywhere |
| The first boot after an EEPROM clear | right-half bootmagic cold boot works |
| A short power-off with the I2C lines left high | attempt 1, and step 14's 800 ms trial: still broken |
| A late write gets through | 5 retries over 50 ms: MODE stays `0x03` |
| An I2C read failure / bus stuck | live reads succeed, with plausible values |
| I2C writes failing outright | writes are acknowledged (`W0`) even when broken; they just don't stick |
| Needing a soft reset to trigger | step 11: a runtime power-cycle + QMK init broke the right half's chip on a cold boot |
| QMK's init sequence breaking the chip | step 12: it's already broken right after the power-cycle (`F00`) |
| Not enough settle time after power-on | step 13: 300 ms settle still broken |
| A chip fault | STATUS `E0`: no overcurrent, overtemperature or calibration failure |

Attempt 2 (20 ms with SDA/SCL low) was logged at the time as ruling out the I2C back-feed. Step 14 showed that conclusion was wrong: the lines were the cause. Either 20 ms was too short (50 ms is the shortest that was later tested and worked), or something else about that attempt differed. It wasn't re-tested at 20 ms.

## Open questions (not needed for the fix)

- Why does the half-powered chip come back in mode `0x03` and ignore writes? It isn't documented behaviour as far as this investigation went. It's what this chip does when its supply drops but its I2C pins keep it partly powered.
- Why only the right half's chip? Same firmware, same board design. Part-to-part variation, or a component difference on that mainboard. Not investigated.
- What's the true minimum off time with the lines low? Somewhere between 20 ms (failed, untested in isolation) and 50 ms (worked).

## State of the tree after the fix

- **Kept:** the fix (`arcboard_mk22.c`, `config.h`, `readme.md`); right-half bootmagic (`keyboard.json`, `readme.md`); haptic line first on the config page (`ui.c`).
- **Removed:** every temporary diagnostic (config-screen lines, the `drv2605l.h`/`i2c_master.h` includes in `ui.c`, boot-time reads and tests in `haptics.c`). `haptics.c` is back to its committed state.
- **Reverted earlier:** attempts 1 to 3.
- How the diagnostics worked, for reuse: `drv2605l-debugging.md`.
