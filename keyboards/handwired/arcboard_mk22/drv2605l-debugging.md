# Debugging a DRV2605L in QMK

How the DRV2605L haptic driver on this board was debugged by reading the chip's own registers and showing them on the keyboard's display. The case was issue 24 (`haptic-issue-24.md`): one half's motor stopped working after a soft reset. The techniques work for any DRV2605L on QMK, and most of them for any I2C peripheral whose driver doesn't report errors.

None of the code below is in the firmware now. It was temporary, and it's reproduced here so it can be put back when needed.

## Why you need this

QMK's `drv2605l` driver (`drivers/haptic/drv2605l.c`) is fire-and-forget:

- `drv2605l_write()` calls `i2c_transmit()` and discards the result.
- `drv2605l_pulse()` (three writes: GO=0, sequencer 1 = effect, GO=1) has no way to tell you the chip didn't play.

So "it doesn't buzz" can't be told apart from QMK deciding not to buzz, an I2C failure, the chip ignoring its writes, or the chip being in the wrong mode. Each needs a different fix, and the only way to tell them apart is to read the chip.

## Getting the output somewhere you can see it

This board has a screen on each half, so the readings went on the config screen (`UI_CONFIG` in the keymap's `ui.c`), one line per test. Things that mattered:

- **Each half reads its own chip.** I2C is local to a half; there's no split-link traffic. So the readout is correct on the slave too, where QMK's console (USB only) wouldn't be.
- **Read when the screen is drawn, not every frame.** I2C reads block. Reading a few registers once, when the screen opens, costs nothing noticeable. Doing it every scan would hurt the scan rate.
- **Budget the line width.** This display fits 23 characters per line. Pack values as two hex digits with a one-letter prefix (`B00 M03`), and squeeze a sweep into one character per trial (`TYYYYYN`).
- **Put it where it can be read.** The left screen here is cracked across the bottom, so the haptic line went to the top of the page.
- **`-Werror` and `snprintf`.** QMK builds with `-Werror=format-truncation`. Printing a negative `i2c_status_t` with `%d` into a small buffer fails the build, because the compiler assumes the full `int` range. Print it as a digit, e.g. `(unsigned)(-status) % 10`, which gives `0` ok, `1` error, `2` timeout.

If there's no display, the same values can go to the console (`CONSOLE_ENABLE`, `qmk console`). That only works on the half with USB.

## Reading a register and keeping the I2C result

`drv2605l_read()` also hides errors. Call core's I2C directly so you get both the value and the status:

```c
#include "drv2605l.h"
#include "i2c_master.h"

uint8_t            mode = 0xFF; // stays 0xFF if the read fails
const i2c_status_t err  = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_MODE, &mode, 1, 100);
// err: I2C_STATUS_SUCCESS (0), I2C_STATUS_ERROR (-1, e.g. no ACK), I2C_STATUS_TIMEOUT (-2)
```

Pre-filling with `0xFF` and showing the status alongside means a failed read can't be mistaken for a register value.

## The registers that told the story

| Reg | Name | What to look for |
|---|---|---|
| `0x00` | STATUS | Bits 7-5 are the device ID (7 for the DRV2605L), so a healthy idle chip reads `0xE0`. Bit 3 `DIAG_RESULT` (calibration/diagnostic failed), bit 1 `OVER_TEMP`, bit 0 `OC_DETECT` (overcurrent). |
| `0x01` | MODE | Bit 7 `DEV_RESET`, bit 6 `STANDBY`, bits 2-0 the mode. `0x00` = internal trigger, active: what `drv2605l_pulse()` needs. `0x40` = standby (also what the chip reads straight after a clean power-on). `0x07` = auto-calibration. `0x03` = PWM/analog input. |
| `0x02` | RTP_INPUT | Only used in real-time-playback mode. Writing it does nothing audible otherwise, so it's a safe **write canary** (below). |
| `0x0C` | GO | Bit 0 is set while an effect or calibration runs. |

The case was solved by MODE. Haptics broken meant MODE `0x03`, working meant `0x00`. STATUS stayed `0xE0` throughout, which ruled out a fault, failed calibration or an I2C failure early on.

## Techniques

### 1. Live snapshot

Read STATUS, MODE and GO when the config screen opens, plus the worst I2C result:

```c
uint8_t      status = 0xFF, mode = 0xFF, go = 0xFF;
i2c_status_t worst  = I2C_STATUS_SUCCESS, r;
if ((r = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_STATUS, &status, 1, 100)) < worst) worst = r;
if ((r = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_MODE,   &mode,   1, 100)) < worst) worst = r;
if ((r = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_GO,     &go,     1, 100)) < worst) worst = r;
snprintf(buf, sizeof(buf), "S%02X M%02X G%02X E%u", status, mode, go, (unsigned)(-worst) % 10);
```

The first thing to establish: does the bus work, and what state is the chip in? Take one reading in the failing state and one in the working state (here, after unplugging), and compare them.

Note that the key that opens the screen may itself buzz that half. So `G01` right then can just be that buzz.

### 2. Boot snapshot vs live

A live reading says what state the chip is in, not when it got there. Read MODE once at the end of boot and keep it in a static, then show it next to the live value:

```c
static uint8_t boot_mode = 0xFF;

// keymap: called from keyboard_post_init_user, which runs after keyboard_post_init_kb's own drv setup
static void haptics_post_init(void) {
    i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_MODE, &boot_mode, 1, 100);
    ...
}
// on screen: "B%02X M%02X", boot_mode, live_mode
```

`B03 M03` meant boot itself left the chip broken; nothing at runtime changed it. That ruled out hunting for a stray runtime write, and pointed at power-up.

### 3. Write canary

Reads working doesn't mean writes work. Write a known value to a harmless register, keep the transmit status, and read it back:

```c
const uint8_t      canary[] = {DRV2605L_REG_RTP_INPUT, 0x5A};
const i2c_status_t w        = i2c_transmit(DRV2605L_I2C_ADDRESS << 1, canary, sizeof(canary), 100);
uint8_t            back     = 0xFF;
i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_RTP_INPUT, &back, 1, 100);
// "W%u R%02X": W0 R5A = writes work; W1/W2 = the write failed on the bus; W0 R(not 5A) = acked but not stored
```

Here it gave `W0 R00` when broken: the chip acknowledged writes but didn't store them. That explained why retrying the MODE write did nothing, and showed that a software reset (`DEV_RESET`, itself a write) would most likely be ignored too. The answer had to be power.

Use a value that can't be mistaken for a default (`0x5A`, then `0xA5` for a second canary in the same boot). And pick a register whose value doesn't matter in the mode you'll leave the chip in.

### 4. Runtime power-cycle experiments

If the chip's supply is switchable (here `HAPTIC_ON`, a TPS22918 load switch on C8), you can test power behaviour without a meter:

```c
gpio_write_pin_low(HAPTIC_POWER_PIN);
wait_ms(100);
uint8_t s;
const i2c_status_t off = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_STATUS, &s, 1, 10);
// off != 0: the chip stopped answering, so it lost (at least most of) its power
gpio_write_pin_high(HAPTIC_POWER_PIN);
wait_ms(30); // the load switch's ramp (~12 ms here) plus margin
```

Then re-run the driver's setup (`drv2605l_init()` plus anything your keyboard does after it) so the chip is left usable.

Things to know:
- **"Stopped answering" isn't "reset".** Here the chip went silent while off, but still came back in its broken state. It was half-powered through the I2C pull-ups, enough to keep its state but not to talk.
- **Check reset with MODE, not a canary.** Reading the canary back as `00` after power returns looks like a reset. But a chip that ignores writes also reads `00`, so that reading misled this investigation once. Read MODE instead: a clean power-on reads `0x40` (standby, the default), and the broken state read `0x03`.
- **Your test can cause the fault.** The runtime power-cycle itself broke the right half's chip on a cold boot. That turned out to be the key clue, but it also meant haptics were broken with that build until the test came out. Say so to whoever's testing.

### 5. Break-then-test sweeps

To find which parameter matters, run several trials in one boot. Each one first puts the chip into the known-bad state, then applies one variant and records the result in one character:

```c
static uint8_t cycle(uint16_t off_ms, bool lines_low) {
    gpio_write_pin_low(HAPTIC_POWER_PIN);
    if (lines_low) {
        gpio_set_pin_output_push_pull(I2C1_SCL_PIN);
        gpio_write_pin_low(I2C1_SCL_PIN);
        gpio_set_pin_output_push_pull(I2C1_SDA_PIN);
        gpio_write_pin_low(I2C1_SDA_PIN);
    }
    wait_ms(off_ms);
    if (lines_low) { // hand the pins back the way i2c_init() configures them
        palSetLineMode(I2C1_SCL_PIN, PAL_MODE_ALTERNATE(I2C1_SCL_PAL_MODE) | PAL_OUTPUT_TYPE_OPENDRAIN);
        palSetLineMode(I2C1_SDA_PIN, PAL_MODE_ALTERNATE(I2C1_SDA_PAL_MODE) | PAL_OUTPUT_TYPE_OPENDRAIN);
    }
    gpio_write_pin_high(HAPTIC_POWER_PIN);
    wait_ms(30);
    uint8_t mode = 0xFF;
    i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_MODE, &mode, 1, 100);
    return mode;
}

static const uint16_t off_ms[]    = {50, 100, 200, 400, 800, 800};
static const bool     lines_low[] = {true, true, true, true, true, false};
for (uint8_t t = 0; t < 6; t++) {
    const uint8_t broken = cycle(100, false);                 // the known way to break it
    const uint8_t mode   = cycle(off_ms[t], lines_low[t]);    // the variant under test
    sweep[t] = broken != 0x03 ? '-' : mode == 0x40 ? 'Y' : mode == 0x03 ? 'N' : '?';
}
cycle(1500, true); // leave the chip clean before setting it up again
```

The `-` character matters: if the break step didn't break the chip, that trial proves nothing, and the readout says so instead of showing a false `Y`.

The two sweeps here:
- **Off time vs settle time** (`F`/`G`): 100 ms off with 300 ms to settle stayed broken; 1.5 s off with the lines low was clean. So settle time wasn't the knob.
- **Off time vs I2C lines** (`TYYYYYN`): every off time from 50 to 800 ms with SDA/SCL low gave a clean reset, while 800 ms with them high didn't. So the lines were the cause, and the length of the off time barely mattered.

Caveats for blocking tests at boot:
- **Split watchdog.** With `split.transport.watchdog` on, the slave resets if the master is silent for `watchdog_timeout` (3 s here). A 5 s sweep had to run on the master only (`if (is_keyboard_master())`).
- **I2C pins.** Before `i2c_init()` (e.g. in `keyboard_pre_init_kb`), the pins are plain GPIO, so release them with `gpio_set_pin_input()` and let `i2c_init()` configure them. After it, restore them with `palSetLineMode(..., PAL_MODE_ALTERNATE(<af>) | PAL_OUTPUT_TYPE_OPENDRAIN)` as above, or later transfers fail.

## How the readings narrowed it down

| Step | Readout | What it showed |
|---|---|---|
| Live snapshot | `S E0, M 03` broken / `M 00` working | bus fine, chip fine, wrong mode |
| Boot vs live | `B03 M03` | boot leaves it broken; nothing changes it later |
| Write canary | `W0 R00` broken / `W0 R5A` working | writes are acknowledged but ignored; retries and `DEV_RESET` would most likely be ignored too |
| Power-cycle + re-init | `F00` (cold boot) | the fresh chip is already broken before QMK's init runs |
| Off vs settle | `F03 G40` | long off with lines low fixes it; settle time doesn't |
| Sweep | `TYYYYYN` | lines low is what matters; 50 ms is enough |

Cause: the I2C pull-ups go to the always-on 3.3 V, so cutting the chip's supply alone leaves it half-powered through SDA/SCL. Fix: hold SDA/SCL low too while it's off at boot (`keyboard_pre_init_kb`, `HAPTIC_POWER_OFF_MS`).

## General lessons

- **Compare two halves.** The left half never broke, so it was a free control. Run every readout on both halves; a value that differs between them is a lead.
- **One readout per question.** Each line was designed so its possible values pointed to different fixes. Decide what each outcome would mean before flashing.
- **Mark diagnostics `TEMP` and remove them at the end.** They block, they cost boot time, and some (power-cycling) change behaviour.
- **A failed fix is data.** Here, a failed fix (attempt 2: SDA/SCL low for 20 ms) was logged as ruling out the right cause. Re-test anything a failed attempt "ruled out" if the diagnostics later point back at it.
