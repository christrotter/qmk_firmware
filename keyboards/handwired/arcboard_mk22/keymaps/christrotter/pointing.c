// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

void pointing_device_init_user(void) {
    set_auto_mouse_layer(AUTO_MOUSE_DEFAULT_LAYER);
    set_auto_mouse_enable(true);
}

#if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
// alt-tab while the mouse layer is up counts as a mouse key, so it doesn't end the automouse (and blank its fin and wled).
// with the layer down it stays a normal key, so it can't raise the layer. a release is counted the same as its press,
// or core's mouse key count would stick above zero if the layer dropped while the key was held (e.g. an appsense layer_move)
bool is_mouse_record_user(uint16_t keycode, keyrecord_t *record) {
    static uint8_t counted; // bit per alt-tab key whose press was counted as a mouse key
    uint8_t        bit;
    switch (keycode) {
        case ALT_TAB:
            bit = 1 << 0;
            break;
        case SFT_ALT_TAB:
            bit = 1 << 1;
            break;
        case SUP_ALT_TAB:
            bit = 1 << 2;
            break;
        default:
            return false;
    }
    if (record->event.pressed) {
        if (layer_state_is(get_auto_mouse_layer())) {
            counted |= bit;
        } else {
            counted &= ~bit;
        }
    }
    const bool is_mouse = counted & bit;
    if (!record->event.pressed) {
        counted &= ~bit;
    }
    return is_mouse;
}
#endif