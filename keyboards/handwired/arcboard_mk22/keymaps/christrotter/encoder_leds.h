// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// this half's ring and top encoder leds, from rgb_matrix_indicators_user: each encoder's colour, with its top or
// bottom leds in its turn colour for a moment after a step. base is the global index of this half's first led
void encoder_leds_draw(uint16_t base);
