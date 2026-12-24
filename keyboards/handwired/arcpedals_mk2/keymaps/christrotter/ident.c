// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _IDENT (the mk22's ident.md): one reply with the pedals' version, which foot this is, and a version per host
// feature, 0 for one the pedals don't have. the table is ident.md's, in byte order, the same as the mk22's ident.c;
// keep the three and qmk-hid-host's src/ident.rs in step.
//
// the replies the pedals gained with it (the profile ack, _FIRMWARE info) go only to a host that has asked _IDENT: an
// older host takes any matching reply for the mk22's (ident.md, "Rules")

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "hid_functionality.h"
#include "ident.h"

#if defined(RAW_ENABLE)

#    define IDENT_REQUEST 0x01
#    define IDENT_FORMAT 1
#    define IDENT_FEATURES_AT 12
#    define HOST_ID_HI 0xBA // qmk-hid-host's source id, BA CE
#    define HOST_ID_LO 0xCE

enum { IDENT_MASTER = 0x01, IDENT_LEFT = 0x02 };

#    if defined(APP_PROFILE_ENABLE)
#        define FEATURE_PROFILES 5 // reads the push, keeps the pedal slots, acks the commit; 5: their animations (1.6.0)
#    else
#        define FEATURE_PROFILES 0
#    endif

#if defined(PEDAL_LAYERS_ENABLE)
#    define FEATURE_PEDAL_LAYERS 3 // 3: the block's format 2, with animations (1.6.0)
#else
#    define FEATURE_PEDAL_LAYERS 1
#endif

static const uint8_t features[] = {
    FEATURE_PROFILES, // 0 app profiles, acking the commit
    0,                // 1 custom keycodes: pedal slots take qmk keycodes only
    0,                // 2 keyboard files
    0,                // 3 the layers overlay
    2,                // 4 firmware info (_FIRMWARE INFO); 2 with both feet's chip ids (UID, 0x0B; 1.8.0)
    0,                // 5 settings
    1,                // 6 reboot and bootloader from the host, with the pedals' own keys (firmware.c; 1.8.0)
    0,                // 7 flashing the other half over the split link
    0,                // 8 meeting keys
    0,                // 9 the keyboard palette
    0,                // 10 the clock
    0,                // 11 wled layer, mouse and dragscroll
    0,                // 12 wled sleep
    0,                // 13 the flash run look
    FEATURE_PEDAL_LAYERS, // 14 the pedals' layers: 1 follows the keyboard's _LAYER_STATE, sends layer keys to it (1.4.0); 2 the layer block (1.5.0); 3 format 2, animations (1.6.0)
    0,                // 15 the layer state: the keyboard's
};
_Static_assert(IDENT_FEATURES_AT + sizeof(features) <= 32, "ident: the features don't fit one packet");

static bool host_asked;

bool ident_from_host(const uint8_t *data) {
    return data[0] == HOST_ID_HI && data[1] == HOST_ID_LO;
}

bool ident_host_asked(void) {
    return host_asked;
}

// only the host's request: the mk22's reply, relayed by the host, has the same type and subtype
void ident_receive(const uint8_t *data) {
    if (!ident_from_host(data) || data[3] != IDENT_REQUEST) {
        return;
    }
    host_asked      = true;
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _IDENT;
    out[3]          = IDENT_REQUEST;
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    out[6]          = IDENT_FORMAT;
    out[7]          = PEDALS_VERSION_MAJOR;
    out[8]          = PEDALS_VERSION_MINOR;
    out[9]          = PEDALS_VERSION_PATCH;
    out[10]         = (is_keyboard_master() ? IDENT_MASTER : 0) | (is_keyboard_left() ? IDENT_LEFT : 0);
    out[11]         = sizeof(features);
    memcpy(&out[IDENT_FEATURES_AT], features, sizeof(features));
    raw_hid_send(out, sizeof(out));
}

#endif // RAW_ENABLE
