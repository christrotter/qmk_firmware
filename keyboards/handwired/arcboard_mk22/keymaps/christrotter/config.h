// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// keyboard config
// this is how long 'hold for effect' takes; 300 feels way too long, 200 causes too many accidental triggers
#undef TAPPING_TERM
#define TAPPING_TERM 225            // time (in ms) for a tap to become a hold; the default of the tapping_term setting
#define TAP_CHECK TAPPING_TERM
#undef TAPPING_TOGGLE
#define TAPPING_TOGGLE 2
#define ONESHOT_TAP_TOGGLE 2        /* Tapping this number of times holds the key until tapped once again. */

// custom_keycodes.c (custom-keycodes.md): the tapping term, the one-shot timeout and the hold mode are settings in the
// user datablock (user_eeprom_t), which the menu-bar app can write; these are their defaults and the range taken
#define TAPPING_TERM_PER_KEY       // get_tapping_term: the setting (g_tapping_term, DYNAMIC_TAPPING_TERM_ENABLE), or a tap / hold's own term
#define PERMISSIVE_HOLD_PER_KEY    // get_permissive_hold: the hold mode setting, or the mod-tap's own
#define TAPPING_TERM_MIN 50        // ms
#define TAPPING_TERM_MAX 1000      // ms
#define ONESHOT_TIMEOUT_DEFAULT 2000 // ms before a one-shot key is released
#define ONESHOT_TIMEOUT_MIN 250    // ms
#define ONESHOT_TIMEOUT_MAX 10000  // ms
#define HOLD_MODE_DEFAULT HOLD_MODE_VIAL // keycode_section.h: vial (a hold is the key down at the term) or permissive
// qmk reads ONESHOT_TIMEOUT in `#if ONESHOT_TIMEOUT > 0` as well as in code, so it can't simply be a variable: there
// custom_keycodes_runtime is 0 and this is the default, which is above 0; in code it's always true and this is the
// setting. config.h is included in assembly too, where the declarations can't go
#if !defined(__ASSEMBLER__)
#    include <stdbool.h>
#    include <stdint.h>
extern uint16_t   custom_keycodes_oneshot_ms;
extern const bool custom_keycodes_runtime;
#endif
#define ONESHOT_TIMEOUT (custom_keycodes_runtime ? custom_keycodes_oneshot_ms : ONESHOT_TIMEOUT_DEFAULT)
// the behaviours (text, macro, tap / hold): at most this many, the hold mode overrides on mod-taps and layer-taps, and
// the bytes of text and macro steps, the factory's or the layer file's. gen-layers.py says the same; layers_run.c
// puts them in the layout id, so firmware with smaller ones takes a bigger file for other firmware's
#define CUSTOM_KEYCODES_MAX_BEHAVIOURS 64
#define CUSTOM_KEYCODES_MAX_OVERRIDES 16
#define CUSTOM_KEYCODES_MAX_POOL 4096
#define ALT_TAB_TIMEOUT_MS 1000       // ms after the last ALT_TAB/SFT_ALT_TAB press before the held gui is released
#define SUPER_ALT_TAB_TIMEOUT_MS 50   // ms after the last SUP_ALT_TAB press before the held gui is released
#define CUSTOM_KEYCODES

// #if defined(CONSOLE_ENABLE)
//     // Debug flags
//     // #define QUANTUM_PAINTER_DEBUG
// #endif

#define DEBUG_MATRIX_SCAN_RATE // need this to show scan rate on display

// split rpcs: piezo.c's chime sync, ui.c's display state, clock.c's time, what each layer shows (layers_split.c),
// haptics.c's buzz on the slave's motor, and firmware.c's swap of each half's version and image crc (which also carries
// rom_link.c's request to the other half, the self-test's and the input test's). qmk has room for 32 with its own, of
// which 2 are free. a new one needs an entry in build_info.py's RPC_PAYLOADS, or the build stops
#define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_PIEZO_SYNC, RPC_ID_USER_UI_SYNC, RPC_ID_USER_CLOCK_SYNC, RPC_ID_USER_LAYERS, RPC_ID_USER_HAPTIC_PLAY, RPC_ID_USER_FW_SYNC

