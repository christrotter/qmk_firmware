// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from keymap.c. the drv2605l's power, init and calibration abort are hardware, so they're in arcboard_mk22.c;
// this is the keymap's choice of effect, and which half's motor plays it. haptics.md lists the settings worth trying.

#include "drv2605l.h"

// the defaults only apply on an eeprom reset, so the saved values would win otherwise. both write eeprom only on a change
static void haptics_post_init(void) {
    haptic_set_mode(HAPTIC_DEFAULT_MODE);
    haptic_set_feedback(HAPTIC_DEFAULT_FEEDBACK);
}

#if HAPTICS_PER_HALF && defined(SPLIT_HAPTIC_ENABLE)
// core's split haptic transaction sends this to the slave, which plays it and the master resets it to 0xff (none).
// haptic_play() sets it as well as pulsing the master's own motor; setting it alone buzzes only the slave
extern uint8_t split_haptic_play;

enum haptics_side { HAPTICS_LEFT, HAPTICS_RIGHT, HAPTICS_BOTH };

// in a split matrix the left half's rows come first, and so do its encoders, whichever half is the master
static enum haptics_side haptics_event_side(const keyrecord_t *record) {
    if (IS_KEYEVENT(record->event)) {
        return record->event.key.row < MATRIX_ROWS_PER_HAND ? HAPTICS_LEFT : HAPTICS_RIGHT;
    }
#    if defined(ENCODER_ENABLE)
    if (IS_ENCODEREVENT(record->event)) {
        return record->event.key.col < NUM_ENCODERS_LEFT ? HAPTICS_LEFT : HAPTICS_RIGHT;
    }
#    endif
    return HAPTICS_BOTH; // combos and the like aren't tied to one half
}

// a copy of core's default get_haptic_enabled_key, which this file replaces, so the NO_HAPTIC_* groups still work
static bool haptics_key_allowed(uint16_t keycode, const keyrecord_t *record) {
    switch (keycode) {
#    ifdef NO_HAPTIC_MOD
        case QK_MOD_TAP ... QK_MOD_TAP_MAX:
            if (record->tap.count == 0) return false;
            break;
        case QK_LAYER_TAP_TOGGLE ... QK_LAYER_TAP_TOGGLE_MAX:
            if (record->tap.count != TAPPING_TOGGLE) return false;
            break;
        case QK_LAYER_TAP ... QK_LAYER_TAP_MAX:
            if (record->tap.count == 0) return false;
            break;
        case KC_LEFT_CTRL ... KC_RIGHT_GUI:
        case QK_MOMENTARY ... QK_MOMENTARY_MAX:
        case QK_LAYER_MOD ... QK_LAYER_MOD_MAX:
#    endif
#    ifdef NO_HAPTIC_ALPHA
        case KC_A ... KC_Z:
#    endif
#    ifdef NO_HAPTIC_PUNCTUATION
        case KC_ENTER:
        case KC_ESCAPE:
        case KC_BACKSPACE:
        case KC_SPACE:
        case KC_MINUS:
        case KC_EQUAL:
        case KC_LEFT_BRACKET:
        case KC_RIGHT_BRACKET:
        case KC_BACKSLASH:
        case KC_NONUS_HASH:
        case KC_SEMICOLON:
        case KC_QUOTE:
        case KC_GRAVE:
        case KC_COMMA:
        case KC_SLASH:
        case KC_DOT:
        case KC_NONUS_BACKSLASH:
#    endif
#    ifdef NO_HAPTIC_LOCKKEYS
        case KC_CAPS_LOCK:
        case KC_SCROLL_LOCK:
        case KC_NUM_LOCK:
#    endif
#    ifdef NO_HAPTIC_NAV
        case KC_PRINT_SCREEN:
        case KC_PAUSE:
        case KC_INSERT:
        case KC_DELETE:
        case KC_PAGE_DOWN:
        case KC_PAGE_UP:
        case KC_LEFT:
        case KC_UP:
        case KC_RIGHT:
        case KC_DOWN:
        case KC_END:
        case KC_HOME:
#    endif
#    ifdef NO_HAPTIC_NUMERIC
        case KC_1 ... KC_0:
#    endif
            return false;
    }
    return true;
}

// core's process_haptic calls this on the master only, and only when haptics are on and the event matches the feedback
// timing, then calls haptic_play() if it returns true. playing here and returning false keeps all of that, but lets
// this pick the motor: haptic_play() would always buzz both halves
bool get_haptic_enabled_key(uint16_t keycode, keyrecord_t *record) {
    if (!haptics_key_allowed(keycode, record)) {
        return false;
    }
    const enum haptics_side side = haptics_event_side(record);
    if (side == HAPTICS_BOTH) {
        haptic_play();
    } else if ((side == HAPTICS_LEFT) == is_keyboard_left()) {
        drv2605l_pulse(haptic_get_mode());
    } else {
        split_haptic_play = haptic_get_mode();
    }
    return false;
}
#endif // HAPTICS_PER_HALF && SPLIT_HAPTIC_ENABLE
