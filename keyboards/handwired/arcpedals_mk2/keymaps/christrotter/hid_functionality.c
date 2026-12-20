// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "print.h"
#include "keymap.h"
#include "hid_functionality.h"
#include "ident.h"
#include "firmware.h"
#include "led_anims.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif
#if defined(PEDAL_LAYERS_ENABLE)
#    include "layer_block.h"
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

#    ifndef FOLLOW_TIMEOUT_MS
#        define FOLLOW_TIMEOUT_MS 5000 // the mk22 resends its state every 2 s while the host is there
#    endif
static bool          following;
static layer_state_t keyboard_layers;
static uint32_t      keyboard_heard;

bool following_keyboard_layers(void) {
    return following;
}

// the keyboard's layers, the pedals' own _APP (the profile push turns it on here, app_profile.c)
static void set_layers(layer_state_t keyboard) {
    const layer_state_t app   = (layer_state_t)1 << _APP;
    const layer_state_t known = ((layer_state_t)1 << PEDAL_LAYER_COUNT) - 1;
    const layer_state_t state = (keyboard & known & ~app) | (layer_state & app);
    if (state != layer_state) {
        layer_state_set(state);
    }
}

static void layer_state_receive(const uint8_t *data) {
    keyboard_layers = ((layer_state_t)data[4] << 24) | ((layer_state_t)data[5] << 16) | ((layer_state_t)data[6] << 8) | data[7];
    keyboard_heard  = timer_read32();
    following       = true;
    set_layers(keyboard_layers);
    led_anims_keyboard_state(data); // its clock and demo (1.6.0, the mk22's 5.35.0)
}

void follow_keyboard_layers_task(void) {
    if (following && timer_elapsed32(keyboard_heard) > FOLLOW_TIMEOUT_MS) {
        following = false;
        set_layers(0); // _QWERTY, and _APP if a profile has it on
        led_anims_keyboard_gone();
    }
}

bool layer_key_to_keyboard(uint16_t keycode, keyrecord_t *record) {
    if (!following) {
        return false;
    }
    uint8_t op, layer;
    if (IS_QK_MOMENTARY(keycode)) {
        op = PEDAL_LAYER_MO, layer = QK_MOMENTARY_GET_LAYER(keycode);
    } else if (IS_QK_TOGGLE_LAYER(keycode)) {
        op = PEDAL_LAYER_TG, layer = QK_TOGGLE_LAYER_GET_LAYER(keycode);
    } else if (IS_QK_TO(keycode)) {
        op = PEDAL_LAYER_TO, layer = QK_TO_GET_LAYER(keycode);
    } else if (IS_QK_ONE_SHOT_LAYER(keycode)) {
        op = PEDAL_LAYER_OSL, layer = QK_ONE_SHOT_LAYER_GET_LAYER(keycode);
    } else if (IS_QK_LAYER_TAP(keycode) && record->tap.count == 0) {
        op = PEDAL_LAYER_MO, layer = QK_LAYER_TAP_GET_LAYER(keycode); // the hold; a tap is QMK's, here
    } else {
        return false;
    }
    uint8_t data[32] = {0};
    data[0]          = (uint8_t)(PRODUCT_ID >> 8);
    data[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    data[2]          = _LAYER;
    data[3]          = record->event.pressed ? PEDAL_LAYER_PRESS : PEDAL_LAYER_RELEASE;
    data[4]          = op;
    data[5]          = layer;
    raw_hid_send(data, sizeof(data));
    return true;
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
        case _PEDAL_LAYERS:
#    if defined(PEDAL_LAYERS_ENABLE)
            layer_block_receive(data);
#    endif
            break;
        case _LAYER_STATE:
            layer_state_receive(data);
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
