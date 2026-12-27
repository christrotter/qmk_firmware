# sleep mode

While the displays sleep (after `SCREEN_TIMEOUT` with no input, or on releasing `UI_SLEEP` on `_MGMT` or `KC_MACLOCK` on `_NAV`, once every key is up so letting go of the layer key doesn't wake it), every led on both halves goes over to a sleep pattern, one by one over 10 s: keys, thumbs, ring, encoders, dpad, fins and panel. Any input wakes it, also while that's still going on, and the normal lighting fades back in over 2 s ([falling asleep and waking](#falling-asleep-and-waking)). The displays go off at once. `UI_SLEEP` (not the timeout or `KC_MACLOCK`, which locks the mac instead) also starts the macos screensaver through qmk-hid-host; the same input that wakes the keyboard ends it. Every sleep (the timeout, `UI_SLEEP` or `KC_MACLOCK`) also sleeps the desk's WLED strip through qmk-hid-host: the whole strip twinkles in the sparkle palette (WLED's Colortwinkles, in three colours from the palette's gradient, or WLED's own rainbow for the rainbow palette) until the keyboard wakes, and then goes back to what it showed. The foot pedals (1.7.0) sleep with it too: `_LAYER_STATE` (5.40.0) says asleep with the sparkle palette, and every pedal led and indicator twinkles in it (their `led_anims.c`, settings in their keymap `config.h`). The strip's effect, speed and brightness are set in qmk-hid-host (`WLED_SLEEP_*` in `src/keyboard.rs`), not here.

The pattern is an rgb matrix effect: either the custom sleep sparkle, or one of QMK's built-ins. The master switches to it once the normal lighting has been replaced, and back on waking, and the slave follows through QMK's own rgb config sync. None of it is saved to EEPROM, so a reset while asleep comes back with the normal lighting.

This page is for trying out patterns. How it's wired together is in `readme.md`, under the rgb section.

| file | what's in it |
|------|--------------|
| keymap `config.h`, `RGB_MATRIX_LEDMAPS_ENABLED` block | everything on this page you'd change: which pattern, its colour and speed, the sparkle's settings, which built-ins are compiled in |
| `sleep_fade.c` | which led is how far, falling asleep and waking. No QMK in it: the pedals use it too, and `claude-tools/sleep-test/run.sh` tests it on a computer |
| `sleep_leds.c` | the sleep sparkle, and the mix of it with the normal look |
| `rgb_matrix_user.inc` | the custom effects; the sleep sparkle's draws with `sleep_leds.c` |
| `rgb_ledmaps.c` | `rgb_sleep_task` switches to the pattern and back; `rgb_matrix_indicators_user` steps aside while it's on (you shouldn't need to touch either) |
| `keyboard.json`, `rgb_matrix` | `max_brightness` (90), which caps the built-ins, and the led positions the moving effects need |

## quick start

1. Pick a pattern in the keymap `config.h`, e.g.:
   ```c
   #define SLEEP_RGB_MODE RGB_MATRIX_PIXEL_RAIN
   ```
   If it's a built-in that isn't compiled in yet, also add its `#define ENABLE_RGB_MATRIX_<name>` line (see [effects](#effects)).
2. Build:
   ```sh
   keyboards/handwired/arcboard_mk22/build.sh build
   ```
3. Flash. What needs flashing depends on the setting (the "flash" column below):
   - **both**: changing the pattern or which effects are compiled in renumbers the effects, and the master tells the slave which one to run by number, so both halves need the same firmware.
   - **master**: the half with USB sets it and the slave follows. Flashing only that half is enough to see it on both, but flash the other one too before swapping the cable.
   - **each**: each half runs it on its own leds, so a half only changes once it's flashed. To compare two values side by side, flash one half with each.
4. Press `UI_SLEEP` (on `_MGMT`, S position) to see it straight away.

## falling asleep and waking

From 6.4.0 (the user, 2026-12-27; before, everything switched in one frame):

- **Falling asleep:** each led's turn comes at its own time within `SLEEP_FADE_MS`. It then cross-fades over `SLEEP_FADE_LED_MS` from its normal colour, which stays live, to what it shows asleep: dark, or a twinkle if it has one just then. The order is new for every sleep.
- **Waking:** all of them fade in together over `SLEEP_WAKE_MS`, while the last twinkles fade out.
- **A change halfway** carries on from what's on show. A key pressed after 5 s brings back only the leds that had gone.
- **The pedals and WLED** get both times in the packets that say the keyboard sleeps (`_LAYER_STATE`, `_WLED_SLEEP`), so they're set in one place. The pedals (2.2.0) do the same as the keyboard. On WLED (16 or newer) each led changes at once instead of cross-fading, as it can't do both; an older one fades the whole strip.
- **With one of QMK's built-in patterns** the leds go dark one by one, and the pattern starts after that. On waking it stops at once and the normal lighting fades in from dark.

| setting | now | range | what it does | flash |
|---|---|---|---|---|
| `SLEEP_FADE_MS` | `10000` | 0-65535 ms | from falling asleep until the last led is replaced; `0` = at once | both |
| `SLEEP_FADE_LED_MS` | `2000` | 0-65535 ms | one led's cross-fade, out of `SLEEP_FADE_MS`; `0` = each switches. The pedals have their own, in their keymap `config.h` | both |
| `SLEEP_FADE_SCATTER` | `100` | 0-100 | `100` replaces them in random order, `0` wipes from the left edge to the right one over both halves, and between them is a wipe with a ragged edge | both |
| `SLEEP_WAKE_MS` | `2000` | 0-65535 ms | from waking until the normal lighting is all there; `0` = at once | both |

Cost, estimated: while the leds are changing each frame draws both looks and mixes 133 leds, well under 1% of the master's scans. Awake it's one comparison per frame, and asleep nothing changed.

## settings

| setting | now | range | what it does | flash |
|---|---|---|---|---|
| `SLEEP_RGB_MODE` | `RGB_MATRIX_CUSTOM_SLEEP_SPARKLE` | `RGB_MATRIX_CUSTOM_SLEEP_SPARKLE`, or `RGB_MATRIX_<name>` for a compiled-in built-in | the sleep pattern. it can't be `RGB_MATRIX_SOLID_COLOR` (the awake mode); the build stops if it is | both |
| `SLEEP_RGB_HSV` | `170, 255, 60` (blue) | h, s, v, each 0-255 | colour and brightness for the built-ins; see the "colour" column in [effects](#effects) for which parts each one uses. v is capped at 90 (`max_brightness`) | master |
| `SLEEP_RGB_SPEED` | `64` | 0-255 | speed for the built-ins; higher = faster | master |
| `ENABLE_RGB_MATRIX_<name>` | six enabled, see [effects](#effects) | one line per effect | compiles a built-in in, so `SLEEP_RGB_MODE` can use it. each costs a little flash (the six together are ~3 KB) | both |

The sleep sparkle ignores `SLEEP_RGB_HSV` and `SLEEP_RGB_SPEED` and has its own settings:

| setting | now | range | what it does | flash |
|---|---|---|---|---|
| `SLEEP_SPARKLE_BRIGHTNESS` | `60` | 0-255 | peak brightness of each twinkle. not capped by `max_brightness` | each |
| `SLEEP_SPARKLE_PER_SEC` | `16` | 1-1000 | twinkles started per second, per half (133 leds); more = busier | each |
| `SLEEP_SPARKLE_TWINKLE_MS` | `5000` | 2-32767 ms | how long one led takes to fade up and back down; longer = softer | each |
| `SLEEP_SPARKLE_MAX_LIT` | `128` | 1-133 | most leds twinkling at once per half. about `PER_SEC` x `TWINKLE_MS` / 1000 are (80 now); when it's full, new twinkles are skipped | each |
| `SLEEP_SPARKLE_DITHER` | `0` | `0` or `1` | `1` dithers between brightness steps frame to frame for smooth fades; `0` rounds, which is steppier but has no shimmer. off because `1` flickers visibly near off (see below) | each |

Why dithering is off: near off, dithering flips a led between 0 and 1 from frame to frame (at most ~60 frames/s) to average a level below 1. That shows as a 6-20 Hz flicker at the start and end of every twinkle, and as a hue flicker when a colour's weaker channels dither on their own. Off to 1 is the biggest jump in perceived brightness, so it's the worst place to dither. QMK's built-ins avoid this because their CIE table (`quantum/led_tables.c`) gives whole steps, so a fade goes 0 to 1 once. With `0`, the sparkle does the same, confirmed on the board. What that costs, estimated at the current settings:

- a staircase at the bottom: a full channel holds at 1 for ~180 ms, 2 for ~100 ms, 3 for ~80 ms. above ~5 the steps blend together
- weak channels are coarse: a channel at 40/255 in the palette colour peaks at ~9, so it has 9 steps over the whole twinkle
- slight colour shifts at the edges, since channels round separately (a weak one stays at 0 for ~890 ms while the strong one is lit)

If the bottom looks steppy, the middle ground is to dither only when a channel's level is above a threshold, probably ~4 rather than 1, since 1 to 2 is also a doubling. That's a change to `sleep_sparkle_draw`, not a setting yet.

The sparkle's colours come from the display's sparkle palette (`UI_PALETTE` cycles it, see `readme.md`), so changing the palette changes the sleep colours too.

## effects

The name for `SLEEP_RGB_MODE` is `RGB_MATRIX_` plus the name below; the line that compiles it in is `#define ENABLE_RGB_MATRIX_` plus the name. "Colour" says what each built-in takes from `SLEEP_RGB_HSV`: **hsv** uses all of it, **v** only the brightness (it picks its own colours), **s, v** picks its own hue.

The rgb layout in `keyboard.json` doesn't have real led positions yet (every led is at the same spot), so only some effects look right for now. Effects that run "along the chain" follow the wiring order (keys, thumbs, ring, enc1, dpad, enc2, fins, panel), so they look more like a chase than a wave.

### works now

| name | compiled in | what it does | colour |
|---|---|---|---|
| `CUSTOM_SLEEP_SPARKLE` | yes (custom) | **current**: random leds fade up and down softly in the sparkle palette, with optional dithering for smoother low-brightness fades (off) | own settings |
| `PIXEL_RAIN` | yes | now and then a random led gets a random colour or goes dark | v |
| `PIXEL_FLOW` | yes | random colours stream along the chain | v |
| `JELLYBEAN_RAINDROPS` | yes | every led lit; a random one changes to a random colour | v |
| `STARLIGHT_SMOOTH` | yes | every led breathes, each out of step with the others | hsv |
| `STARLIGHT_DUAL_HUE` | yes | random leds pulse, each with a hue just above the set one | hsv |
| `RIVERFLOW` | yes | a brightness wave runs along the chain | hsv |
| `STARLIGHT` | no | random leds pulse | hsv |
| `STARLIGHT_DUAL_SAT` | no | like `STARLIGHT_DUAL_HUE`, varying the saturation instead | hsv |
| `RAINDROPS` | no | every led lit; a random one changes to the set hue or one of two hues past it (+32, +64) | hsv |
| `BREATHING` | no | the whole board breathes in one colour | hsv |
| `HUE_BREATHING` | no | the whole board, with the hue swaying slightly | hsv |
| `CYCLE_ALL` | no | the whole board cycles through the rainbow together | s, v |

Effects that start with every led lit (jellybean raindrops, raindrops, the starlights) start from dark here instead and fill in, since each half's leds are dark when the pattern starts.

### need real led positions

These sweep or spin across the board using each led's x/y, so they'll light everything the same until the `keyboard.json` layout is fixed:

`BAND_SAT`, `BAND_VAL`, `BAND_PINWHEEL_SAT`, `BAND_PINWHEEL_VAL`, `BAND_SPIRAL_SAT`, `BAND_SPIRAL_VAL`, `CYCLE_LEFT_RIGHT`, `CYCLE_UP_DOWN`, `CYCLE_OUT_IN`, `CYCLE_OUT_IN_DUAL`, `CYCLE_PINWHEEL`, `CYCLE_SPIRAL`, `DUAL_BEACON`, `RAINBOW_BEACON`, `RAINBOW_PINWHEELS`, `RAINBOW_MOVING_CHEVRON`, `HUE_PENDULUM`, `HUE_WAVE`, `GRADIENT_LEFT_RIGHT`, `GRADIENT_UP_DOWN`, `FLOWER_BLOOMING`

### won't work as a sleep pattern

- `PIXEL_FRACTAL`, `DIGITAL_RAIN`: work on the key matrix, so they need each key's led listed in the rgb layout (`"matrix"` entries), which it doesn't have. `DIGITAL_RAIN` also needs `RGB_MATRIX_FRAMEBUFFER_EFFECTS`.
- `TYPING_HEATMAP` and the reactive and splash effects (`SOLID_REACTIVE*`, `SPLASH`, `MULTISPLASH`, `SOLID_SPLASH`, `SOLID_MULTISPLASH`): they light up on key presses, and any key press wakes the board.
- `ALPHAS_MODS`: a still colour split between alpha and modifier leds by their flags; every led here is flagged as a modifier, so it's one solid colour.
- `SOLID_COLOR`: the awake mode.

QMK's `docs/features/rgb_matrix.md` in the repo root describes each one, and the code is in `quantum/rgb_matrix/animations/`.

## adding a custom pattern

Custom effects go in `rgb_matrix_user.inc`, one `RGB_MATRIX_EFFECT(<name>)` each, and become `RGB_MATRIX_CUSTOM_<name>`. The sleep sparkle there is the example to copy. Two things that are easy to miss:

- QMK draws an effect in chunks over several loop passes (`params->iter`, `RGB_MATRIX_USE_LIMITS`): set only the leds between `led_min` and `led_max` on each call, do once-a-frame work when `params->iter == 0`, and end with `return rgb_matrix_check_finished_leds(led_max);`.
- On a split, each half only draws its own leds. `led_min`/`led_max` are already limited to them, and the right half's start at 133.

## not covered here

- there's no key to switch patterns yet; the pattern is picked at build time
- built-ins enabled here also join the awake mode cycle if an `RM_NEXT` key is ever added
