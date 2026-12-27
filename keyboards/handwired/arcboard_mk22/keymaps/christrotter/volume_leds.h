// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the computer's volume on the leds of the encoders that change it, where their animation is LED_ANIM_VOLUME: arc-host
// sends the volume, the master works out which encoders change it, and encoder_leds.c draws it
#pragma once

#include <stdbool.h>
#include <stdint.h>

// what a half needs to draw it, carried in the ui sync
typedef struct {
    uint8_t level;    // 0-255; 0 while it's muted
    uint8_t encoders; // a bit for each encoder that changes it now, by its global index; 0 when the volume isn't known
} volume_leds_t;

void          volume_leds_receive(const uint8_t *data); // master: a raw hid packet of type _VOLUME
volume_leds_t volume_leds_state(void);                  // master: for the ui sync
void          volume_leds_set(volume_leds_t s);         // both halves: the master's own, or from the ui sync
// both halves: whether an encoder (global index) can show the volume now, and what it is
bool volume_leds_shown(uint8_t encoder, uint8_t *level);
