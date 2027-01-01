# haptics

Each half has a DRV2605L driving a Vybronics VG0832012 LRA (1.8 Vrms, 235 Hz). Only the half the key or encoder is on buzzes (`HAPTICS_PER_HALF`). Four devices have an effect each: the ring encoder, the upper and lower top encoders (both halves' encoders share a setting), and the keys, which covers combos too. The master decides whether a key buzzes, which effect plays and on which half; for a key on the slave's half it sends the effect over the split link (`RPC_ID_USER_HAPTIC_PLAY`).

The quickest way to try effects is the config screen's `HAPTIC` tab (`config-screen.md`): left/right on a device's line steps its effect, plays it on both halves, and saves it. The `config.h` values below are the defaults for a device you haven't changed there.

This page is for trying out how it feels. The wiring and the init workarounds are in `readme.md`, under "haptic".

| file | what's in it |
|------|--------------|
| keymap `config.h`, `HAPTIC_ENABLE` block | everything on this page you'd change: effect, when it plays, which keys, strength, feel |
| `haptics.c` | each device's effect (loaded, saved, stepped from the config screen), the feedback timing re-applied every boot, and which half's motor plays (you shouldn't need to touch it) |
| `haptic_names.h` | the short effect names the config screen shows |
| keyboard `config.h` | the motor's limits: max strength, resonant frequency, drive time |
| `arcboard_mk22.c` | power-up and the auto-calibration abort; hardware workarounds, leave alone |

## quick start

For effects, the config screen is quicker (above). For a new default, or any other setting:

1. Change a value in the keymap `config.h`'s haptic block, e.g. a softer click for keys:
   ```c
   #define HAPTIC_KEYS_EFFECT DRV2605L_EFFECT_SHARP_TICK_3_60
   ```
2. Build:
   ```sh
   keyboards/handwired/arcboard_mk22/build.sh build
   ```
3. Flash. What needs flashing depends on the setting (the "flash" column below):
   - **master**: the half with USB decides, and the slave plays what it's told. Flashing only that half is enough to feel it on both, but flash the other one too before swapping the cable.
   - **each**: each half sets up its own DRV2605L at boot, so a half only changes once it's flashed. To compare two values side by side, flash one half with each and press keys on both.

The feedback timing is re-applied at every boot, so a new value takes effect on the next boot without an EEPROM reset (`EE_CLR`). An effect default only applies to a device you haven't changed on the config screen: once you have, the saved one wins until `EE_CLR`. The config screen's `HAPTIC` tab shows each device's effect by a short name (`sharp click 100`); `haptic_names.h` explains the abbreviations.

## settings

| setting | now | range | what it does | flash |
|---|---|---|---|---|
| `HAPTIC_RING_EFFECT` | `DRV2605L_EFFECT_SHARP_CLICK_100` (4) | a `DRV2605L_EFFECT_*` name, see [effects](#effects); `DRV2605L_EFFECT_CLEAR_SEQUENCE` (0) for none | the effect on each step of the ring encoder, until changed on the config screen | master |
| `HAPTIC_TOP_UPPER_EFFECT` | `DRV2605L_EFFECT_SHARP_CLICK_100` (4) | as above | each step of the upper top encoder | master |
| `HAPTIC_TOP_LOWER_EFFECT` | `DRV2605L_EFFECT_SHARP_CLICK_100` (4) | as above | each step of the lower top encoder | master |
| `HAPTIC_KEYS_EFFECT` | `DRV2605L_EFFECT_SHARP_CLICK_100` (4) | as above | each key press, and combos | master |
| `HAPTIC_DEFAULT_FEEDBACK` | `0` | `0` press, `1` press and release, `2` release | when a key buzzes, past the bottom layer, until Settings saves one (`haptic_when`) | master |
| `HAPTICS_PER_HALF` | `1` | `0` or `1` | `1`: only the half the key or encoder is on buzzes (combos buzz both). `0`: every press buzzes both halves, QMK's default | master |
| `DRV2605L_V_RMS` | `1.8` (keyboard `config.h`) | up to 1.8 V | steady drive level; matters most for buzzes and hums | each |
| `DRV2605L_V_PEAK` | `1.85` (keyboard `config.h`) | `V_RMS` up to 1.85 V | overdrive clamp; clicks and ticks are mostly overdrive, so this is the main "how hard" knob | each |
| `DRV2605L_FB_BRAKEFACTOR` | `3` (4x) | `0`-`6` = 1x, 2x, 3x, 4x, 6x, 8x, 16x; `7` = off | how hard the motor is stopped. more = shorter, crisper tick; less = softer tail | each |
| `DRV2605L_FB_LOOPGAIN` | `1` (medium) | `0`-`3` = low, medium, high, very high | how aggressively braking follows the motor. higher can feel tighter, too high can chatter | each |
| `DRV2605L_STARTUP_BOOST` | `1` | `0` or `1` | higher loop gain while the motor spins up, for a faster start | each |
| `DRV2605L_GREETING` | `DRV2605L_EFFECT_CLEAR_SEQUENCE` (none) | an effect | played once at power-up. off because it buzzes over the startup chime | each |

The two voltages are defined in the keyboard `config.h` as the motor's maximum, so the keymap needs `#undef` before each (the lines are there, commented out). Never go above 1.8 Vrms / 1.85 V; that's the motor's rating.

`DRV2605L_DRIVE_TIME` (keyboard `config.h`, 16) isn't a preference: it's set from the motor's 235 Hz resonance (half the period). Change it only if the motor changes.

## a board with erm motors

The settings above are for the LRA. A board whose motors are ERMs (a weight that spins, on dc) has to be set to that, or they stay still, though the self-test says `HAPTIC ok`: Arc Host, Devices, the keyboard, "Haptics", "Motors". It's saved on both halves (`haptic_motor`, 5.50.0) and `EE_CLR` puts it back to `HAPTIC_DEFAULT_MOTOR` (keymap `config.h`, the LRA). All of a board's motors have to be the same kind.

The ERM's values are in the keyboard `config.h`, for a 10mm coin motor (type 1020-1034): rated 3 V, used at 2.5-4 V, starts at 2.3 V, 70 mA at most, 12000 rpm. The seller gives no time to spin up, so the library is a guess:

| setting | now | what it does |
|---|---|---|
| `HAPTIC_ERM_V_PEAK` | `3.0` | volts at full strength; never above the motor's rating |
| `HAPTIC_ERM_LIBRARY` | `3` (C) | how long the motor is taken to need to spin up: `2` 40-60 ms, `3` 60-80 ms, `4` 100-140 ms, `5` over 140 ms. Higher drives each effect longer: stronger, but less crisp |

It runs open loop, so the braking and loop gain settings do nothing. An ERM takes tens of ms to spin up, so clicks feel softer than an LRA's.

## the motors' values

From 6.3.0 the values that depend on the motor are settings of the keyboard: Arc Host, Devices, the keyboard, "Haptics",
"Motors". The app has a list of motors with their values and ratings; the keyboard keeps only the values, so a new motor
needs no firmware. The `config.h` values above count where nothing's saved. They're `haptic_drive` in the settings, 4
bytes beside `haptic_motor`, and what each means depends on the kind (`kb_haptic_t`). 0 is `config.h`'s value:

| byte | LRA | ERM |
|---|---|---|
| 0 | rated volts: 1 + steps of 50 mV | volts at full strength: 1 + steps of 50 mV |
| 1 | peak volts, likewise | library, 2-5 for B-E |
| 2 | resonance: Hz - 99, 140 to 300 Hz | overdrive time offset (`0x0D`): signed, steps of 5 ms |
| 3 | 1 + (brake factor << 2) + loop gain | brake time offset (`0x10`), likewise |
| 4 (6.17.0) | drive time: 1 + steps of 0.1 ms over 0.5 ms, to 3.6 ms. 0 is half the resonant period | |
| 5 (6.17.0) | 1 + sample time: 150, 200, 250 or 300 µs | |
| 6 (6.17.0) | 1 + blanking time: 15, 25, 50 or 75 µs | |
| 7 (6.17.0) | 1 + current dissipation time: 15, 25, 50 or 75 µs | |

Bytes 4-7 are `haptic_timing`, at the end of the settings. They're how the chip follows an LRA's own swing (registers
`0x1B` and `0x1C`): it drives the motor for about half a swing, lets the current die down (dissipation), waits for the
line to be still (blanking), then listens to the motor (sample). The drive time is only where it starts from: it finds the
resonance itself. An ERM runs open loop here, without any of that, so it has none of them. **The auto-calibration time
isn't a setting:** the firmware stops the calibration at each start, as the driver won't play after it
(`keyboard_post_init_kb`), so it would do nothing.

A value out of range counts as `config.h`'s. The firmware only keeps voltages under the chip's supply (`HAPTIC_V_MAX`):
the motor's own rating is checked by the app. The two offsets change how long an effect overdrives and brakes the motor,
from what the library has. The offsets for the steady part (`0x0E`, `0x0F`) stay 0, as there's no byte for them.

To try values without saving them the app sends `_HAPTIC` (`0x17`) with byte 3 at 2: `[4]` effect, `[5]` half (0 left,
1 right, 2 both), `[6]` kind + 1, `[7..14]` the 8 bytes (4 before 6.17.0). Keys play with them too, until `HAPTIC_TRY_MS` after the last.

## effects

The DRV2605L's built-in LRA library has 123 effects, numbered 1-123 (0 is none, `off` on the config screen, which steps through them in this order). The name can be pasted as-is into a `HAPTIC_*_EFFECT` define. The suffix is strength in percent.

Good candidates for a key press, grouped by kind and weakest first within each. Only the current one and strong click 1 have been felt on this board; the other notes come from the effect names.

| # | name | feel |
|---|---|---|
| 26 | `DRV2605L_EFFECT_SHARP_TICK_3_60` | light tick |
| 25 | `DRV2605L_EFFECT_SHARP_TICK_2_80` | |
| 24 | `DRV2605L_EFFECT_SHARP_TICK_1_100` | short, crisp tick |
| 9 | `DRV2605L_EFFECT_SOFT_BUMP_30` | very soft thud |
| 8 | `DRV2605L_EFFECT_SOFT_BUMP_60` | |
| 7 | `DRV2605L_EFFECT_SOFT_BUMP_100` | rounder and longer than a tick |
| 23 | `DRV2605L_EFFECT_MEDIUM_CLICK_3_60` | |
| 22 | `DRV2605L_EFFECT_MEDIUM_CLICK_2_80` | |
| 21 | `DRV2605L_EFFECT_MEDIUM_CLICK_1_100` | a click with more body than a tick |
| 6 | `DRV2605L_EFFECT_SHARP_CLICK_30` | |
| 5 | `DRV2605L_EFFECT_SHARP_CLICK_60` | |
| **4** | **`DRV2605L_EFFECT_SHARP_CLICK_100`** | **current** default for every device |
| 20 | `DRV2605L_EFFECT_STRONG_CLICK_4_30` | |
| 19 | `DRV2605L_EFFECT_STRONG_CLICK_3_60` | |
| 18 | `DRV2605L_EFFECT_STRONG_CLICK_2_80` | |
| 17 | `DRV2605L_EFFECT_STRONG_CLICK_1_100` | QMK's default; the strongest single click |
| 1 | `DRV2605L_EFFECT_STRONG_CLICK_100` | |

Double clicks (10, 27-46), buzzes (47-51), pulses (52-57) and ramps (70-117) are too long for every key press, but could suit one-off events. The full list is in `drivers/haptic/drv2605l.h` in the repo root, and with descriptions in QMK's `docs/features/haptic_feedback.md`.

## quiet keys, and haptics per layer and per key

The `NO_HAPTIC_*` groups are gone (5.38.0). A key that shouldn't buzz is an `OFF` cell in `layers.json`'s `haptics`, or
a layer's `haptic.keys` is `OFF`; any key, encoder turn or layer can also have an effect of its own and say when it
buzzes (press, release or both). The menu-bar app sets them (the key editor's Haptic section, the base layer's
Haptics button); the format is in `gen-layers.py`'s help and `trackball-and-haptics.md` (T2). Past the bottom layer
the effects above count, and the global when (`HAPTIC_DEFAULT_FEEDBACK` until the app's Settings saves one).

## not covered here

- the haptic keycodes (`HF_TOGG`, `HF_NEXT`, `HF_FDBK` and friends) aren't on any layer. If you add them, note that the effect ones (`HF_NEXT`, `HF_PREV`, `HF_RST`) do nothing here: they change QMK's one saved effect, which `haptics.c` doesn't play since 5.0.0 (it plays each device's own). `haptics.c` puts the feedback timing back to `config.h`'s at every boot, so `HF_FDBK` lasts until the next power cycle; on/off (`HF_TOGG`) is kept and still gates every buzz
- continuous mode and real-time playback (`HF_CONT`, `HF_CONU`/`HF_COND`) are untested on this board
