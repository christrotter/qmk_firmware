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

// moves to a layer, keeping _APP as the host left it (keymap.c)
void pedal_layer_move(uint8_t layer);
