// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _IDENT (ident.md): one reply with the firmware version, which half this is, and a version per host feature, 0 for
// one this build leaves out. the table is ident.md's, in byte order; a feature only ever goes up, and a new one takes
// the next byte. keep it in step with ident.md, the pedals' ident.c and qmk-hid-host's src/ident.rs

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "hid_functionality.h"
#include "firmware.h"
#include "ident.h"

#if defined(RAW_ENABLE)

#define IDENT_REQUEST 0x01
#define IDENT_FORMAT 1
#define IDENT_HOST_ID_HI 0xBA // qmk-hid-host's source id, BA CE
#define IDENT_HOST_ID_LO 0xCE
#define IDENT_FEATURES_AT 12

enum { IDENT_MASTER = 0x01, IDENT_LEFT = 0x02 };

// app profiles (_PROFILE), out since 6.0.0: an app layer is sent as any other
#define FEATURE_PROFILES 0
#define FEATURE_KEYCODES 2 // 2: asked for with _LAYERS 0x06 (6.0.0), 1 was _PROFILE 0x06
#if defined(STORAGE_ENABLE)
#    define FEATURE_FILES 2 // 2: SYNC_BEGIN / SYNC_END (3.6.0)
#else
#    define FEATURE_FILES 0
#endif
#define FEATURE_LAYERS 18 // 18: a ball's speed for scrolling apart from its speed as a pointer (TB_SCROLL_CPI, 6.15.0). 17: one colour for the leds that the volume doesn't reach (6.8.0). 16: an animation that shows the computer's volume on an encoder (effect 6 and _VOLUME; 6.7.0). 15: the same as a cell of its own (17, 6.5.x). 14: a file per layer and one way to send any of them (6.0.0, layer-files.md), which a computer
                          // that knows only 1-13 can't use: those were layers.bin and live edits
#if defined(HAPTIC_ENABLE)
#    define FEATURE_HAPTIC 3 // the app's preview of an effect (_HAPTIC, 0x17; 5.38.0). 2: and of a motor's values (6.3.0). 3: with its timing (6.17.0)
#else
#    define FEATURE_HAPTIC 0
#endif
#if defined(MEETING_ENABLE)
#    define FEATURE_MEETING 1
#else
#    define FEATURE_MEETING 0
#endif
#if defined(QUANTUM_PAINTER_ENABLE)
#    define FEATURE_PALETTE 1
#else
#    define FEATURE_PALETTE 0
#endif
#if defined(CLOCK_ENABLE)
#    define FEATURE_CLOCK 1
#else
#    define FEATURE_CLOCK 0
#endif

#if defined(STORAGE_EEPROM)
#    define FEATURE_REBOOT 3 // with the factory wipe (_FIRMWARE 0x0A), which needs the settings on the spi flash: 2 this
                             // half only (5.42.0), 3 both halves unless [10] says this one (5.43.0)
#else
#    define FEATURE_REBOOT 1
#endif

static const uint8_t features[] = {
    FEATURE_PROFILES, // 0 app profiles, acking the commit
    FEATURE_KEYCODES, // 1 custom keycodes by name
    FEATURE_FILES,    // 2 keyboard files
    FEATURE_LAYERS,   // 3 the layers
    2,                // 4 firmware info (_FIRMWARE INFO); 2 with both halves' chip ids (FW_UID, 0x0B; 5.48.0)
    1,                // 5 settings (_FIRMWARE schema, read, write)
    FEATURE_REBOOT,   // 6 reboot and bootloader from the host; 2-3 the factory wipe too
    2,                // 7 flashing the other half over the split link; 2 with this half's own image, through the fast loader (6.9.0)
    FEATURE_MEETING,  // 8 meeting keys
    FEATURE_PALETTE,  // 9 the keyboard palette
    FEATURE_CLOCK,    // 10 the clock
    1,                // 11 wled layer, mouse and dragscroll
    2,                // 12 wled sleep; 2 with the fades' times (6.4.0)
    1,                // 13 the flash run look (_FIRMWARE FW_FLASH_RUN, 0x09)
    0,                // 14 the pedals' layers (a pedal feature)
    4,                // 15 the layer state (_LAYER_STATE, 0x14) and pedal layer keys (_LAYER 0x10 / 0x11); 2 with the clock and the demo (5.35.0); 3 with sleep (5.40.0); 4 with its fades' times (6.4.0)
    3,                // 16 scan telemetry (_TELEMETRY, 0x15); 2 with the trackballs' motion (_MOTION, 0x1A; 6.6.0); 3 with how many keys were pressed (6.16.0)
    2,                // 17 demo mode (_DEMO, 0x16; led-animations.md R5, 5.34.0); 2 with the rainbow wave, and it wakes the keyboard (6.12.0)
    FEATURE_HAPTIC,   // 18 haptic preview (_HAPTIC, 0x17; trackball-and-haptics.md T2, 5.38.0)
    1,                // 19 the inactive look (_INACTIVE, 0x18; multiple-boards.md, 5.41.0)
};
_Static_assert(IDENT_FEATURES_AT + sizeof(features) <= 32, "ident: the features don't fit one packet");

void ident_receive(const uint8_t *data) {
    // only the host's request: another device's reply, relayed by the host, has the same type and subtype, and
    // answering it would start the two answering each other
    if (data[0] != IDENT_HOST_ID_HI || data[1] != IDENT_HOST_ID_LO || data[3] != IDENT_REQUEST) {
        return;
    }
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _IDENT;
    out[3]          = IDENT_REQUEST;
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    out[6]          = IDENT_FORMAT;
    memcpy(&out[7], firmware_version(), 3);
    out[10] = (is_keyboard_master() ? IDENT_MASTER : 0) | (is_keyboard_left() ? IDENT_LEFT : 0);
    out[11] = sizeof(features);
    memcpy(&out[IDENT_FEATURES_AT], features, sizeof(features));
    raw_hid_send(out, sizeof(out));
}

#endif // RAW_ENABLE
