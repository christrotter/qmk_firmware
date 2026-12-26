// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the pedals' part of every layer, the keyboard's own and the app's alike (layers-on-pedals.md). every lookup (keycodes,
// leds, animations, the indicators) reads the layers here. the computer sends them as it sends the keyboard's, in
// _LAYERS packets, and the code that takes them is the keyboard's
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "led_anims.h"

void pedal_layers_post_init(void);
void pedal_layers_task(void);                       // both feet, every housekeeping pass
void pedal_layers_receive(const uint8_t *data);     // master: a _LAYERS packet from the computer

// both feet. a pedal's (0-7: the left foot's, then the right's) hue and sat on a layer: 255 255 the layer below's, 254 255
// off, 0 0 the rgb matrix effect
const uint8_t *pedal_layer_led(uint8_t layer, uint8_t pedal);
// a layer's colour, for the indicators
const uint8_t *pedal_layer_colour(uint8_t layer);
// a pedal's animation on a layer, and a layer's own if it runs on target (a LED_ANIM_TARGET_*); NULL for none
const led_anim_t *pedal_layer_led_anim(uint8_t layer, uint8_t pedal);
const led_anim_t *pedal_layer_anim(uint8_t layer, uint8_t target);
