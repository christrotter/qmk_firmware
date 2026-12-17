// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "print.h"
#include "keymap.h"
#include "hid_functionality.h"
#include "ident.h"
#include "firmware.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif

#if defined(RAW_ENABLE)
static void send_hid_message(uint8_t type, uint8_t type_id) {
    uint8_t data[32] = {0};
    data[0]          = (uint8_t)(PRODUCT_ID >> 8);
    data[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    data[2]          = type;
    data[3]          = type_id;
    raw_hid_send(data, sizeof(data));
}

// the mk22 has drag-scroll's handler commented out, so this does nothing there yet (issues.md)
void send_keyboard_dragscroll(void) {
    send_hid_message(_DRAGSCROLL, 0);
}

void send_keyboard_oneshot_gui(void) {
    send_hid_message(_ONESHOT, _ONESHOT_LGUI);
}

void send_keyboard_rect(void) {
    send_hid_message(_LAYER, _TOGGLE_KB_RECT);
}

// master only: raw hid is on the half with usb. the host relays the mk22's packets here too (wled, its own requests),
// which land in default and are ignored
void raw_hid_receive(uint8_t *data, uint8_t length) {
    if (length < 4) {
        return;
    }

    const hid_msg_t *msg          = (const hid_msg_t *)data;
    uint16_t         incoming_pid = __builtin_bswap16(msg->source_id);
    if (incoming_pid == PRODUCT_ID) {
        return;
    }

    switch (msg->type) {
        case _PROFILE:
#    if defined(APP_PROFILE_ENABLE)
            app_profile_receive(data);
#    endif
            break;
        case _IDENT:
            ident_receive(data);
            break;
        case _FIRMWARE:
            firmware_receive(data);
            break;
        case _CYCLE_PEDAL_LAYERS:
            // the mk22's KC_PD_LAYER stepped the pedals' own layers, retired in 1.3.0: the pedals' layers are the
            // keyboard's (layers-on-pedals.md)
            break;
        default:
            dprintf("Raw-hid: received unexpected type: %02x\n", msg->type);
            break;
    }
}
#endif // RAW_ENABLE
