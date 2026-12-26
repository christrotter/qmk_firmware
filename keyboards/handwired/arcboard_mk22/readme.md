# handwired/arcboard_mk22
After the failure of mk20, and mk21, we're finally at mk22 - success! \o/


<a href="https://i.imgur.com/hlrUcTA.jpeg"><img src="https://i.imgur.com/hlrUcTA.jpeg" width="1200"></a>

<a href="https://i.imgur.com/rIiOkai.jpeg"><img src="https://i.imgur.com/rIiOkai.jpeg" width="1200"></a>

<a href="https://i.imgur.com/lX7V2LG.jpeg"><img src="https://i.imgur.com/lX7V2LG.jpeg" width="1200"></a>

See Imgur gallery for more pics: [mk22 Imgur gallery](https://imgur.com/a/RaC9AYa)

How the keys, encoders and lights are configured (factory defaults, your configuration and app profiles), and what to do when something goes wrong: [`configuring-the-keyboard.md`](configuring-the-keyboard.md).

Yes, I know the left LCD is broken.  It's important to show real life.  I maybe dropped it a few months ago - replacement on the way.

# Learnings
There are so many improvements it's hard to know where to start.  Things I learned?
- Custom FFC design (wrote a how-to on this, see below)
- STM32 board design & troubleshooting
- Surface modeling in Fusion
- Foaming TPU: we have Grifiti Fat Mat at home
- Haptic feedback is pretty great
- The order to design things in (and the order NOT to)
- The power of LLMs to help w. QMK customization & performance improvement
- Continuing to develop 'how to design for print'; no hot-melt inserts at all in this build!

# Features
Each side has...
- 4x6 + 5 thumb keys w. leds (Cyboard pcbs)
- 3x paddle keys (custom pcb)
- trackball (PMW3360 w. custom pcb)
- dpad (5-way switch) w. leds (custom pcb)
- 2x top encoders w. leds (custom pcb) & soft TPU covers
- 1x large ring encoder w. leds (custom pcbs) & soft TPU cover
- four-fin indicator array (custom pcb, 16 leds)
- USB-C connectivity for main and split (split connectors angled inward; Aliexpress pcbs)
- STM32F407 mcu w. 16mb SPI flash, handedness switch, protection circuits, PAM8302 DAC amp, DRV2605L haptic driver, LSE for RTC, level shifter for WS2812 signal
- LRA haptic motor
- piezo w. tuned Heimholz resonator chamber
- CR2032 battery holder (keep RTC time)
- ST7789 IPS screen
- UI w. qmk-hid-host integration
- Foaming TPU palm rest & feet
- led panel for wing illumination
- available limit switch input
- SWD debug and I2C ports broken out
- onboard & remote boot/reset buttons
- trackball eject button
- single FFC to rule them all (60p connector on mainboard)
- JST-PHD connectors for USB and bottom shell harness
- FKcaps custom XDA shine-through (thumbs are 1.5U; for the curious about switches, I use silent pink for most keys, and box white for some shortcut keys)

# Links
- [Build journal, part1](https://docs.google.com/document/d/1yYdNSWEpefUsuglO4ZzcITcItB_Wx3liXkT57BLO2Ac/edit?usp=sharing)
- [Build journal, part2](https://docs.google.com/document/d/1esyd7Qbyyhlei72LNfJ0eVePSA10_qrCGlkibZSVoIk/edit?usp=sharing) (b/c Google Docs maxes out at 500mb)
- [mk22 Imgur gallery](https://imgur.com/a/RaC9AYa)
- [Print list](https://docs.google.com/document/d/19vgn_IOVY2ncgV_MKY-XW2Omr_Vd-NVtJHTEubr_N-U/edit?tab=t.0)
- [How to design a custom FFC/FPC](https://docs.google.com/document/d/1AaeZN3C4SzMbZbiK-B96kASK0Lhcgzr27FD6T2ESAdA/edit?usp=sharing)
- [Fingerpunch Discord build thread](https://discord.com/channels/939959680611020840/1444112464835907695)
- [AppSense code - fork from zzeneg](https://github.com/christrotter/qmk-hid-host)
- [mk22's mainboard](https://github.com/christrotter/arcboard-stm32-mk2)
- [mk22's FFC](https://github.com/christrotter/arcboard-mk22-ffc)
- [Encoder ring led pcb](https://github.com/christrotter/mk22-ring-led-pcb)
- [Indicator fin led pcb](https://github.com/christrotter/para-led-ogram)
- [Top encoder pcb](https://github.com/christrotter/top-encoder-pcb)
- [Ring encoder pcb](https://github.com/christrotter/mouse-encoder-pcb)
- [LCD to FFC adapter](https://github.com/christrotter/lcd-adapter-pcb)
- [Paddle pcb](https://github.com/christrotter/multi-paddle-pcb)
- [PMW pcb - fork from Charybdis](https://github.com/christrotter/charybdis-pmw-3360-sensor-pcb/tree/arcboarding)
- [Dpad pcb](https://github.com/christrotter/led-pad)
- [Cyboard column pcbs](https://cyboard.digital/products/dactyl-flex-pcbs)

## Other reading
- [mk20 github](https://github.com/christrotter/qmk_firmware/tree/arcboard-series/keyboards/handwired/arcboard_mk20)
- [More google docs](https://docs.google.com/document/d/1714zAB5GvLr3M8TnRpMvAdutThKMioJDGraUgG2VCB4/edit?usp=sharing)

# Q & A

## Q01. Why build this?

I'm working through fibromyalgia (chronic pain/neurological symptoms), and part of the journey has been adapting to losing the ability to use a normal mouse and keyboard.  I work in software, so that is challenging.  The keyboard layout you see here allows me to keep my hands at rest for both typing and mousing.
Additionally, I had to give up hobbies like home renos, furniture building, hobby machinist stuff, welding, etc, so building the tools to help me keep working gives me an outlet for creativity and making things.  As a bonus, hopefully these projects can either directly or indirectly benefit others.

---

## Q02. Why a giant FFC?

Two major constraints led me to create the large FFC.  First, hand soldering was getting to be too much for me.  Second, using off-the-shelf FFC cables was a total disaster on mk20.

The outcome of the FFC is that, once you've got it cabled up to the endpoints, case assembly & disassembly becomes a breeze.

---

## Q03. How much did this cost?

Rough pricing is you could do this for $1200CAD and have enough parts/material/pcbs for two sets of boards (and spare parts) -> b/c pcb manufacturers usually have a minimum order size of 5.  So that's a raw materials cost of $600CAD...nevermind print time, assembly, testing, shipping, etc.

---

## Q04. Hypothetically, how would one build this?

The biggest impediment here is that there are a lot of custom pcbs, including an FFC/FPC.  Maybe also that there are 53+ individual designs to print, handle mirroring, etc.

Uh... yeah there's a lot going on.  If someone's serious about building it, I'll do a writeup.

---

## Q05. Build one for me, please!  How much would you charge?

I would have to charge $2500CAD to make it worthwhile.  Some thoughts to noodle on.

- Very very few people would pay even $500CAD for a keyboard...
- The per-unit raw materials cost is at least $600CAD.
- As soon as my income from Fusion is over $1500CAD I have to buy it, and it is $1500/yr.
- I only have one 3D printer, and it takes a week or two of solid printing.
- See q01.

---

## Q06. Foaming TPU, you say?

Siraya tech flex TPU: https://siraya.tech/pages/siraya-tech-tpu-air-user-manual

Use the provided 260C template (they now have a 270c template)
- change nozzle temp to 270c
- set perimeter generator to arachne
- extrusion multiplier: 0.50 produces very soft prints

Use these print and design configs:
- 10mm thickness
- 7mm fillet
- 10% infill
- 2 perimeters
- 5 top layers, 3-4 bottom layers
- support offset of 0.25mm

Drying
70C, TPU setting, 12 hours.  Docs say 4-6hrs at 70-80C, but Burkfers comments that most driers max out at 70C (as does mine, the Eibos Polyphemus) and also check temp at the heater, not inside the chamber.  So chamber temps are more like 60C probably.  You can get around this by simply drying for longer.

[Journal has more deets.](https://docs.google.com/document/d/1yYdNSWEpefUsuglO4ZzcITcItB_Wx3liXkT57BLO2Ac/edit?tab=t.0)

---

## Q06. That's a lot of leds...how much power do you pull?

Glad you asked - the board pulls 0.850-0.950A in normal usage, so you'd need a powered USB hub to run it.

# LLM-generated notes

## audio
Each half has a PAM8302 amp driving a piezo, using QMK's `dac_basic` audio driver (`AUDIO_ENABLE` is set in the keymap's `rules.mk`).

| MCU pin | Net       | Goes to                                     |
|---------|-----------|---------------------------------------------|
| A4      | `AMP_IN+` | amp IN+ (DAC1 ch1)                          |
| A5      | `AMP_IN-` | amp IN- (DAC1 ch2, inverted)                |
| A6      | `AMP_SD`  | amp SD#, active low                         |
| C7      | `AMP_ON`  | TPS22918 load switch, feeds the amp's VDD   |

- pins are in `config.h`; the DAC + TIM6/TIM7/TIM8 GPT setup is in `halconf.h` / `mcuconf.h`
- the audio core holds SD# (A6) low and only wakes the amp while a sound is playing
- C7 is switched on in the keymap's `piezo.c` (`keyboard_pre_init_user`), so the amp has power before `audio_init()` runs
- the startup chime lives in the keymap's `piezo.c`, not QMK's `STARTUP_SONG` (that's set to `NO_SOUND` in the keymap's `config.h`).
  QMK plays `STARTUP_SONG` at boot, so resetting/flashing just the master would leave the still-running slave silent.
  instead both halves chime together whenever the slave connects or reconnects: the master polls the slave every
  `PIEZO_LINK_POLL_MS` (250ms) with a `RPC_ID_USER_PIEZO_SYNC` split transaction, and they chime if either half has
  booted (or the master saw the link drop) since they last chimed. a lone half doesn't chime.
  the sync carries a delay and each half schedules its voice that far from its own end of it, so they start within the
  transfer time of each other: at boot the delay runs to the shared start of the startup sequence (see Display), so the
  chime lands with the screen and lights; on a reconnect it's `PIEZO_CHIME_LEAD_MS` (20ms). the slave plays from
  `matrix_slave_scan_user`, not from the sync handler, which runs on the serial thread.
  the chime is a duet: the master plays the melody and the slave the harmony.
  songs live in the keymap's `piezo_songs.h`; `songs.md` covers writing them, and `song_tool.py` checks/previews them.
  both halves need the same firmware for this to work, so flash both after changing it
- volume: lower `AUDIO_DAC_SAMPLE_MAX` (default `4095U`)


# haptic
Each half has a DRV2605L driving a Vybronics VG0832012 LRA (1.8 Vrms, 235 Hz), or an ERM coin motor when it's set to that (`haptic_motor`, in Arc Host's haptic settings; 5.50.0, `haptics.md`), using QMK's `drv2605l` haptic driver (`HAPTIC_ENABLE` is set in the keymap's `rules.mk`).

| MCU pin | Net          | Goes to                                                 |
|---------|--------------|---------------------------------------------------------|
| B10     | `I2C_SCL`    | DRV2605L SCL (I2C2)                                     |
| B11     | `I2C_SDA`    | DRV2605L SDA (I2C2)                                     |
| C8      | `HAPTIC_ON`  | TPS22918 load switch, feeds the DRV2605L's VDD and EN   |
| D14     | `HAPTIC_PWM` | DRV2605L IN/TRIG                                        |

- pins and the motor tuning (LRA and ERM) are in `config.h`; I2C2 is enabled in `halconf.h` / `mcuconf.h`, with its rx dma moved to DMA1 stream 3 (stream 2 is the ws2812's)
- C8 is switched on in `keyboard_pre_init_kb` (`arcboard_mk22.c`), so the DRV2605L has power before `haptic_init()` sets it up over i2c
  - first it's held off for `HAPTIC_POWER_OFF_MS` (100ms) with SDA/SCL driven low. the i2c pull-ups (R4/R7) are on the always-on +3V3, so with only C8 low the DRV2605L stays half-powered through the bus and doesn't reset: after a soft reset (`EE_CLR`) the right half's came back stuck in mode 0x03, ignoring writes, until the board was unplugged. 50ms was the shortest tested that worked; 800ms with the lines left high didn't (see `haptic-issue-24.md`)
- debugging the DRV2605L by reading its registers onto the config screen (status, mode, write canary, power-cycle sweeps): `drv2605l-debugging.md`
  - not `HAPTIC_ENABLE_PIN`: the core only drives that pin after initialising the driver, and toggling it would wipe the DRV2605L's config
- D14 is held low; the driver runs the DRV2605L in internal trigger mode, so IN/TRIG isn't used
- `keyboard_post_init_kb` aborts the auto-calibration `drv2605l_init()` starts (standby, then back to internal trigger)
  - QMK doesn't wait for it to finish; left to run it fails (`DIAG_RESULT` set) and that half won't play, but split sync traffic happened to cut it short on the slave, so only the master was silent
- `SPLIT_HAPTIC_ENABLE` is on, so `haptic_play()` on the master also fires the slave; the keymap doesn't call it since 5.0.0 (below), so all that transaction still carries is core's haptic config
- the keymap's `haptics.c` replaces `get_haptic_enabled_key` and plays each event itself, with the effect of the device it came from: the ring encoder, the upper or lower top encoder, or the keys (combos too). the four effects are `HAPTIC_RING_EFFECT`, `HAPTIC_TOP_UPPER_EFFECT`, `HAPTIC_TOP_LOWER_EFFECT` and `HAPTIC_KEYS_EFFECT` in the keymap's `config.h` until changed on the config screen's haptic tab, which saves them per half in the eeprom's user datablock (`user_eeprom_t` in `keymap.h`, where 0 means the `config.h` default), and both halves' encoders share them. which encoder index is which is `ENCODER_INDEX_*` in the keyboard `config.h`
- with `HAPTICS_PER_HALF` (keymap `config.h`), only the half a key or encoder is on buzzes: the master pulses its own DRV2605L for its own keys, and for the slave's sends the effect with `RPC_ID_USER_HAPTIC_PLAY` (one byte), which the slave plays from its main loop. that replaced core's `split_haptic_play` (4.6.0 and before), because the slave's end of core's transaction calls `haptic_set_mode()`, which writes its eeprom whenever the effect differs from the last one played, so every switch between two devices with different effects would have been a settings write
- per-key feedback is on key press: the timing is `HAPTIC_DEFAULT_FEEDBACK` in the keymap's `config.h`, re-applied every boot by the keymap's `haptics.c`
- the DRV2605L's power-on alert is skipped (`DRV2605L_GREETING` in the keymap's `config.h`)
- strength is `DRV2605L_V_RMS` / `DRV2605L_V_PEAK` in the keymap's `config.h` (overriding the motor's max from the keyboard `config.h`); lower = softer
- the keymap's `haptics.md` covers every setting worth trying (effect, timing, quiet keys, strength, braking) and which half needs flashing for each


## display
Each half has a 240x280 ST7789 (SPI1, pins in `config.h`). The bezel rounds its corners off with a 5mm (~43px) radius, so nothing important goes in them. The UI is the keymap's `ui.c`; both halves show the same thing.

The backlight (LCD_BL, B1) is dimmed with 1kHz pwm from TIM1's complementary channel 3 (TIM1_CH3N, AF1), set up in `display_backlight.c`; B1's other timers, TIM3 and TIM8, are taken by the ws2812s and audio. `UI_BACKLIGHT_LEVEL` in the keymap's `config.h` sets the awake brightness (0-1000).

Every whole-screen change (startup to normal, normal to and from config, the flashing screen) fades: the backlight fades out over `UI_FADE_MS` (400ms) while the old screen keeps updating, the new screen is drawn whole while it's dark, then it fades back in over the same time. That hides the ~25ms full-screen draw. Sleep and wake still switch the backlight straight off and on.

- startup screen (firmware version, QMK logo, keyboard name), faded in on every boot or reset, until the split link is up (unless the master started alone, below) and for at least `UI_STARTUP_SCREEN_MS` (2s) from the shared start. meanwhile the keyboard charges up: the n, h, y and top key rows, then the indicator fins from the layer fin to the mouse fin, each fading in after the one before over an even share of `UI_STARTUP_SCREEN_MS` (250ms each at 2s), so the last fin is lit just as the startup screen starts to fade out, in its step of an eight-step gradient through the sparkle palette (`set_startup_leds` in `rgb_ledmaps.c`, at `KEYS_BRIGHTNESS_STARTUP` and `FIN_BRIGHTNESS_STARTUP`). all of it fades out with the startup screen, and the keys and fins then go back to their normal colours. the thumbs, ring, encoders, dpad and panel show their normal colours throughout. both halves start the sequence (screen fade in, charge up, chime) at the same moment, so they stay in step even when one finishes its init later: until then the screen stays dark and the key rows and fins unlit. the master picks the start once it first reaches the slave, `UI_STARTUP_LEAD_MS` (150ms) later, and sends it as "ms from now" in the ui sync, resending every 33ms until the slave has it. it's relative rather than in qmk's sync timer because that only reaches the slave every 500ms, and a freshly booted slave's is wrong until it does. if the master hasn't reached the slave by `UI_STARTUP_WAIT_MS` (1s) after boot it starts alone, so that's the most this adds; a master that starts alone doesn't hold the startup screen for the link, so it fades to the normal layout after `UI_STARTUP_SCREEN_MS` and plays its melody alone (both halves still chime when the slave connects); a slave that hears nothing starts alone after twice that. a slave that boots while the master is already running (a cable re-plug) starts as soon as it hears from it. it then fades into the normal layout:
  - app (from appsense) | layer: the highest active layer, leaving out the mouse layer (like the layer fin); `_APP` shows the app profile's label
  - `MOUSE LOCK` | `DRAGSCROLL`, inverted while on
  - middle panel: bongocat (a paw comes down on every key press, alternating) or a colour sparkle (random cells around a drifting hue, or from a palette, faster as you type); `UI_MODE` (on `_MGMT`, F position) cycles it
    - while the menu-bar app's Build & Flash runs a flash, both halves' panel shows diagonal yellow and black construction stripes instead (`panel_flash_stripes`, `UI_FLASH_STRIPE_*` in the keymap's `config.h`), wiped in 12 rows a frame and then still, with the clock hidden, until the walkthrough is over. the host turns it on and off (`_FIRMWARE` `FW_FLASH_RUN`, `firmware.c`) and the master syncs it in the ui sync; `build-and-flash.md`, "The flash run"
    - `UI_PALETTE` (on `_MGMT`, R position) cycles the sparkle's palette (rainbow, blue/purple/red, red/green/blue, red/white/blue, reds, blues, greens, blue/grey); the new one sparkles in quickly. the choice is saved to the eeprom's user datablock (`user_eeprom_t` in the keymap's `keymap.h`) on both halves (the slave saves what the master syncs), so it survives reboots whichever half is plugged in; `UI_SPARKLE_PALETTE` is the default after an eeprom reset
    - the master also sends the palette to qmk-hid-host as a `_PALETTE` packet (`palette_host_task` in `hid_functionality.c`): on a change, when the host's heartbeat starts, and every `PALETTE_RESEND_HEARTBEATS` (10) heartbeats. the host saves it as `keyboard-palette.json` next to its config, and its menu-bar app can take its colours (the "keyboard palette" theme)
  - scan rate | `APPSENSE`, green while qmk-hid-host's heartbeat is arriving (every 1s); after `UI_HEARTBEAT_TIMEOUT` (2.5s) without one, pulses orange for `UI_APPSENSE_PULSE_TIMEOUT_MS` (5s), then goes solid red. INACTIVE on medium blue while the host sends `_INACTIVE` instead: it sees this board but another is its active one (`multiple-boards.md`, 5.41.0). master only: the slave leaves it blank
- clock (`clock.c`, `CLOCK_ENABLE` in the keymap's `rules.mk`): the slave shows the time over its middle panel, `HH:MM` 24h, or `--:--` until it has been set, white with a 3px rounded black outline (`CLOCK_OUTLINE`), centred over sparkle and hidden over bongocat (which it would cover), in Avenir Next Bold (52px tall digits in equal 49px cells so the time doesn't shift, and a narrower colon, from `graphics/clock-glyphs.h`; only changed characters are redrawn). when the panel is first drawn it goes on opaque, as the panel is still blank; after that any cell that overlaps it is built as one 8x8 block of pixels (cell colour, outline, strokes, from a mask of the clock rebuilt when a character changes) and sent with `qp_viewport`/`qp_pixdata`, so it's still one spi write per cell, and a changed character repaints the cells under it. the no-connection panel hides it. each half's stm32 rtc keeps the time, clocked from its 32.768kHz crystal (lse) and running from its cr2032 on vbat while unplugged, so it's right without qmk-hid-host. qmk-hid-host's time provider sends the mac's local time (`_CLOCK`, `0x09`: year, month, day, weekday, hour, minute, second) 1.5s after it connects and then every minute; the master sets its rtc from it and passes its own rtc time to the slave over `RPC_ID_USER_CLOCK_SYNC`, also whenever the split link comes back. an rtc is only rewritten when it's off by `CLOCK_SYNC_TOLERANCE_S` (2s) or more. both halves keep the time, since either can be the master. the rtc stores local time, so a daylight saving change while the host is away shows an hour off until it's back
  - the rtc setup is keyboard-level: `HAL_USE_RTC` in `halconf.h`, the lse and `STM32_RTCSEL_LSE` in `mcuconf.h`, `STM32_LSECLK` in `board.h`. chibios waits for the lse to start with no timeout before qmk runs, so a half whose crystal won't start stays dark (reflash it from tinyuf2). the time survives reflashing; it's lost when the battery is out while unplugged
- sleep: after `SCREEN_TIMEOUT` (15 min) without input, or straight away on releasing `UI_SLEEP` (on `_MGMT`, S position), the backlights go off and every led sparkles instead (see the rgb section); any input wakes it. `UI_SLEEP` also sends qmk-hid-host a `_SCREENSAVER` packet, and it starts the macos screensaver (the timeout doesn't; macos has its own). `KC_MACLOCK` (on `_NAV`) locks the mac and sleeps the same way, without the screensaver. Every sleep (timeout, `UI_SLEEP` or `KC_MACLOCK`) also sends a `_WLED_SLEEP` packet from the master (`wled_sleep_task`): qmk-hid-host saves the WLED strip's state and twinkles the whole strip in the sparkle palette until the keyboard wakes, then puts it back (the keyboard resends its layer colour, mouse state and drag-scroll state after the wake, since the host ignores them meanwhile). drag-scroll (`DRG_TOG`) also lights WLED: `wled_dragscroll_task` sends a `_WLED_DRAGSCROLL` packet from the master whenever it turns on or off, and qmk-hid-host pulses the strip's dragscroll segment orange while it's on. the master syncs `UI_SLEEP` to the slave, and each half times out on its own from the synced activity timestamps
  - the keymap's `sleep-mode.md` covers the sleep lighting: which pattern, its settings, every QMK effect and whether it works on this board yet, and which half needs flashing for each
- config screen on `UI_CONFIG` (on `_MGMT`, C position): each half's saved settings, flash health, sync failures, scan rate and appsense, on tabs: `GENERAL` (which board this is: this half's USB serial, which half, whether the host uses it, and the other half's serial or `link down`; 5.41.0), `HAPTIC` (an effect for each of the ring, the two top encoders and the keys), `MOUSE` (the trackball cpis) and `DIAG` (`GENERAL`'s lines until 5.41.0). the tab strip is the top row and the version the bottom. the right dpad on `_MGMT` moves an inverted highlight from the tab strip down a tab's lines (a tab with more than fit scrolls); left/right on the strip change tab, and on a line step its setting: the haptic effects (round the DRV2605L's library, played on both halves as they change, saved per half), the three trackball cpis (`R BALL`, `L BALL`, `DRAGSCRL`, live, in the sensor's steps of 100, saved per half in the eeprom's kb block, where 0 means the `config.h` default) and `SPARKLE`, the palette. `UI_CONFIG` again, or leaving `_MGMT`, goes back to the normal layout; other keys do what they normally do. every line and what it should read: `keymaps/christrotter/config-screen.md`
- self-test (keymap `selftest.c`, 5.44.0): at boot and from `DIAG`'s `SELFTEST` line, each half checks its trackball sensor (QMK's init result), its DRV2605L (status register over I2C), the split link, stuck keys and the SPI flash's boot test; a line each on `DIAG`, a red band in place of the panel at boot when one fails, and a line per half on the qmk console from the master, which fetches the other half's over `RPC_ID_USER_FW_SYNC` (by size and tag). settings `SELFTEST_*` in the keymap `config.h`; design in `input-test.md`
- input test (keymap `input_test.c`, the map in `input_map.c`, 5.46.0): from `DIAG`'s `INPUTS` line, and by itself on the boot after a factory wipe (a CCM RAM marker carries it over the host's settings reboot), each half's screen shows a map of that half and lights every key, encoder direction and ball direction as it's used. `pre_process_record_user` drops every record first while it's on, and the keyboard's `kb_ball_report_user` hook empties both balls' reports, so nothing reaches the Mac. A half with every input in shows `THIS HALF` / `INPUTS OK` and plays a short upward trill; both, `ALL` / `INPUTS OK` and the trill as a duet twice as long (5.47.0, `piezo_songs.h`'s `INPUT_OK_*`). It also starts on a board's first boot (the file system's boot 1). Ends at all 94, or by holding any key 3 s, then waits for every key to be up. `claude-tools/render-screen/render.sh input-map` renders the map on the Mac. The master sends the slave its half's map over `RPC_ID_USER_FW_SYNC` (by size and tag); the console gets a line per input. settings `INPUT_TEST_*` in the keymap `config.h`; design in `input-test.md`
- flashing screen (firmware version, then a red band like the firmware mismatch one, DO NOT big over UNPLUG THE CABLE (5.27.4; before that UNPLUG was the big word), and "Flashing"; 5.12.1, before that a download-arrow chip and "Ready to flash") on `QK_BOOT` or the host's `_FIRMWARE` bootloader request, from `shutdown_user()`:
  - on the usb half this blocks: fade out, draw, fade in, then hold
  - the usb half resets into tinyuf2, which leaves the display pins floating and the screen goes dark, so it only holds the screen for `UI_FLASH_SCREEN_MS` (1s) before jumping. keeping it lit through the bootloader would take tinyuf2 driving B14/B1 high, or pull-ups on them
  - the other half keeps running: it's told first, and shows the flashing screen until the usb half comes back, its big words (DO NOT) blinking white and black every `UI_MISMATCH_BLINK_MS`
  - the indicator fins on both halves light up as a four-step gradient through the current sparkle palette, front to back (`set_boot_fins` in `rgb_ledmaps.c`, colours from `ui_palette_step` in `ui.c`, brightness `FIN_BRIGHTNESS_BOOT`). hues blend the short way round and white only desaturates; rainbow goes once round the wheel, and a one-colour palette steps across its sparkle spread. the usb half sets and flushes its own straight from `shutdown_user()`, since its rgb task won't run again, so they stay steady, and they go dark when it jumps; the other half's indicators show them until the usb half comes back, with a wave rolling through them front to back while it waits: each fin pulses once from `FIN_BRIGHTNESS_BOOT_WAVE_MIN` up to `FIN_BRIGHTNESS_BOOT` and back, starting part way through the one in front's pulse, so the wave takes `FIN_BOOT_WAVE_MS` (1.2s); then they all rest dim for `FIN_BOOT_WAVE_PAUSE_MS` (750ms) before the next wave
  - bootmagic and tinyuf2's double-tap reset go straight to the bootloader, without the screen
  - bootmagic: hold the usb half's key while plugging in to enter the bootloader. since 5.12.0 it keeps the settings (`bootmagic_reset_eeprom` does nothing, in `firmware.c`); `EE_CLR` on `_MGMT` clears them. left: Backspace, the first key of the left thumb row (matrix 0,0); right: Space, the first key of the right thumb row (matrix 11,0, `split.bootmagic` in `keyboard.json`)
- the master sends what only it knows (appsense app + heartbeat, mouse lock, panel mode, sparkle palette, the haptic effects, a key press count for bongocat, the config screen with its tab and highlighted line, `UI_SLEEP`, entering the bootloader) to the slave with a `RPC_ID_USER_UI_SYNC` split transaction; wpm goes over `SPLIT_WPM_ENABLE`
- spi writes block the matrix scan (a full-screen fill is ~25ms), so only the one-off screens are drawn whole. after that, only the labels whose value changed are redrawn, text is padded so it overwrites the old value without clearing first, and the panel modes only draw small pieces per frame (the paws, a few sparkle cells)
- build-time settings (colours + invert, default panel, sparkle palette) are the `UI_*` defines in the keymap's `config.h`
- the version line reads `v<version>+<git hash>`, e.g. `v2.7.0+7df46d`: the version is the keyboard's `VERSION` file (semver; `claude-tools/bump-version.sh` bumps it, `release.md` logs each release and says what counts as major, minor or patch), the hash is the first 6 digits of qmk's `QMK_GIT_HASH` (git can look those up; it doesn't show uncommitted changes)
- assets in the keymap's `graphics/` are generated, with no sources committed: VT323 (OFL) at 24px via `qmk painter-make-font-image --no-aa` + `qmk painter-convert-font-image -f mono2`; the logos (`mono4`; the flashing one is the QMK chip with its Ψ swapped for a download arrow) and bongocat (`mono2`, from `keyboards/kbdfans/odin75/lib/bongocat.c` at 2x: its prep frame as the base, plus each paw's up/down cut out of the prep and tap frames, so a key press redraws two small sprites instead of the whole cat) via `qmk painter-convert-graphics`. mono formats get their colours at draw time, so they follow the fg/bg settings. the clock's digits (`clock-glyphs.h`) aren't a qp font: `claude-tools/make-clock-glyphs.py` renders macOS's Avenir Next Bold at the largest size that fits (70px), 1-bit, as row bitmaps that `ui.c` draws as rects or pixel blocks. scaling up VT323 instead was tried and looked ragged


## encoders
Three per half on D8/D9, D10/D11 and D12/D13: two top encoders (`top-encoder-pcb`) and the ring encoder (`mouse-encoder-pcb`).

- each encoder pcb has its own filter: 330R pull-up to 3V3 at the contact, then 10k series into 10nF to GND, and that node goes down the loom
- so the MCU's internal pull-ups are off (`encoder_quadrature_init_pin` in `arcboard_mk22.c`); left on, the ~40k pull-up and the 10k series resistor divided a closed contact's low up to ~0.7V (VIL is ~1V), and loom ground offset from led current plus crosstalk pushed it over - phantom steps
  - side effect: an unplugged encoder's pins float
- each line is ~35-40cm (mainboard + ffc loom) and runs alongside ws2812 data (`LED_KEYS_DI`/`LED_EXT_DI` on the mainboard, `Main_LED_OUT`/`DPAD_DO`/`ENC1_DI` on the loom, which has no ground pour)
- `encoder_driver_task` in `arcboard_mk22.c` replaces QMK's: a pin state only reaches the quadrature decoder once it's held for `ENCODER_FILTER_MS` (keyboard `config.h`, 1) across consecutive scans
- the encoder net names swap between the mainboard and the loom (FFC pins 42-47), and the top encoders' 12-pin FFC reverses pin order while the ring's (VIK) doesn't: the top encoders end up D8/D10 = A, the ring D12 = B, so the ring counts the opposite way


## app profiles

Design, formats and the phased plan are in `app-profiles.md`; this is how the firmware side works (`app_profile.c`, `APP_PROFILE_ENABLE` in the keymap `rules.mk`).

- `_APP` sits just above the base layer and below `_MOUSE`, so held layers still win. Its `keymaps[]`, `encoder_map[]`, `ledmaps[]` and `dpadmaps[]` entries are all transparent; the profile fills it at run time
- qmk-hid-host (or `claude-tools/app-profile-push.swift`) sends a profile as raw HID type `_PROFILE` (`0x0A`): begin (label, colour, entry count), entries (3 per packet: slot, keycode, led colour), commit. The master stages it and answers with an ack (applied, staged, incomplete, unsupported)
- a staged profile goes live only once every key is up (`any_key_down`), so a key held across a swap can't come back up as a different keycode. `_APP` is switched on while the profile has a label or any entry; an empty profile switches it off
- keycodes: `keymap_key_to_keycode` is overridden in `app_profile.c`. For `_APP` it returns the profile's keycode for that matrix position or encoder direction, `KC_TRNS` when unset; every other layer goes through the same lookups as QMK core's version
- leds: the keys', thumbs' and dpads' leds take profile colours (5.10.0 for the keys and thumbs; `layer_stack_color` in `rgb_ledmaps.c` asks `app_profile_key_colour` or `app_profile_dpad_colour` for `_APP`), and the encoders' through `encoder_leds.c`. A key's led is found from its matrix position the way `meeting.c` finds one: `LAYOUT` gives the position its place in the keymap's order and `LEDMAP` puts those places in chain order, as `keyboard.json` gives its leds no matrix positions. The paddles have no leds. The layer fin and WLED use the profile colour through `layer_colour`, or `LAYER_APP_COLOUR` when it has none, and the layer cell shows the profile's label (or `APP`)
- the slave gets the label, colour and dpad colours from the master over `RPC_ID_USER_APP_SYNC`, its encoders' colours over `RPC_ID_USER_APP_ENC_SYNC` and its keys' and thumbs' over `RPC_ID_USER_APP_KEY_SYNC` (two of them, 15 leds each, as 29 don't fit one 32-byte rpc), on a change (looked at every 64 housekeeping passes, ~16ms), again every `APP_PROFILE_SYNC_MS` (1s), and `APP_PROFILE_SYNC_RETRY_MS` (100ms) after a failed send
- the profile stays when the host goes away
- the keymap's custom keycodes are listed in `CUSTOM_KEYCODE_LIST` (`keymap.h`), which numbers them from `SAFE_RANGE`; `app_profile.c` reports each one's name and number when the host asks (`KEYCODE`, `0x06`), so profiles can use them by name. these are the keyboard actions, C that reaches into the keyboard; every other keycode of the keymap's (`HOME_E`, `REC_33_LEFT`, `KC_YAY`, `MAGIPLAY`, ...) is layers.json's `keycodes` (custom-keycodes.md, 5.27.0): gen-layers.py writes the single ones as #defines into `factory_keycodes.h` and the text, macros and tap / holds into `layers.c`, numbered from `CUSTOM_BASE` after the actions, which `custom_keycodes.c` runs (a tap / hold through qmk's tap dance, a macro a step a housekeeping pass), with a `layers.bin`'s keycode section over them. the tapping term, one-shot timeout and hold mode are settings in the user datablock (`user_eeprom_t`), 0 their `config.h` default
- the config screen's `APPSENSE on …` line shows the profile's label, or `-` without one

## layers overlay

Design and formats are in `layers-overlay.md`, and the user's guide in `configuring-the-keyboard.md`; this is the firmware side (`layers_overlay.c`, `LAYERS_OVERLAY_ENABLE` in the keymap `rules.mk`, needing `APP_PROFILE_ENABLE` and `STORAGE_ENABLE`).

- the user's layer changes live in `/host/layers.bin` on each half's SPI flash, built by qmk-hid-host from `layers-overlay.json`; the compiled layers (`layers.json`) are the factory defaults under them
- each half loads it on the file thread when the file system mounts (about 5 s after power-up) and whenever the host or the other half writes or deletes it (`storage_file_changed_user`, a weak hook in `storage_files.c`); the main loop swaps it in, on the master once every key is up
- it's ignored when its layout id (a hash of the layers, custom keycodes and qmk's keycode ranges) isn't this firmware's, when it's damaged, or when it would leave no key that is `QK_BOOT` or reaches `_MGMT`. Holding the USB half's second thumb key while plugging in (safe start, `LAYERS_OVERLAY_SAFE_*`) ignores it until the next power-up
- keycodes go through `app_profile.c`'s `keymap_key_to_keycode` (every layer but `_APP`), colours through `layer_stack_color` in `rgb_ledmaps.c`; both look up a bit per cell
- the host asks over raw HID `_LAYERS` (`0x10`) for the overlay's status and each layer's name (`layer_enum_names[]`, generated by `gen-layers.py`)
- live edits (5.21.0, `live-layer-edits.md`): the host can also send a save's changed cells as a batch (`_LAYERS` `0x03`-`0x05`), which the master writes over the file in use once every key is up and sends to the other half (its led cells, over `RPC_ID_USER_FW_SYNC`, told from the identity swap by size: qmk's 32 split transactions are all taken). Each half keeps its batches in RAM and writes them again over every new file until it has applied a `layers.bin` that has them; the master resends every `LAYERS_LIVE_SYNC_MS` (2 s) until the other half has. `claude-tools/layers-live.swift` sends one

## build & flash

Design, the checks and the order of work are in `build-and-flash.md`; this is the firmware side (`firmware.c`, `settings_schema.c`, 5.12.0).

- each half takes a crc-32 (zlib's) of its own image after boot, 1 KB a housekeeping pass: the linker's `__flash0_base__` to `__flash0_free__`, the code plus the `.data` it's loaded with, which is exactly what the `.uf2` writes. so the host can tell which archived build a half runs without anything baked in at build time
- the master swaps version, image length and crc, the split fingerprint and qmk's hash with the other half every `FW_SYNC_MS` (1 s) over `RPC_ID_USER_FW_SYNC`. halves on different builds show a red band in place of the panel: FIRMWARE / MISMATCH (blinking) / FLASH THIS HALF (the older version), FLASH OTHER HALF, or FLASH BOTH HALVES (same version, different images). it stays until they match. the no-connection panel also says `CABLE? FW MISMATCH?`, since halves whose split link changed can't talk at all
- raw hid `_FIRMWARE` (`0x11`), answered by the master: either half's identity, the settings schema, reading and writing this half's settings (raw bytes at an eeprom offset), a reboot and the bootloader. a write, reboot or the bootloader needs a 4-byte key in the request, and the reboot or jump waits 50 ms so the reply gets out first. packet layouts are in `firmware.c`
- the settings schema lists every saved byte by name, offset, size and format; asserts stop the build when qmk or the keymap adds one that isn't listed. qmk's fields' formats are crcs of their typedefs (and, for rgb_matrix, of which effects are enabled), worked out by `build_info.py` on every compile, so a qmk update that changes one is seen by the flash
- `build.sh` runs `build-checks.py` around the compile and keeps each build's `.elf` and a sidecar `.json` in the firmware history

## meeting keys

Design, the per-app methods and the packet format are in `meeting-controls.md`; this is the firmware side (`meeting.c`, `MEETING_ENABLE` in the keymap `rules.mk`).

- `MTG_MIC` and `MTG_CAM` (on `_QWERTY`, right top row after `KC_MACSHOT`) send raw HID `_MEETING` (`0x0E`) type 1 or 2 from the master. qmk-hid-host finds the live Zoom, Teams, Slack or Meet call and toggles its mic or camera, whichever app is focused
- the host reports the meeting's state as `_MEETING` type 0 (`[mic][cam][app]`, 0 unknown, 1 off, 2 live) on a change and every 2 s; the master forgets it after `MEETING_STATE_TIMEOUT_MS` (5 s) without one, checked every 64 housekeeping passes
- leds: while the state is known, each key's led is `MEETING_OFF_COLOUR` (red: muted, camera off) or `MEETING_LIVE_COLOUR` (green) at `MEETING_BRIGHTNESS`, breathing down `MEETING_PULSE_DEPTH` percent (30) and back every `MEETING_PULSE_MS` (2 s), timed off `g_rgb_timer`, drawn over the ledmap (`meeting_leds`, called from `rgb_matrix_indicators_user`); otherwise `MEETING_IDLE_COLOUR` (white) at `MEETING_IDLE_BRIGHTNESS` (a quarter of `MEETING_BRIGHTNESS`), which is also what a stopped host looks like. on another layer that covers the key, the ledmap shows. the led follows the keycode: `meeting_post_init` finds each key's position on `_QWERTY` and its led, and the led is only coloured while the layers showing still resolve to that keycode there
- a key's led isn't in `g_led_config.matrix_co`: `keyboard.json` gives no led a matrix position, so that table is all `NO_LED`. it's found as the ledmaps find it, from the `LAYOUT` macro (matrix position to layout argument) and `LEDMAP` (layout argument to chain order); any new per-key led code needs the same
- the slave gets the state in the ui sync (`ui_state_t.meeting`), since either half can be the master


## spi flash storage

Design and phases are in `keyboard-files.md`. So far: a boot self-test (`storage.c`), then LittleFS on its own thread (`storage_fs.c`), both over the chip commands in `storage_flash.c`. `STORAGE_ENABLE` in the keyboard `rules.mk`; settings in the keyboard `config.h`.

- each half has a W25Q128JV (16 MB) on spi1, shared with the display and the trackball; chip select is `PB0` (U14 on the mainboard schematic). the board's default pull-up keeps it deselected until first use. `backing_store_init` (`storage_eeprom.c`), where qmk's boot read of the settings starts, also drives the trackball's (`E8`) and display's (`C4`) chip selects high, since neither has a pull-up and their drivers only set them up later (issue 35, 5.7.1)
- `STORAGE_TEST_DELAY_MS` (5 s) after boot, `storage_task` (from `housekeeping_task_kb`, both halves) reads the jedec id, erases the last 4 KB sector, checks it reads blank, writes a 256-byte pattern that changes every boot, and reads it back. each step is one short spi transaction; while the chip is busy the task only reads its status every `STORAGE_POLL_MS`, so the main loop never waits on it (estimated ~0 scans, for a ~50 ms window once per boot)
- if the display or trackball has the bus at that moment, the step is retried on the next pass
- the config screen's `FLASH` line shows `testing`, `ok <erase ms>`, or what went wrong: `id <hex>` (wrong or no chip), `stuck busy`, `erase slow`, `not blank`, `write slow`, `verify bad`
- once the self-test passes, `storage_fs_start` starts a ChibiOS thread for LittleFS (`littlefs/`, an unmodified v2.11.3; see its `README.md`). ChibiOS doesn't time-slice equal priorities here and QMK's main loop never sleeps, so the thread runs one priority above the main loop and sleeps almost all the time: 1 ms at a time while the chip is busy, `STORAGE_FS_PAGE_GAP_MS` after each 256-byte page it writes. the main loop only loses those short wake-ups (estimated ~0 scans; checked with `SCANS` on the config screen)
- the thread calls nothing from QMK except the spi driver, and the main loop only reads its volatile status. every buffer it hands to spi is static in main ram, not ccm, because spi uses dma
- LittleFS gets the first `STORAGE_FS_BLOCKS` (1024) 4 KB sectors, 4 MB. a chip that won't mount is formatted (first boot). each mount counts itself in `/sys/boots`, then writes and reads back an 8 KB `/sys/test`
- the host's files live in `/host` and travel over raw HID `_FILES` (`0x0C`), forwarded by the keymap's `raw_hid_receive` to `storage_hid_receive`. the main loop copies each request into a one-packet mailbox and wakes the thread; `storage_files.c` does the work on the thread and leaves a reply, which `storage_fs_task` sends from the main loop, so usb is never touched from the thread. the keyboard repeats its last reply when a request id comes again, so the host can always resend. packet layout, the write/commit/version scheme and its power-cut recovery are in `keyboard-files.md`; `claude-tools/keyboard-files.swift` drives it from the terminal
- both halves keep the host's files: the half with USB copies each file that differs to or from the other half (newer host mtime wins) over `RPC_ID_KB_STORAGE`, using the same file protocol (`storage_replicate.c`, `storage_split.c`), 2 s after a host change, every minute, and 10 s after a failed try. the main loop sends one RPC per `STORAGE_SPLIT_RPC_MS` (10 ms) while copying; details in `keyboard-files.md`
- a host sync shows on the board (keymap `sync_ui.c`): the host sends `SYNC_BEGIN` with the bytes it will push and pull and `SYNC_END` when it's done, `storage_fs.c` counts the bytes moved (the copy to the other half runs afterwards, off the bar, since 4.1.0), and the fins become one orange progress bar, front to back, paced by time as well as bytes (at least `SYNC_MIN_MS`, 2 s): the fin filling blinks 250 ms on/off, filled fins breathe, done pulses and fades, a failure flashes red for 3 s. the master works it out and sends phase, fins filled and fail count in the ui sync. the slave's row C is a message area (`SYNCING...`, `SYNC FAILED`, `SYNCFAILS n`, cleared after 3 good syncs) in place of its scan count; `SYNC FAILED` fills the row like a lost appsense, pulsing orange while the fins flash and then solid red; the config screen has a `SYNCFAILS` line. settings in the keymap `config.h` (`SYNC_*`)
- settings can live on the spi flash instead of the mcu's last flash sector (`STORAGE_EEPROM` in the keyboard `rules.mk`, on since 4.0.0, with how to turn it off in a comment there; `storage_eeprom.c` is a custom wear-leveling backing store at `STORAGE_EEPROM_ADDR`). every chip command takes a lock and only runs on an idle chip, so the main loop's settings and the file thread can share it. the config screen's title says `SPI EEPROM` when it's on. details in `keyboard-files.md`
- a chip that has LittleFS on it but won't mount (three tries) is reported, not formatted; only a chip with no LittleFS at all is formatted by itself, and otherwise only the host's `FORMAT`
- the config screen's `FILES` line: `<boots>b <used>K <write ms>`, `mounting`, `testing`, or the failed step and LittleFS error (`mount -84`)

# Old notes below...
Observe me thrashing to figure this out...getting a from-scratch firmware working is always an adventure.

# mapping out rgb_matrix
Each half has its own WS2812 chain of 133 leds, in this order:

| Segment                    | Count | Left    | Right   |
|----------------------------|-------|---------|---------|
| Main keys (4 rows, 6 cols) | 24    | 0-23    | 133-156 |
| Thumbs                     | 5     | 24-28   | 157-161 |
| Ring                       | 16    | 29-44   | 162-177 |
| Encoder 1                  | 4     | 45-48   | 178-181 |
| Dpad                       | 4     | 49-52   | 182-185 |
| Encoder 2                  | 4     | 53-56   | 186-189 |
| Indicators (4 rows of 4)   | 16    | 57-72   | 190-205 |
| Wing insert w. logo        | 60    | 73-132  | 206-265 |

The right half's leds follow the left's in the global numbering, so right = left + 133.
The logo is two runs of 10 inside the wing insert, at panel offsets 17-26 and 33-42 (0-based). From 5.28.0 the logo and the rest of the panel (its surround) take each layer's colours from `layers.json`'s `panelLeds`, compiled in or from `layers.bin`, down the layer stack like a key led (`rgb_ledmaps.c`'s `panel_colour`); with nothing set they're cyan and white, which shows the base effect.

This is all defined once in `config.h`: `RGB_<SEGMENT>_START` / `RGB_<SEGMENT>_COUNT`, `RGB_LEDS_PER_HALF`, and the `RGB_PANEL_LOGO_*` offsets.
Each start is derived from the previous segment, so changing a count shifts everything after it.

## actually getting rgb_matrix working
Big things to check:
1. config
2. electrical
3. keyboard.json

But first, set up a simple `keyboard.json` config:
```json
    "ws2812": {
        "pin": "C9",
        "driver": "pwm"
    },
    "rgb_matrix": {
        "driver": "ws2812",
        "max_brightness": 90,
        "split_count": [2,2],
        "layout": [
             {"flags": 1, "x": 0, "y": 0},
             {"flags": 1, "x": 0, "y": 0},
             {"flags": 1, "x": 0, "y": 0},
             {"flags": 1, "x": 0, "y": 0},
        ]
    }    
```
And your basic config:
```c
// keyboard/mcuconf.h
#undef STM32_PWM_USE_TIM3 // TIM = timer = driver (i think)
#define STM32_PWM_USE_TIM3 TRUE

// keyboard/config.h
#define WS2812_PIN C9
#define WS2812_PWM_DRIVER PWMD3 // TIM3
#define WS2812_PWM_CHANNEL 4
#define WS2812_PWM_PAL_MODE 2
#define WS2812_PWM_DMA_STREAM STM32_DMA1_STREAM2
#define WS2812_PWM_DMA_CHANNEL 5
```

This is enough to get you lights.

## checking config
Very important to ensure that you are using the right settings for your pin.

1. the pin itself should be using a timer that is not tied up with anything else, or an 'advanced' timer
   1. not all pins can be used for pwm, even if they are pwm-capable in the datasheet!
   2. if you are doing MCU design, very very important to get this right
2. channel is another pin-specific thing, the datasheet will tell you which 'TIM3_CH4' config that pin needs
3. pal-mode == pin alternate mode; if this is wrong, it won't squarewave
4. dma channel and bank/stream are also in the docs

## checking electrical
you can put a scope on the ws2812 output pin, the level-shifter input, the level-shifter output, or the first led in the chain's DI pin - should see squarewave.  if no squarewave, check config.

once you have squarewave...
...do you have power? ground?
Easy to check on an exposed led's legs.

You can have power, ground, and a good led chain electrically, but without squarewave, no light.

You won't get squarewave unless every last single variable is 100% correct.

## keyboard.json
This file requires three things:
1. the split count (how many per side; could be uneven)
2. the matrix layout that includes flags and locations; you write it as 'all leds on left half' -> 'all leds on right half'
3. the total of the split count and the total of the matrix layout must be equal, and each side of the split count must equal `RGB_LEDS_PER_HALF`
   1. the build fails (static assert in `rgb_ledmaps.c`) if the layout length isn't `2 * RGB_LEDS_PER_HALF`
   2. `split_count` itself isn't checked, so keep it in sync by hand

i.e. the full chain above for the left half, then the same for the right half
flag of 1 for keys, 4 for not-keys
I think you can do custom flag numbers?  But i handle most of that logic in the ledmap functions.  maybe that's bad.

Once that's figured out, you should get lights everywhere you expect, on both halves.

## next, the logical flow
The `keyboard.json` stuff just sets the background lighting.  I want all keys to be white unless I specify a colour.

How the leds get updated is via `bool rgb_matrix_indicators_user()` in `keymaps/christrotter/rgb_ledmaps.c`.
Both halves run the same code: each half takes its base index (`0` on the left, `RGB_LEDS_PER_HALF` on the right) and paints its segments relative to that.
The only left/right difference is the indicator bar - the left indicator pcb is mounted rotated 90deg and its chain snakes, so its leds get remapped.

For each side:
1. `set_rgb_ledmap` - keys + thumbs, coloured per layer from `ledmaps[]`
2. `set_rgb_dpadmap` - dpad, coloured per layer from `dpadmaps[]`
3. `set_rgb_range` - static colours for the indicator bars, and the wing insert/logo
3. `encoder_leds_draw` (`encoder_leds.c`) - the ring and the two top encoders (enc1 is the top lower, enc2 the top upper: on the loom each segment's connector carries that encoder's lines), each in its colour per half (the board template's `colours.encoders`, `still`, by slot: `L_RING`, `L_TOP_LOWER` ...; generated into `layers.c`'s `encoder_default_colours`, board-templates.md). After a step, the encoder's top leds (turning up) or bottom leds (turning down) fade in to its up or down colour (the template's `up` and `down`) over `ENCODER_TURN_FADE_IN_MS`, hold until `ENCODER_TURN_LED_MS` after the last step, and fade back over `ENCODER_TURN_FADE_OUT_MS`: a quarter of the ring, half of a top encoder. The up and down sides fade separately, so turning the other way crossfades them. The fades blend rgb between the two colours, timed from `g_rgb_timer` (no timer reads). The sides come from the pcbs: the top encoder pcb chains its leds round a 2x2 square, so chain 0 + 3 and 1 + 2 are the two sides of the wheel (`RGB_ENC_SIDE_A`/`_B`), and the ring led pcb is an arc, so its sides are its first and last four (`RGB_RING_SIDE_A`/`_B`). Which side is the top and which direction is up depend on how each half's encoders are mounted: `LEFT_ENCODER_TOP_A`, `LEFT_ENCODER_UP_CW` and the right's, in the keyboard `config.h`. To set them on the board, turn an encoder up: if the bottom leds light, flip its `TOP_A` bit; if they show the down colour, flip its `UP_CW` bit. Each half reads its own steps from qmk's encoder queue (`encoder_retrieve_events`), so the slave needs nothing over serial. Unlike `set_rgb_range`, white draws as white here. While an app profile is on, it can set any encoder's own colour and its colour for each turn direction (`app_profile_encoder_colour`; `app-profiles.md`, "The profile file"); the master sends the slave its half's three encoders' colours over `RPC_ID_USER_APP_ENC_SYNC` with the profile's view sync, since both don't fit one rpc. Since 5.17.0 each of the three colours (own, ccw turn, cw turn) comes from the layer stack, as a key led's does: the highest active layer that sets it, `_APP`'s from the profile, the others' from the layers overlay (`layers_overlay_encoder_colour`) or `encoder_ledmaps[]` (`layers.json`'s `encoderLeds`). `___t___` goes down a layer, `___o___` is off, and `___b___` or no layer setting it is the template's colour above.
3. TODO: `set_rgb_range` based on layer case
4. `set_indicator_fins` - the 16 indicator leds are four fins of four, each lit as one unit (and explicitly black when off):
   1. layer colour (`LAYER_<name>_COLOUR` for the highest active layer, leaving out the mouse layer since fin 4 shows that)
   2. shift (green) - solid while held or weak, fades out over `ONESHOT_TIMEOUT` while only a oneshot is pending
   3. cmd (purple) - same as shift
   4. mouse layer on (blue) - solid while the automouse is active (moving, mouse key held, toggled), then fades out over the automouse timeout. The master's automouse state is synced to the slave in `kb_config` so both halves fade together

   While the displays sleep (`ui_asleep()` in `ui.c`), the master's `rgb_sleep_task` (`rgb_ledmaps.c`, called from `housekeeping_task_user`) switches the rgb matrix to `SLEEP_RGB_MODE` (keymap `config.h`), with `SLEEP_RGB_HSV` and `SLEEP_RGB_SPEED`, using the `_noeeprom` calls, and puts the previous mode, colour and speed back on waking; none of it is saved to eeprom, so a reset while asleep comes back normal. The slave follows through qmk's own rgb config sync. While the sleep mode is on, `rgb_matrix_indicators_user` blanks the half once (qmk doesn't clear on a mode change, and pixel rain would otherwise leave the awake colours up) and then returns straight away, so the effect owns every led of the half (keys, thumbs, ring, encoders, dpad, fins, panel). The sleep mode can be the custom `SLEEP_SPARKLE`, or one of the built-ins enabled in the keymap `config.h` that don't need real led positions (pixel rain, pixel flow, jellybean raindrops, starlight smooth, starlight dual hue, riverflow; pixel flow and riverflow run along the chain order). It can't be `RGB_MATRIX_DEFAULT_MODE`, since the indicators step aside whenever the sleep mode is on.

   `SLEEP_SPARKLE` (`rgb_matrix_user.inc`, enabled by `RGB_MATRIX_CUSTOM_USER`), the default: a random unlit led starts a twinkle `SLEEP_SPARKLE_PER_SEC` times a second (per half, up to `SLEEP_SPARKLE_MAX_LIT` at once; each half runs its own), easing up to `SLEEP_SPARKLE_BRIGHTNESS` and back down over `SLEEP_SPARKLE_TWINKLE_MS`, in a colour from the display's sparkle palette (`ui_sparkle_colour()`, which shares the panel's drift). The fade runs in float on a smoothstep + ~2.5 gamma curve, and with `SLEEP_SPARKLE_DITHER` each channel is dithered frame to frame between its nearest two steps, since at that brightness there are only ~60 whole steps and the bottom few look like jumps. It's off (`0`, rounding instead): dithering below level 1 flips leds between 0 and 1 and flickers visibly; `keymaps/christrotter/sleep-mode.md` has the details and the trade-off. Like any qmk effect it's drawn in chunks over several loop passes; new twinkles start on the first chunk. Only built with `QUANTUM_PAINTER_ENABLE`, since the sleep state and palette are the display's.

Both helpers take `(start, count)`, not an inclusive end - that's what used to need the mystery `-1`s.

Brightness per segment comes from `KEYS_BRIGHTNESS`, `INDICATOR_BRIGHTNESS_RING` (ring), `DPAD_BRIGHTNESS` (dpad), `FIN_BRIGHTNESS_LAYER` / `FIN_BRIGHTNESS_ONESHOT` / `FIN_BRIGHTNESS_MOUSE` / `FIN_BRIGHTNESS_BOOT` (layer, shift+cmd, automouse and `QK_BOOT` indicator fins), `ENCODER_BRIGHTNESS` (enc1 + enc2), `LOGO_BRIGHTNESS`, and `PANEL_BRIGHTNESS` in `keymaps/christrotter/config.h` - they're user preferences, so they live with the keymap, while the chain layout (hardware) stays in the keyboard `config.h`.

Gotcha: any colour with hue 0 and sat 0 is skipped (meant for black/off), which also catches white. So the white parts of the wing insert show the base effect, not `HSV_WHITE` at `PANEL_BRIGHTNESS`. This is accepted: the skip is also what lets `___t___` leds show the base effect (see issue 3 in `wont-do.md`). To turn a key or dpad led off, use `___o___` (`{254, 255}`) in `ledmaps[]` or `dpadmaps[]`: it's drawn black and, like a colour, stops lower layers showing through. `_QWERTY` uses it for keys with nothing mapped (the left top row's four `_______`, the key under Tab, the right top row's second and third). An upper layer that maps one of those keys needs a colour there, or `___b___` (`{0, 0}`) for the base effect, or it'll be dark on that layer too.

## ledmaps
I had to go back to mk17 to dig up ledmap docs, jeepers.
Also have to remember that for mk20 a lot of improvements were made.

The maps themselves are in `board-templates/arcboard-mk22/template.json` (generated into `layers.c` by `gen-layers.py`; see `factory-layers.md`).
`ledmaps[]` only covers keys + thumbs, `RGB_LEDMAP_PER_HALF` (29) per half.
The `LEDMAP` macro takes colours laid out like the keymap and reorders them into chain order: the left half's 29 entries, then the right half's 29.
The dpad/encoders/ring aren't in the ledmap - they aren't next in line after the keys/thumbs. The dpad has its own `dpadmaps[]` (`DPADMAP` macro, 4 leds per half, left half first) with the same `___t___` inheritance, drawn by `set_rgb_dpadmap`.

`set_rgb_ledmap` turns a global led index into a ledmap index (the local index on the left, `RGB_LEDMAP_PER_HALF` + the local index on the right), and `layer_stack_color` looks that index up through the active layers.
This used to be the hand-tuned `RGB_TOT_IND_L` offset; when that was wrong it read the wrong ledmap entries and the lighting combos made no sense at all.

There's an electrical oddity too - the cyboard led ordering is kinda wacky due to how they routed the traces (b/c 3x6, 4x, 5x, 6x are all possible, so you need to place the connector somewhere that won't get clipped )


Best order of operations:
1. get left half leds sorted for the ledmap
   1. with only a right half printed...this can end up w. mirroring issues - these can be fixed in the LEDMAP layout definition
2. get the indicator leds mapped out
3. at this point the implementation is correct - only counts will mess things up
   1. using left/right flags could really help here...
4. set your segment counts in `config.h`; the build fails if they don't add up to the `keyboard.json` layout
5. flip over to the right half, apply the ledmap and indicators
6. if crazy led colours, check the per-segment counts and the `LEDMAP` ordering



# mapping out the layout
this is always trouble, so let's try to capture the method

starting w. left half ohhhh wups - this is the right half w. left switch b/c broken layout. 
well should provide a pattern anyways.

physical row/col to qmk console output
R,C => r/c 01234567
col1
0,0 => 04: 00000100 => physical position of 0,0 is actually row4, col5
1,0 => 03: 00000100 => physical position of 1,0 is actually row3, col5
2,0 => 02: 00000100 => physical position of 2,0 is actually row2, col5
3,0 => 01: 00000100 => physical position of 3,0 is actually row1, col5

col2
0,1 => 04: 00001000 => physical position of 0,1 is actually row4, col4
1,1 => 03: 00001000 => physical position of 1,1 is actually row3, col4
2,1 => 02: 00001000 => physical position of 2,1 is actually row2, col4
3,1 => 01: 00001000 => physical position of 3,1 is actually row1, col4

col3
0,2 => 04: 00010000 => physical position of 0,2 is actually row4, col3
1,2 => 03: 00010000 => physical position of 1,2 is actually row3, col3
2,2 => 02: 00010000 => physical position of 2,2 is actually row2, col3
3,2 => 01: 00010000 => physical position of 3,2 is actually row1, col3

col4
0,3 => 04: 00100000 => physical position of 0,3 is actually row4, col2
1,3 => 03: 00100000 => physical position of 1,3 is actually row3, col2
2,3 => 02: 00100000 => physical position of 2,3 is actually row2, col2
3,3 => 01: 00100000 => physical position of 3,3 is actually row1, col2

col5
0,4 => 04: 01000000 => physical position of 0,4 is actually row4, col1
1,4 => 03: 01000000 => physical position of 1,4 is actually row3, col1
2,4 => 02: 01000000 => physical position of 2,4 is actually row2, col1
3,4 => 01: 01000000 => physical position of 3,4 is actually row1, col1

col6
0,5 => 04: 10000000 => physical position of 0,5 is actually row4, col0
1,5 => 03: 10000000 => physical position of 1,5 is actually row3, col0
2,5 => 02: 10000000 => physical position of 2,5 is actually row2, col0
3,5 => 01: 10000000 => physical position of 3,5 is actually row1, col0

thumbs
physical layout, 1->5
R,C    r/c 01234567
0,1 => 00: 10000000
0,2 => 00: 01000000
0,3 => 00: 00100000
0,4 => 00: 00010000
0,5 => 00: 00001000

So the only weirdness is that row4 in code is row1 physically.
Row0 is thumbs.

Ahhhh also confusing things is that i have 6 keywell rows on the mcu, but only use 4.

this is what we want...
00 thumbs
04 top row
03 
02 
01 bot row
07 paddle row1
08 paddle row2
09 paddle row3
0A dpad row (10)

0B thumbs (11)
13 0F top row (15)
12 0E (14)
11 0D (13)
0C bot row (12)
12 p1 (18)
13 p2 (19)
14 p3 (20)
15 dpad (21)

combining them to satisfy split matrix; putting into decimal
04 top row
15 top row
03 top-mid row
14 top-mid row
02 bot-mid row
13 bot-mid row
01 bot row
12 bot row
00 thumbs
11 thumbs
07 p1
18 p1
08 p2
19 p2
09 p3
20 p3
10 dpad row
21 dpad row

ok, working.
now, what specific row/col are the paddles...
remember these are hex
right r/c 01234567
L 12(18): 00010000 col03
M 13(19): 00010000 
R 14(20): 00010000
left
L 07: 00010000 col03
M 08: 00010000
R 09: 00010000

Ok, ordering is wonk.
pressing L M R
right: mlr
left: lrm

i suspect that the pcb orientation will play a role here...ugh. right.
electrically:
- paddle pcb is row1,2,3, actually 7,8,9 on ffc/mcu
- so it should just flip things
- why we getting weird ordering
                {"matrix": [7, 3], "x": 0, "y": 10},
                {"matrix": [18, 3], "x": 0, "y": 10},

                {"matrix": [8, 3], "x": 0, "y": 10},
                {"matrix": [19, 3], "x": 0, "y": 10},

                {"matrix": [9, 3], "x": 0, "y": 10},
                {"matrix": [20, 3], "x": 0, "y": 10},
- ohhhhhhhhhhhh b/c
        KC_L, KC_M, KC_R,                               KC_L, KC_M, KC_R,

and dpad; follow the clock from 12; should get same pattern
method:
- press each 'button' on the dpad in the ordering i want to see in ocde
- observe output in qmk console w. matrix debug enabled
- capture output
- re-order keyboard.json accordingly

left
U: 0A: 01000000
R: 0A: 00010000
D: 0A: 00100000
L: 0A: 10000000
P: 0A: 00001000
right
U: 15: 01000000
R: 15: 00010000
D: 15: 00100000
L: 15: 10000000
P: 15: 00001000

dpad ordering is:
1
3
2
0
4