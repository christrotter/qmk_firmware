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
    #define LAYER_SCROLL SPRING
    #define LAYER_MOUSE PINK
    #define LAYER_MGMT RED
    // the trackball ring's colour on each layer, as HSV_* triples
    #define RING_SCROLL HSV_SPRINGGREEN
    #define RING_MOUSE HSV_PINK
    #define RING_MGMT HSV_RED
    #define RING_APP HSV_MOONLANDER // _APP when the profile has no colour of its own
#endif

// the layers the ball pedals (KC_CYCLE_LAYERS) and the mk22's KC_PD_LAYER step through, in order. _APP isn't one:
// the host turns it on and off, and switching layers leaves it as it is
#define PEDAL_CYCLE_LAYERS {_SCROLL, _MOUSE, _MGMT}

// moves to one of the cycle's layers, keeping _APP as the host left it (keymap.c)
void pedal_layer_move(uint8_t layer);
// the next layer of PEDAL_CYCLE_LAYERS, wrapping round (keymap.c)
void pedal_layer_cycle(void);
