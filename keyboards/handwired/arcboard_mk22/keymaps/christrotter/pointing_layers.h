// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a layer's trackball settings (trackball-and-haptics.md, T1): layers.json's "trackball", compiled into layers.c's
// layer_trackballs[] by gen-layers.py and sent in layers.bin as entry kind 13 (layers_overlay.c). each field is unset
// (falls through to the layer below, then the global setting) or a value
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "action_layer.h"

// a field's number: entry kind 13's index * TB_BALL_FIELDS + sub. the balls' first (index 0 right, 1 left), then the
// automouse's (index 2)
enum {
    TB_MODE,    // TB_MODE_*
    TB_CPI,     // in 100 cpi steps (the pmw3360's), 1-120
    TB_DIVISOR, // sensor counts per scroll step, 1-64
    TB_INVERT_X,
    TB_INVERT_Y,
    TB_SWAP,
    TB_BALL_FIELDS,
};
enum { TB_AUTOMOUSE_ON, TB_AUTOMOUSE_TIMEOUT, TB_AUTOMOUSE_FIELDS }; // the timeout in ms, 100-10000
enum { TB_RIGHT, TB_LEFT, TB_AUTOMOUSE, TB_INDEXES };
enum { TB_MODE_POINTER, TB_MODE_SCROLL, TB_MODE_OFF, TB_MODES };
#define TB_FIELDS (2 * TB_BALL_FIELDS + TB_AUTOMOUSE_FIELDS)
#define TB_FIELD(index, sub) ((index) * TB_BALL_FIELDS + (sub))
#define TB_UNSET 0xFFFF

// layers.c: per layer, each field's value or TB_UNSET
typedef struct {
    uint16_t field[TB_FIELDS];
} layer_trackball_t;
extern const layer_trackball_t layer_trackballs[];
extern const uint8_t           layer_trackball_layers;

// whether a field's value is in range (the layer file's, checked as it's taken)
static inline bool tb_valid(uint8_t field, uint16_t value) {
    if (value == TB_UNSET) return true;
    if (field >= TB_FIELD(TB_AUTOMOUSE, 0)) {
        return field == TB_FIELD(TB_AUTOMOUSE, TB_AUTOMOUSE_ON) ? value <= 1 : value >= 100 && value <= 10000;
    }
    switch (field % TB_BALL_FIELDS) {
        case TB_MODE:
            return value < TB_MODES;
        case TB_CPI:
            return value >= 1 && value <= 120;
        case TB_DIVISOR:
            return value >= 1 && value <= 64;
        default:
            return value <= 1;
    }
}

// pointing.c: the layer state or the layer file changed, so work the trackballs' settings out again
void pointing_layers_update(layer_state_t state);
void pointing_layers_changed(void);
