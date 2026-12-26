// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#undef TAPPING_TERM
#define TAPPING_TERM 225            // time (in ms) for a tap to become a hold
#define TAP_CHECK TAPPING_TERM
#undef TAPPING_TOGGLE
#define TAPPING_TOGGLE 2
#define ONESHOT_TAP_TOGGLE 2        /* Tapping this number of times holds the key until tapped once again. */
#define ONESHOT_TIMEOUT 2000        /* Time (in ms) before the one shot key is released */
#define CUSTOM_KEYCODES  // this seems silly

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    #define RGB_INDICATOR_BRIGHTNESS 100
    // while the keyboard sleeps the foot's leds twinkle in its sparkle palette (led_anims.c, 1.7.0), as its own sleep
    // sparkle does; the mk22's keymap config.h has its values
    #define SLEEP_SPARKLE_BRIGHTNESS 60      // 0-255, peak brightness of each twinkle (the mk22's)
    #define SLEEP_SPARKLE_TWINKLE_MS 5000    // ms one led takes to fade up and back down (the mk22's)
    #define SLEEP_SPARKLE_INTERVAL_MS 800    // ms between twinkles started per foot (8 leds), about the mk22's density
#endif

#if defined(POINTING_DEVICE_ENABLE)
    #define POINTING_DEVICE_INVERT_Y_RIGHT
    #define ROTATIONAL_TRANSFORM_ANGLE 90
#endif

// split rpcs: the layers (pedal_layers.c); the keyboard's clock and demo (led_anims.c); each foot's version, image crc and
// chip id (firmware.c; 1.8.0)
#define SPLIT_TRANSACTION_IDS_USER RPC_ID_USER_LAYERS, RPC_ID_USER_ANIMS, RPC_ID_USER_FW_SYNC

// the eeprom that the layers are kept in: qmk's user datablock, with its own version word, so resizing it clears only
// that (layers-on-pedals.md). 6 bytes for each thing a layer sets, and qmk has 4096 in all
#define EECONFIG_USER_DATA_SIZE 2048