// rom_link.c: the other half's rom bootloader over the split link (build-and-flash.md); st's an3155 protocol
#define ROM_LINK_BAUD 115200           // the rom bootloader's autobaud; an3155 tops out here
#define ROM_LINK_SETTLE_MS 4500        // master: from its boot to the first flash or probe, so that the startup screen (UI_STARTUP_WAIT_MS + UI_STARTUP_SCREEN_MS and its fades) and the chime are over
#define ROM_LINK_RESET_DELAY_MS 20     // slave: from the rpc to its reset, so its reply gets out first
#define ROM_LINK_BOOT_WAIT_MS 50       // master: from the rpc to the first sync byte (the slave resetting)
#define ROM_LINK_SYNC_WINDOW_MS 3000   // master: how long it keeps sending 0x7f for the bootloader to answer
#define ROM_LINK_SYNC_REPLY_MS 50      // master: how long it waits for an answer to each 0x7f
#define ROM_LINK_ACK_MS 100            // master: for each ack or reply byte after sync
#define ROM_LINK_IO_MS 20              // master: for each write to the usart
#define ROM_LINK_ERASE_MS 12000        // master: for one sector's erase (128 KB: ~2 s, 4 s at most at the bootloader's x8)
#define ROM_LINK_FILE_MS 1000          // master: for each read of the staged image from the file thread
#define ROM_LINK_PROGRESS_BYTES 4096   // master: a progress packet to the host every this many bytes written
// the fast loader (rom_fast.c), which rom_link.c has the rom bootloader put in the other half's ram
#define ROM_LOADER_BAUD 1000000        // its rate: exact on both halves' clocks, and under qmk's own 1.2 Mbaud on this link. 115200 or 0: it stays at the slow one
#define ROM_LOADER_START_MS 20           // from starting it to the first word to it: its crystal takes a few ms
#define ROM_LOADER_SEND_MS 200           // for each request to go out (1 KB at 115200 takes 95 ms)
#define ROM_LOADER_EVENTS_MAX 60         // packets to the host about what went wrong during one flash, so that a bad line can't flood it

// the keymap's eeprom: qmk's user datablock, laid out by user_eeprom_t in keymap.h
#define EECONFIG_USER_DATA_SIZE 16 // bytes; room to grow, since a field added on the end reads as 0 (its default) until set
// stored in the user word when the datablock is set up; a mismatch at boot resets the datablock. it must not be a value
// the user word held before the datablock (the sparkle palette, 0-7), or an older board's would pass as valid
#define EECONFIG_USER_DATA_VERSION 0x41524301

// clock.c: the slave shows the host's time (24h) in the appsense cell, kept in the rtc while the host is away
// the layers' safe start (layers_run.c): holding this key on the half with usb while plugging in runs the template's
// layers, whatever the files and the computer say, until the next power-up. the second thumb key, beside bootmagic's first
#define LAYERS_SAFE_ROW_LEFT 0
#define LAYERS_SAFE_ROW_RIGHT 11
#define LAYERS_SAFE_COL 1
#define CLOCK_SYNC_TOLERANCE_S 2 // seconds the rtc may be off before a sync from the host or master rewrites it
#define SPLIT_WPM_ENABLE // the slave's display shows wpm too

