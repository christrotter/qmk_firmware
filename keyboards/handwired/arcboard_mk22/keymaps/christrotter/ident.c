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

#if defined(APP_PROFILE_ENABLE)
#    define FEATURE_PROFILES 8 // 3: key and thumb colours (5.10.0); 4: the wing panel's colours, slots 0xf6-0xf9 (5.29.0);
                              // 5: led animations, entry types 2-4, slots 0xfa and 0xfb (5.32.0); 6: an encoder's
                              // animation (entry type 4 on its led slot) and turn style, entry type 5 (5.33.0); 7: the
                              // profile's trackball, entry type 6 on slot 0xfc (5.37.0); 8: haptics, entry type 7 on
                              // a key or encoder slot and slot 0xfd (5.39.0)
#    define FEATURE_KEYCODES 1
#else
#    define FEATURE_PROFILES 0
#    define FEATURE_KEYCODES 0
#endif
#if defined(STORAGE_ENABLE)
#    define FEATURE_FILES 2 // 2: SYNC_BEGIN / SYNC_END (3.6.0)
#else
#    define FEATURE_FILES 0
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
#    define FEATURE_LAYERS 13 // 2: encoder leds (5.17.0); 3: the factory layers on the flash, layers.bin format 2 (5.18.0);
                             // 4: each layer's label and colour in layers.bin (5.20.0); 5: live edits, _LAYERS 0x03-0x05
                             // (5.21.0); 6: layers.bin format 3, the cells that differ from the factory file (5.22.0);
                             // 7: layers.bin format 4, the keycode section: text, macros, tap / holds (5.27.0); 8: the
                             // wing panel's colours, entry kind 8 (5.28.0); 9: led animations, entry kinds 9 and 10
                             // (5.30.0); 10: a layer's own animation, entry kind 11 (5.31.0); 11: encoder animations,
                             // entry kind 9 sub 2, and turn styles, entry kind 12 (5.33.0); 12: a layer's trackball
                             // settings, entry kind 13 (5.36.0); 13: haptics per layer, key and encoder turn, entry
                             // kinds 14-16 (5.38.0)
#else
#    define FEATURE_LAYERS 0
#endif
#if defined(HAPTIC_ENABLE)
#    define FEATURE_HAPTIC 1 // the app's preview of an effect (_HAPTIC, 0x17; 5.38.0)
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
    FEATURE_KEYCODES, // 1 custom keycodes (_PROFILE 0x06)
    FEATURE_FILES,    // 2 keyboard files
    FEATURE_LAYERS,   // 3 the layers overlay
    2,                // 4 firmware info (_FIRMWARE INFO); 2 with both halves' chip ids (FW_UID, 0x0B; 5.48.0)
    1,                // 5 settings (_FIRMWARE schema, read, write)
    FEATURE_REBOOT,   // 6 reboot and bootloader from the host; 2-3 the factory wipe too
    1,                // 7 flashing the other half over the split link
    FEATURE_MEETING,  // 8 meeting keys
    FEATURE_PALETTE,  // 9 the keyboard palette
    FEATURE_CLOCK,    // 10 the clock
    1,                // 11 wled layer, mouse and dragscroll
    1,                // 12 wled sleep
    1,                // 13 the flash run look (_FIRMWARE FW_FLASH_RUN, 0x09)
    0,                // 14 the pedals' layers (a pedal feature)
    3,                // 15 the layer state (_LAYER_STATE, 0x14) and pedal layer keys (_LAYER 0x10 / 0x11); 2 with the clock and the demo (5.35.0); 3 with sleep (5.40.0)
    1,                // 16 scan telemetry (_TELEMETRY, 0x15)
    1,                // 17 demo mode (_DEMO, 0x16; led-animations.md R5, 5.34.0)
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
