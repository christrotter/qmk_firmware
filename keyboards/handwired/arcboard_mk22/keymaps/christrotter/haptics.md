# haptics

Each half has a DRV2605L driving a Vybronics VG0832012 LRA (1.8 Vrms, 235 Hz). Only the half the key or encoder is on buzzes (`HAPTICS_PER_HALF`). The master decides whether a key buzzes, which effect plays and on which half; for a key on the slave's half it sends the effect over the split link (`SPLIT_HAPTIC_ENABLE`).

This page is for trying out how it feels. The wiring and the init workarounds are in `readme.md`, under "haptic".

| file | what's in it |
|------|--------------|
| keymap `config.h`, `HAPTIC_ENABLE` block | everything on this page you'd change: effect, when it plays, which keys, strength, feel |
| `haptics.c` | re-applies the effect and feedback timing every boot, and picks which half's motor plays (you shouldn't need to touch it) |
| keyboard `config.h` | the motor's limits: max strength, resonant frequency, drive time |
| `arcboard_mk22.c` | power-up and the auto-calibration abort; hardware workarounds, leave alone |

## quick start

1. Change a value in the keymap `config.h`'s haptic block, e.g. a softer click:
   ```c
   #define DRV2605L_DEFAULT_MODE DRV2605L_EFFECT_SHARP_TICK_3_60
   ```
2. Build:
   ```sh
   keyboards/handwired/arcboard_mk22/build.sh build
   ```
3. Flash. What needs flashing depends on the setting (the "flash" column below):
   - **master**: the half with USB decides, and the slave plays what it's told. Flashing only that half is enough to feel it on both, but flash the other one too before swapping the cable.
   - **each**: each half sets up its own DRV2605L at boot, so a half only changes once it's flashed. To compare two values side by side, flash one half with each and press keys on both.

The effect and the feedback timing are re-applied at every boot, so a new value takes effect on the next boot without an EEPROM reset (`EE_CLR`). The config screen (`UI_CONFIG`) shows the saved effect by name without the `DRV2605L_EFFECT_` prefix, e.g. `HAPTIC  SHARP_CLICK_100`, or `HAPTIC  off` if haptics are off. If the saved effect isn't the one in `config.h` (it shouldn't be, since boot re-applies it), it shows as `HAPTIC  mode N`, where N is the effect number from the table below.

## settings

| setting | now | range | what it does | flash |
|---|---|---|---|---|
| `DRV2605L_DEFAULT_MODE` | `DRV2605L_EFFECT_STRONG_CLICK_1_100` (17) | a `DRV2605L_EFFECT_*` name, see [effects](#effects) | the effect played on each key press | master |
| `HAPTIC_DEFAULT_FEEDBACK` | `0` | `0` press, `1` press and release, `2` release | when a key buzzes | master |
| `HAPTICS_PER_HALF` | `1` | `0` or `1` | `1`: only the half the key or encoder is on buzzes (combos buzz both). `0`: every press buzzes both halves, QMK's default | master |
| `NO_HAPTIC_*` | none set | see [quiet keys](#quiet-keys) | groups of keys that don't buzz | master |
| `DRV2605L_V_RMS` | `1.8` (keyboard `config.h`) | up to 1.8 V | steady drive level; matters most for buzzes and hums | each |
| `DRV2605L_V_PEAK` | `1.85` (keyboard `config.h`) | `V_RMS` up to 1.85 V | overdrive clamp; clicks and ticks are mostly overdrive, so this is the main "how hard" knob | each |
| `DRV2605L_FB_BRAKEFACTOR` | `3` (4x) | `0`-`6` = 1x, 2x, 3x, 4x, 6x, 8x, 16x; `7` = off | how hard the motor is stopped. more = shorter, crisper tick; less = softer tail | each |
| `DRV2605L_FB_LOOPGAIN` | `1` (medium) | `0`-`3` = low, medium, high, very high | how aggressively braking follows the motor. higher can feel tighter, too high can chatter | each |
| `DRV2605L_STARTUP_BOOST` | `1` | `0` or `1` | higher loop gain while the motor spins up, for a faster start | each |
| `DRV2605L_GREETING` | `DRV2605L_EFFECT_CLEAR_SEQUENCE` (none) | an effect | played once at power-up. off because it buzzes over the startup chime | each |

The two voltages are defined in the keyboard `config.h` as the motor's maximum, so the keymap needs `#undef` before each (the lines are there, commented out). Never go above 1.8 Vrms / 1.85 V; that's the motor's rating.

`DRV2605L_DRIVE_TIME` (keyboard `config.h`, 16) isn't a preference: it's set from the motor's 235 Hz resonance (half the period). Change it only if the motor changes.

## effects

The DRV2605L's built-in LRA library has 123 effects. The number is what the config screen shows; the name can be pasted as-is into `DRV2605L_DEFAULT_MODE`. The suffix is strength in percent.

Good candidates for a key press, grouped by kind and weakest first within each. Only the current one has been felt on this board; the other notes come from the effect names.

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
| 4 | `DRV2605L_EFFECT_SHARP_CLICK_100` | |
| 20 | `DRV2605L_EFFECT_STRONG_CLICK_4_30` | |
| 19 | `DRV2605L_EFFECT_STRONG_CLICK_3_60` | |
| 18 | `DRV2605L_EFFECT_STRONG_CLICK_2_80` | |
| **17** | **`DRV2605L_EFFECT_STRONG_CLICK_1_100`** | **current**: QMK's default; the strongest single click |
| 1 | `DRV2605L_EFFECT_STRONG_CLICK_100` | |

Double clicks (10, 27-46), buzzes (47-51), pulses (52-57) and ramps (70-117) are too long for every key press, but could suit one-off events. The full list is in `drivers/haptic/drv2605l.h` in the repo root, and with descriptions in QMK's `docs/features/haptic_feedback.md`.

## quiet keys

Uncomment a `NO_HAPTIC_*` line to stop that group buzzing:

| define | keys |
|---|---|
| `NO_HAPTIC_MOD` | ctrl/shift/alt/gui, `MO()`, `LM()`; `MT()`, `LT()` and `TT()` while held (a tap still buzzes) |
| `NO_HAPTIC_ALPHA` | A-Z |
| `NO_HAPTIC_NUMERIC` | 1-0 |
| `NO_HAPTIC_PUNCTUATION` | enter, esc, backspace, space, minus, equal, brackets, backslash, semicolon, quote, grave, comma, dot, slash, non-US hash and backslash |
| `NO_HAPTIC_NAV` | arrows, home, end, page up/down, insert, delete, print screen, pause |
| `NO_HAPTIC_LOCKKEYS` | caps lock, num lock, scroll lock |

For anything finer (one key, or only on some layers), edit `haptics_key_allowed()` in `haptics.c`: return false for keys that shouldn't buzz. It runs on the master only. It's a copy of QMK's default `get_haptic_enabled_key`, which `haptics.c` replaces to pick the half; with `HAPTICS_PER_HALF` at `0` that copy isn't built, so define `get_haptic_enabled_key` instead.

## not covered here

- the haptic keycodes (`HF_TOGG`, `HF_NEXT`, `HF_FDBK` and friends) aren't on any layer. If you add them, note that `haptics.c` puts the effect and feedback timing back to the `config.h` values at every boot, so changes made with them last until the next power cycle; on/off (`HF_TOGG`) is kept
- continuous mode and real-time playback (`HF_CONT`, `HF_CONU`/`HF_COND`) are untested on this board
