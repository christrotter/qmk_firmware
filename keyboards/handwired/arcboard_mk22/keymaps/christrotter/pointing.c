// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

// the config.h define has to be a plain number (core uses it without the layer enum), so catch it drifting from _MOUSE
_Static_assert(AUTO_MOUSE_DEFAULT_LAYER == _MOUSE, "AUTO_MOUSE_DEFAULT_LAYER must equal _MOUSE");

void pointing_device_init_user(void) {
    set_auto_mouse_layer(AUTO_MOUSE_DEFAULT_LAYER);
    set_auto_mouse_enable(true);
}

#if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
// alt-tab leaves the automouse alone: it neither ends it (a non-mouse key would, blanking its fin and wled) nor keeps
// it going (a mouse key would, while held, then restart the timeout). so while the mouse layer is up it's reported as
// a mouse key, which skips the reset, and core's mouse key count is moved the other way first, as process_auto_mouse
// calls auto_mouse_keyevent (+1 on press, -1 on release) straight after this returns true. with the layer down it
// stays a normal key, so it can't raise the layer
bool is_mouse_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case ALT_TAB:
        case SFT_ALT_TAB:
        case SUP_ALT_TAB:
            if (!layer_state_is(get_auto_mouse_layer())) {
                return false;
            }
            set_auto_mouse_key_tracker(get_auto_mouse_key_tracker() + (record->event.pressed ? -1 : 1));
            return true;
        default:
            return false;
    }
}
#endif