#if defined(POINTING_DEVICE_ENABLE)
    #define ROTATIONAL_TRANSFORM_ANGLE 90
    #define POINTING_DEVICE_INVERT_Y
    #define POINTING_DEVICE_AUTO_MOUSE_ENABLE
    // trackball cpi defaults; right = mouse (+ drag-scroll toggle), left = always scroll. the config screen's dpad changes
    // them at runtime, in steps of 100, saved per half; a saved value wins over these until EE_CLR
    #undef PMW33XX_CPI
    #define PMW33XX_CPI 500
    #undef DRAGSCROLL_CPI
    #define DRAGSCROLL_CPI 100
    #undef LEFT_SCROLL_CPI
    #define LEFT_SCROLL_CPI 100
    #undef LEFT_SCROLL_DIVISOR
    #define LEFT_SCROLL_DIVISOR 8   // sensor counts per scroll step on the left trackball; higher = slower
    #define AUTO_MOUSE_DEFAULT_LAYER 2 // _MOUSE; a number because qmk core expands it without the layer enum. pointing.c checks it
    #define AUTO_MOUSE_DEBOUNCE 25
    // tuning the scroll responsiveness
    #define MOUSEKEY_WHEEL_INTERVAL 1      // Time between wheel movements
    #define MOUSEKEY_WHEEL_DELTA 30          // Wheel movement step size, bigger is more
    #define MOUSEKEY_WHEEL_MAX_SPEED 30     // Maximum number of scroll steps per scroll action
    #define MOUSEKEY_WHEEL_TIME_TO_MAX 0    // Time until maximum scroll speed is reached
#endif

#if defined(AUDIO_ENABLE)
    #define STARTUP_SONG SONG(NO_SOUND) // piezo.c chimes both halves whenever the split link (re)connects
    #define PIEZO_CHIME_LEAD_MS 20 // ms between the master asking for a reconnect chime and both halves starting it; the boot chime follows UI_STARTUP_LEAD_MS instead
#endif

#if defined(HAPTIC_ENABLE)
    // haptics.md explains each of these and what to try
    // what each one plays: a DRV2605L_EFFECT_* name, DRV2605L_EFFECT_CLEAR_SEQUENCE for nothing. the config screen's
    // haptic tab changes them at runtime, saved per half; a saved one wins over these until EE_CLR
    #define HAPTIC_RING_EFFECT DRV2605L_EFFECT_SHARP_CLICK_100      // each step of the ring encoder
    #define HAPTIC_TOP_UPPER_EFFECT DRV2605L_EFFECT_SHARP_CLICK_100 // each step of the upper top encoder
    #define HAPTIC_TOP_LOWER_EFFECT DRV2605L_EFFECT_SHARP_CLICK_100 // each step of the lower top encoder
    #define HAPTIC_KEYS_EFFECT DRV2605L_EFFECT_SHARP_CLICK_100      // every key, and combos
    // when keys buzz, past the bottom layer, until Settings in the menu-bar app saves one (haptic_when): layers and keys
    // can set their own in layers.json (trackball-and-haptics.md, T2), which replaced the NO_HAPTIC_* groups
    #define HAPTIC_DEFAULT_FEEDBACK 0           // 0 on press, 1 on press and release, 2 on release
    #define HAPTIC_DEFAULT_MOTOR KB_HAPTIC_LRA  // the board's motors until the app's settings save one (haptic_motor): KB_HAPTIC_LRA or _ERM
    #define HAPTIC_TRY_MS 30000                 // ms a motor that the app only tries stays in use after the last try
    #define HAPTIC_SETUP_RETRY_MS 1000          // master: ms between tries to give the other half its motor's values
    #define HAPTICS_PER_HALF 1                  // 1 = only the half the key or encoder is on buzzes, 0 = both halves (qmk's default)
    #define DRV2605L_GREETING DRV2605L_EFFECT_CLEAR_SEQUENCE // skip the default 750ms power-on alert, it would buzz over the startup song
    // strength: the keyboard config.h has the lra's max (1.8 Vrms / 1.85 V clamp); lower = softer, keep V_PEAK >= V_RMS
    // #undef DRV2605L_V_RMS
    // #define DRV2605L_V_RMS 1.0               // volts rms, the steady drive level
    // #undef DRV2605L_V_PEAK
    // #define DRV2605L_V_PEAK 1.05             // volts, overdrive clamp; clicks are mostly overdrive, so this sets how hard they hit
    // feel: the drv2605l's closed-loop settings, written at init (these are qmk's defaults)
    #define DRV2605L_FB_BRAKEFACTOR 3           // 0-6 = 1x, 2x, 3x, 4x, 6x, 8x, 16x braking, 7 = none; more = crisper stop, less ring
    #define DRV2605L_FB_LOOPGAIN 1              // 0-3 = low, medium, high, very high; how hard braking chases the back-emf
    #define DRV2605L_STARTUP_BOOST 1            // 1 = higher loop gain while overdriving, for a faster start
