// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "layer_fields.h"


#if defined(ENCODER_ENABLE)
// per layer, generated into layers.c from the board template: each encoder's colours as ledmaps[] holds a led's ({h, s},
// ___t___ and the like)
typedef uint8_t encoder_ledmap[NUM_ENCODERS][ENCODER_LEDS][3];
extern const encoder_ledmap encoder_ledmaps[];
#endif

// each encoder's colours below the bottom layer, [left, right][ENCODER_INDEX_*][still, up, down]: the board template's
// colours.encoders (board-templates.md), generated into layers.c
#define ENCODER_DEFAULT_TURNS 3
extern const hsv_t encoder_default_colours[2][3][ENCODER_DEFAULT_TURNS];

// this half's ring and top encoder leds, from rgb_matrix_indicators_user: each encoder's colour, with its top or
// bottom leds in its turn colour for a moment after a step. base is the global index of this half's first led
void encoder_leds_draw(uint16_t base);
