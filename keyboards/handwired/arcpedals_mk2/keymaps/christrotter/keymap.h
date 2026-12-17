// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

#if defined(CONSOLE_ENABLE)
    // #define DEBUG_MATRIX_SCAN_RATE
#endif

#define XXX KC_NO
#define __LED__ KC_NO

#define KC_CHRMCYC LGUI(KC_TILDE)

// single button to reset layer
#define KC_LAYRST TO(_QWERTY)

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    // note: these cannot have braces e.g. #define HRM_SFT {GREEN} blows up the evaluation of the [3] part of the int[KEYS_COUNT][3]; sees it as one item
    #define ___n___ {0, 0, 0}
    // the indicators' colour on _APP when the profile has no colour of its own (the other layers' are generated)
    #define RING_APP HSV_MOONLANDER
#endif

// the pedals' own keycodes, in order from QK_USER: the enum below, and their names for the host (layer_block.c).
// KC_CYCLE_LAYERS and KC_PD_LAYER are retired with the pedals' own layers (1.3.0, layers-on-pedals.md): kept so the
// keycodes after them keep their numbers, and do nothing
#define PEDAL_CUSTOM_KEYCODES(X) X(KC_CYCLE_LAYERS) X(KC_PD_LAYER) X(KC_TEST) X(KC_KB_DRAGSCROLL) X(KC_KB_ONESHOT_GUI) X(KC_KB_RECT)
#define PEDAL_KEYCODE_ENUM(name) name,
enum keycodes {
    PEDAL_KEYCODES_BEFORE = QK_USER - 1,
    PEDAL_CUSTOM_KEYCODES(PEDAL_KEYCODE_ENUM)
};
#undef PEDAL_KEYCODE_ENUM

// moves to a layer, keeping _APP as the host left it (keymap.c)
void pedal_layer_move(uint8_t layer);
