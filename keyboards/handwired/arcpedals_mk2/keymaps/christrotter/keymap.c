// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "keymap.h"
#if defined(RAW_ENABLE)
    #include "hid_functionality.h"
    #include "firmware.h"
#endif
#include "pedal_layers.h"
#include "led_anims.h"

// only calls each subsystem's post init, so turning one feature off doesn't drop another's
void keyboard_post_init_user(void) {
#if defined(CONSOLE_ENABLE)
    debug_enable = true;
#endif
    pedal_layers_post_init();
    led_anims_post_init();
#if defined(RAW_ENABLE)
    firmware_post_init();
#endif
}

// only calls each subsystem's task, for the same reason
void housekeeping_task_user(void) {
#if defined(RAW_ENABLE)
    follow_keyboard_layers_task();
#endif
    pedal_layers_task();
    led_anims_task();
#if defined(RAW_ENABLE)
    firmware_task();
#endif
}

// what each layer starts with, generated from the mk22's board template: its layers, with each one's pedal parts
// (layers-on-pedals.md). pedal_layers.c has what's in use
#include "layers.c"

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
#if defined(RAW_ENABLE)
    // following the keyboard, a pedal's layer key changes the keyboard's layers, and these follow them
    if (layer_key_to_keyboard(keycode, record)) return false;
    if (!record->event.pressed) return true;
    // the pedals' own keycodes each ask the keyboard for something
    switch (keycode) {
        case KC_KB_DRAGSCROLL:
            send_keyboard_dragscroll();
            return false;
        case KC_KB_ONESHOT_GUI:
            send_keyboard_oneshot_gui();
            return false;
        case KC_KB_RECT:
            send_keyboard_rect();
            return false;
    }
#endif
    return true;
}
