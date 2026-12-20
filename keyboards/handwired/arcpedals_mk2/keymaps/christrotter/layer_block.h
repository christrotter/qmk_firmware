// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layer block: the pedal cells of every keyboard layer, sent by qmk-hid-host (_PEDAL_LAYERS, 0x13) and kept in
// eeprom (qmk's user datablock), used over the compiled layers (layers.c). layers-on-pedals.md, phase 3
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "led_anims.h"

void layer_block_post_init(void);
void layer_block_task(void);
void layer_block_receive(const uint8_t *data); // master: a raw hid _PEDAL_LAYERS packet

// the block's keycode for a pedal on a layer; false when the compiled layers are to be asked
bool layer_block_keycode(uint8_t layer, uint8_t row, uint8_t col, uint16_t *keycode);
// the block's led for a pedal (cell 0-7: the left foot's then the right's) on a layer: true with *how one of
// PEDAL_LED_TRANSPARENT / COLOUR / OFF; false when the compiled ledmap is to be asked
bool layer_block_led(uint8_t layer, uint8_t cell, uint8_t *h, uint8_t *s, uint8_t *how);
// the block's animation for a pedal's led (cell as above) on a layer, and a layer's own if it runs on target (a
// LED_ANIM_TARGET_*); NULL for none (format 2, 1.6.0; the mk22's led-animations.md R6)
const led_anim_t *layer_block_led_anim(uint8_t layer, uint8_t cell);
const led_anim_t *layer_block_layer_anim(uint8_t layer, uint8_t target);

