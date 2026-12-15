// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// an encoder's three colours, in this order wherever they're set: app profiles (app_profile.h's APP_ENC_LED_*), the
// compiled layers (encoder_ledmaps[], layers.json's encoderLeds) and the layers overlay
enum { ENCODER_LED_OWN, ENCODER_LED_CCW, ENCODER_LED_CW, ENCODER_LEDS };

#if defined(ENCODER_ENABLE)
// per layer, generated into layers.c from layers.json: each encoder's colours as ledmaps[] holds a led's ({h, s},
// ___t___ and the like)
typedef uint8_t encoder_ledmap[NUM_ENCODERS][ENCODER_LEDS][3];
extern const encoder_ledmap encoder_ledmaps[];
#endif

// this half's ring and top encoder leds, from rgb_matrix_indicators_user: each encoder's colour, with its top or
// bottom leds in its turn colour for a moment after a step. base is the global index of this half's first led
void encoder_leds_draw(uint16_t base);
