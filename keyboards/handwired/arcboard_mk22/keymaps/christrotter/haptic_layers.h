// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a layer's haptics and its keys' and encoder turns' own (trackball-and-haptics.md, T2): layers.json's "haptic",
// "haptics" and "encoderHaptics", compiled into layers.c by gen-layers.py and sent in layers.bin as entry kinds 14-16
// (layers_overlay.c). haptics.c walks them per press
#pragma once

#include <stdint.h>
#include "keymap.h"
#if defined(HAPTIC_ENABLE)
#    include "drv2605l.h"
#endif

// a layer's fields: enum haptic_device's effects (ring, upper, lower, keys), then when keys buzz
#define HAPTIC_LAYER_WHEN HAPTIC_DEVICE_COUNT
#define HAPTIC_LAYER_FIELDS (HAPTIC_DEVICE_COUNT + 1)
// when: HAPTIC_DEFAULT_FEEDBACK's numbers
enum { HAPTIC_WHEN_PRESS, HAPTIC_WHEN_BOTH, HAPTIC_WHEN_RELEASE, HAPTIC_WHENS };
// a key's cell: its effect, then its when
enum { HAPTIC_CELL_EFFECT, HAPTIC_CELL_WHEN, HAPTIC_CELL_FIELDS };
// a value as the layer file and the lookups give it: an effect (0, CLEAR_SEQUENCE, is off) or a when, or none
#define HAPTIC_NONE 0xFF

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
