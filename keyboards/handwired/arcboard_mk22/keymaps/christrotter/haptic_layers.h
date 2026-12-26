// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a layer's haptics and its keys' and encoder turns' own (trackball-and-haptics.md, T2): layers.json's "haptic",
// "haptics" and "encoderHaptics", compiled into layers.c by gen-layers.py and kept in a layer's
// file (layers_run.h). haptics.c walks them per press
#pragma once

#include <stdint.h>
#include "keymap.h"
#include "layer_fields.h"
#if defined(HAPTIC_ENABLE)
#    include "drv2605l.h"
#endif

// a layer's fields: enum haptic_device's effects (ring, upper, lower, keys), then when keys buzz
#define HAPTIC_LAYER_WHEN HAPTIC_DEVICE_COUNT
#define HAPTIC_LAYER_FIELDS (HAPTIC_DEVICE_COUNT + 1)
// layers.c: each value + 1, 0 unset. HE(SHARP_CLICK_100), HW(PRESS)
#define HE(name) (DRV2605L_EFFECT_##name + 1)
#define HW(name) (HAPTIC_WHEN_##name + 1)
extern const uint8_t layer_haptics[][HAPTIC_LAYER_FIELDS];
extern const uint8_t key_haptics[][HAPTIC_CELL_FIELDS][MATRIX_ROWS][MATRIX_COLS];
extern const uint8_t encoder_haptics[][NUM_ENCODERS][NUM_DIRECTIONS];
extern const uint8_t layer_haptic_layers;

// haptics.c, master: plays an effect as the app's preview (_HAPTIC), on half 0 left, 1 right or 2 both, while haptics
// are on
void haptics_preview(uint8_t effect, uint8_t half);
void haptics_try_motor(uint8_t effect, uint8_t half, const uint8_t motor[]); // the kind + 1, then its drive bytes
