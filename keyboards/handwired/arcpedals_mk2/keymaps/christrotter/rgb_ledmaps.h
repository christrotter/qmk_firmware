// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

void set_rgb_range(uint8_t first_led, uint8_t last_led, int hue, int sat, int val);
void set_rgb_array(uint8_t ledArray[], int hue, int sat, int val);

void rgb_matrix_layers_enable(void);     // do we need this?
void rgb_matrix_layers_disable(void);    // do we need this?
bool rgb_matrix_indicators_keymap(void); // do we need this?
bool rgb_matrix_indicators_advanced_keymap(uint8_t led_min, uint8_t led_max);