#endif

#if defined(QUANTUM_PAINTER_ENABLE)
    #define QUANTUM_PAINTER_SUPPORTS_256_PALETTE TRUE
    #define QUANTUM_PAINTER_SUPPORTS_NATIVE_COLORS TRUE
    #define QUANTUM_PAINTER_NUM_IMAGES 32
    #define SCREEN_TIMEOUT (900 * 1000) // shut off the displays after 15 minutes
    // ui.c
    #define UI_FG_COLOUR HSV_WHITE              // borders + text
    #define UI_BG_COLOUR HSV_BLACK
    #define UI_INVERT_COLOURS 0                 // 1 swaps the two
    #define UI_STARTUP_SCREEN_MS 2000           // the startup screen (qmk logo) stays up at least this long on every boot or reset
    #define UI_STARTUP_LEAD_MS 150             // both halves start the startup sequence (screen, key/fin charge up, chime) this many ms after the master first reaches the slave
    #define UI_STARTUP_WAIT_MS 1000             // ms after boot the master waits for the slave before starting the sequence alone; caps the delay this adds
    #define UI_FADE_MS 400                      // screen changes (startup, config, flashing) fade out over this long, then back in
    #define UI_BACKLIGHT_LEVEL 1000             // display backlight while awake: 0 (off) to 1000 (full), pwm duty in 0.1% steps
    #define UI_NO_LINK_FLASH_MS 750             // slave no-connection panel: question mark blink period
    #define UI_NO_LINK_TIMEOUT_MS 2000          // silence from the other half this long shows that panel
    // ms without a heartbeat before appsense counts as off. qmk-hid-host sends one every 1s, so this allows for one getting lost
    #define UI_HEARTBEAT_TIMEOUT 2500
    #define UI_APPSENSE_PULSE_TIMEOUT_MS 5000   // appsense cell pulses orange this long after losing qmk-hid-host, then stays red
    #define UI_PANEL_DEFAULT UI_PANEL_SPARKLE   // middle panel at boot: UI_PANEL_SPARKLE or _BONGOCAT; UI_MODE cycles it
    // sparkle colours: UI_SPARKLE_RAINBOW (drifts round the hue wheel), _BLUE_PURPLE_RED, _RED_GREEN_BLUE,
    // _RED_WHITE_BLUE, _REDS, _BLUES, _GREENS or _BLUE_GREY. UI_PALETTE cycles them and saves the choice to eeprom, so this
    // only applies after an eeprom reset (EE_CLR)
    #define UI_SPARKLE_PALETTE UI_SPARKLE_RAINBOW
    // while the menu-bar app's Build & Flash runs a flash (the host's _FIRMWARE FW_FLASH_RUN), the middle panel shows
    // diagonal construction stripes instead of sparkle or bongocat, until the whole run is over
    #define UI_FLASH_STRIPE_COLOUR 36, 255, 255 // the stripes' yellow, hsv; between them is black
    #define UI_FLASH_STRIPE_W 14                // px across each stripe, measured along a row
    #define UI_FLASH_STRIPE_ROWS 12             // rows drawn per frame as the stripes go up, so it wipes in top to bottom (~0.4 s) instead of one ~13 ms spi write
#endif

// the self-test (selftest.c, input-test.md): each half checks its chips, the split link and its keys at boot and from
// the config screen's DIAG tab
#define SELFTEST_TASK_PASSES 64       // main loop passes between its checks (~18 ms at 3,500 scans/s), so most passes read no timer
#define SELFTEST_QUIET_MS 500         // ms every key on the half must be up before KEYS passes
#define SELFTEST_KEYS_TIMEOUT_MS 5000 // ms from a run's start: a position closed all that time is reported stuck
#define SELFTEST_LINK_GRACE_MS 10000  // ms from boot before LINK can fail: the link and both halves' image crcs take a few seconds
#define SELFTEST_POLL_MS 500          // master: ms between asks for the other half's results, until they're complete
#define SELFTEST_I2C_TIMEOUT_MS 10    // ms for the haptic driver's status read; a missing chip nacks at once, a stuck bus takes this long
#define USB_SIDE_BAND_MS 20000        // ms from boot the left half says that the cable belongs in the right one, while it has it
#define SELFTEST_BAND_MS 60000        // ms from boot the failure band can show for, unless the config screen is opened first

// the input test (input_test.c, input-test.md): every key, encoder direction and ball direction drawn on each half's
// screen as it's used, with input to the mac off, from DIAG or by itself after a factory wipe
#define INPUT_TEST_BALL_MM 5              // mm of ball surface rolled one way (net) before that direction lights; a resting hand moves less
#define INPUT_TEST_EXIT_HOLD_MS 3000      // ms any one key is held to quit
#define INPUT_TEST_DONE_MS 5000           // ms ALL OK stays up before the test ends by itself
#define INPUT_TEST_SYNC_MS 500            // master: ms between resends of the slave's map while the test is on
#define INPUT_TEST_SLAVE_TIMEOUT_MS 1500  // slave: ms without the master's map before it says the link is down, or ends the test if the link's up
#define INPUT_TEST_CELLS_PER_FRAME 6      // map cells redrawn per frame at most, so a burst of input doesn't stall a scan
#define INPUT_TEST_MARKER_ADDR 0x1000FFF4u // ccm ram's third-to-last word (beside the wipe's and rom_link.c's): a test started after a wipe outlasts the host's settings reboot

// a host sync on the board (sync_ui.c, keyboard-files.md): the fins fill front to back as a progress bar, and the
// slave's message area says what's happening. the bar's expected time is the larger of SYNC_MIN_MS and the bytes at the
// last sync's speed; each fin is a quarter of it
#define SYNC_MIN_MS 2000              // ms; four fins x one full blink (2 x SYNC_BLINK_MS)
#define SYNC_MAX_MS 20000             // ms; the bar never runs longer than this, whatever the speed estimate says
#define SYNC_DEFAULT_BYTES_PER_S 1500 // bytes/s assumed before the first sync has been timed
#define SYNC_MIN_BYTES_PER_S 300      // bytes/s; the learned speed is kept between these, so one slow sync
#define SYNC_MAX_BYTES_PER_S 20000    // (resends, a busy chip) can't stretch every bar after it
#define SYNC_COLOUR HSV_ORANGE        // the bar
#define SYNC_FAIL_COLOUR HSV_RED      // a failed sync's flash
#define SYNC_BLINK_MS 250             // ms on, then off, for the fin being filled
#define SYNC_PULSE_MS 2000            // ms for one breath of the filled fins
#define SYNC_PULSE_MIN 180            // filled fins breathe between this (of 255) and full
#define SYNC_DONE_MS 1500             // ms the fins pulse twice and fade when it's done
#define SYNC_FAIL_FLASH_MS 3000       // ms the fins flash red after a failure
#define SYNC_FAIL_BLINK_MS 500        // ms on, then off, while flashing red
#define SYNC_FAIL_NOTICE_MS 3000      // ms "SYNC FAILED" stays in the message area after the flashing
#define SYNC_CLEAR_AFTER 3            // good syncs in a row that clear the SYNCFAILS count
#define SYNC_DOTS_MS 400              // ms per step of SYNCING's dots
#define SYNC_UI_TASK_MS 20            // ms between the master's checks of the sync's progress

// meeting mute and camera keys (meeting.c, meeting-controls.md). the host resends the state every 2 s during a meeting
#define MEETING_STATE_TIMEOUT_MS 5000 // ms without a state packet before the keys' leds go back to the no-meeting colour
#define UI_MESSAGE_PAD 16             // characters the slave's message area pads to, so a short message covers a longer one

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    #define KEYS_BRIGHTNESS 90           // keys + thumbs
    #define INDICATOR_BRIGHTNESS_RING 90 // ring
    #define DPAD_BRIGHTNESS 90
    // the demo's rainbow wave, to test the leds (led_anims.c)
    #define LED_ANIM_WAVE_BRIGHTNESS 90  // every led of both halves
    #define LED_ANIM_WAVE_MS 3000        // ms a colour takes to cross both halves, from left to right
    #define FIN_BRIGHTNESS_LAYER 90      // layer fin
    #define FIN_BRIGHTNESS_ONESHOT 150    // shift + cmd fins; a pending oneshot starts here and fades to 0 over ONESHOT_TIMEOUT
    #define FIN_BRIGHTNESS_MOUSE 90      // automouse fin
    #define FIN_BRIGHTNESS_BOOT 150      // all four fins on QK_BOOT, each a step through the sparkle palette
    // while the master's in its bootloader, the slave's boot fins pulse in a wave rolling front to back, then rest
    #define FIN_BOOT_WAVE_MS 1200            // ms for one wave to roll through all four fins, each pulsing once
    #define FIN_BOOT_WAVE_PAUSE_MS 750       // ms resting at the trough after the last fin, before the next wave
    #define FIN_BRIGHTNESS_BOOT_WAVE_MIN 20  // the wave's trough; its crest is FIN_BRIGHTNESS_BOOT
    // startup: the n, h, y and top key rows, then the four fins, light up in turn, each a step through the sparkle palette.
    // they share UI_STARTUP_SCREEN_MS evenly, so the last fin is lit just as the startup screen starts to fade out
    #define KEYS_BRIGHTNESS_STARTUP 90   // key rows at startup
    #define FIN_BRIGHTNESS_STARTUP 150   // fins at startup
    #define FIN_BRIGHTNESS_SYNC 150      // the fins as a host sync's progress bar (sync_ui.c)
    #define ENCODER_BRIGHTNESS 150        // enc1 + enc2
    // MTG_MIC and MTG_CAM's leds (meeting.c)
    #define MEETING_OFF_COLOUR HSV_RED     // muted, camera off
    #define MEETING_LIVE_COLOUR HSV_GREEN  // mic live, camera on
    #define MEETING_BRIGHTNESS 120         // red and green
    #define MEETING_IDLE_COLOUR HSV_WHITE  // no meeting, or no host to say there is one
    #define MEETING_IDLE_BRIGHTNESS (MEETING_BRIGHTNESS / 4)
    #define MEETING_PULSE_MS 2000          // in a meeting, red and green breathe: ms for one dip and back
    #define MEETING_PULSE_DEPTH 30         // percent of MEETING_BRIGHTNESS the breath dips by (0 = steady)
    // ring and encoder led colours per half, still and while turning: the board template's colours.encoders
    // (board-templates.md), which gen-layers.py writes into layers.c (encoder_default_colours)
    // encoder leds that follow the turn (encoder_leds.c): after a step, the leds on the encoder's top (turning up) or
    // bottom (turning down) fade in to its up or down colour, hold until ENCODER_TURN_LED_MS after the last step, then
    // fade back to the still colour. the ring's top and bottom are a quarter each (4 of 16), a top encoder's a half
    // (2 of 4). which leds and which direction are the keyboard config.h's *_ENCODER_UP_CW and *_ENCODER_TOP_A. white
    // shows as white here
    #define ENCODER_TURN_LED_MS 300            // ms from the last step until the fade out starts; the fade in runs within it
    #define ENCODER_TURN_FADE_IN_MS 60         // ms to fade from the still colour to the turn colour; 0 = instant
    #define ENCODER_TURN_FADE_OUT_MS 300       // ms to fade back; 0 = instant. turning the other way crossfades the two
    // the meter turn style (led-animations.md R4, 5.33.0): each step fills this share of the leds, the bar holds
    // ENCODER_METER_HOLD_MS after the last step, then empties over ENCODER_METER_DECAY_MS from full
    #define ENCODER_METER_STEPS 6              // steps from empty to full
    #define ENCODER_METER_HOLD_MS 150
    #define ENCODER_METER_DECAY_MS 700
    // an encoder that shows the computer's volume (volume_leds.c). its colours and brightness come with the animation
    #define VOLUME_TIMEOUT_MS 5000             // ms without a word from the computer, which says it every 2 s, until the normal look
    #define LOGO_BRIGHTNESS 50
    #define PANEL_BRIGHTNESS 50          // wing insert, excluding the logo; no effect while panel_color is white, which shows the base effect
    // sleep-mode.md explains each of these, lists the effects, and says which half needs flashing
    // falling asleep, the normal lighting is replaced led by led, each cross-fading to what it shows asleep. any input
    // meanwhile wakes it from there. the pedals and wled get both times from here too
    #define SLEEP_FADE_MS 10000          // ms from falling asleep until the last led is replaced, 0-65535; 0 = at once
    #define SLEEP_FADE_LED_MS 2000       // ms one led's cross-fade takes, out of SLEEP_FADE_MS
    #define SLEEP_FADE_SCATTER 100       // 0-100: 100 replaces them in random order, 0 wipes from left to right, between is a ragged wipe
    #define SLEEP_WAKE_MS 2000           // ms the normal lighting takes to fade back in on waking, 0-65535; 0 = at once
    // while the displays sleep (SCREEN_TIMEOUT or UI_SLEEP), the leds switch to SLEEP_RGB_MODE: the custom
    // RGB_MATRIX_CUSTOM_SLEEP_SPARKLE, or a built-in enabled below as RGB_MATRIX_<name> (e.g. RGB_MATRIX_PIXEL_RAIN).
    // it can't be RGB_MATRIX_DEFAULT_MODE (solid colour), since the normal lighting steps aside while it's on
    #define SLEEP_RGB_MODE RGB_MATRIX_CUSTOM_SLEEP_SPARKLE
    // built-ins take colour, brightness and speed from these while asleep (put back on waking); the sparkle ignores them.
    // random-colour effects (pixel rain/flow, jellybean) only use the brightness
    #define SLEEP_RGB_HSV 170, 255, 60   // h, s, v 0-255; v is capped at max_brightness (90, keyboard.json)
    #define SLEEP_RGB_SPEED 64           // 0-255, higher = faster
    // built-ins that look right without real led positions; pixel flow and riverflow run along the chain order.
    // enabling one also puts it in the awake mode cycle, if an RM_NEXT key is ever added
    #define ENABLE_RGB_MATRIX_PIXEL_RAIN          // a random led gets a random colour or goes dark, now and then
    #define ENABLE_RGB_MATRIX_PIXEL_FLOW          // random colours stream down the chain
    #define ENABLE_RGB_MATRIX_JELLYBEAN_RAINDROPS // every led lit, a random one changes to a random colour
    #define ENABLE_RGB_MATRIX_STARLIGHT_SMOOTH    // every led breathes SLEEP_RGB_HSV, each out of phase
    #define ENABLE_RGB_MATRIX_STARLIGHT_DUAL_HUE  // a random led pulses near SLEEP_RGB_HSV's hue
    #define ENABLE_RGB_MATRIX_RIVERFLOW           // a brightness wave in SLEEP_RGB_HSV runs down the chain
    // the custom sparkle's settings
    #define SLEEP_SPARKLE_BRIGHTNESS 60  // 0-255, peak brightness of each twinkle
    #define SLEEP_SPARKLE_PER_SEC 16      // twinkles started per second, per half (133 leds); more = busier
    #define SLEEP_SPARKLE_MAX_LIT 128     // most leds twinkling at once per half; ~PER_SEC x TWINKLE_MS / 1000 are, so raise it with those
    #define SLEEP_SPARKLE_TWINKLE_MS 5000 // how long one led takes to fade up and back down; longer = softer
    #define SLEEP_SPARKLE_DITHER 0       // 1 dithers between brightness steps frame to frame for smooth fades; 0 rounds (steppier, no shimmer)
#endif