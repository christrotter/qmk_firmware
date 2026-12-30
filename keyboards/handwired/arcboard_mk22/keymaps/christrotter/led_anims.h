// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led-animations.md, R1, 5.30.0): a key or dpad led can breathe, pulse, blink, show construction
// stripes or run a rainbow, as set on the layer its colour comes from. a layer can have its own (R2, 5.31.0), on the
// leds that fall through it, its fin and WLED's layer segment. a layer has a table of its own of the animations it uses,
// from the board template (layers.c) or its file (layers_run.h)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "layer_fields.h"

// per layer, each key led's table entry in LEDMAP's order, and each dpad led's in DPADMAP's (layers.c)
typedef uint8_t key_animmap[RGB_LEDMAP_PER_HALF * 2];
typedef uint8_t dpad_animmap[RGB_DPAD_COUNT * 2];

// both halves: a key led's (index as ledmaps[]': LEDMAP's order over both halves) or a dpad led's (DPADMAP's) animation
// on a layer; NULL for none
const led_anim_t *led_anim_for(uint8_t layer, bool dpad, uint16_t index);
// per layer, each encoder's still animation (a table entry) and turn style, in the encoders' order (layers.c)
typedef struct {
    uint8_t anims[NUM_ENCODERS];
    uint8_t turns[NUM_ENCODERS];
} encoder_animmap;
// both halves: an encoder's (global index) still animation on a layer, NULL for none; *turn its turn style there, 0
// for none
const led_anim_t *encoder_anim_for(uint8_t layer, uint8_t encoder, uint8_t *turn);

// per layer, its own animation (R2): the table entry (LED_ANIM_NONE for none) and its LED_ANIM_TARGET_*s (layers.c)
typedef struct {
    uint8_t entry, targets;
} layer_anim_t;

// both halves: a layer's own animation if it runs on target (a LED_ANIM_TARGET_*); NULL for none
const led_anim_t *layer_anim_for(uint8_t layer, uint8_t target);
// both halves: led's colour hsv (its v the brightness) as the animation has it now, into *out; false where it leaves
// the led alone (white, which shows the base effect). wave: a layer's animation on the leds that fall through it, where
// construction runs as diagonal stripes moving across the board instead of the whole led blinking
bool led_anim_rgb(uint16_t led, hsv_t hsv, const led_anim_t *anim, bool wave, rgb_t *out);
// both halves: sets led as led_anim_rgb has it
void led_anim_draw(uint16_t led, hsv_t hsv, const led_anim_t *anim, bool wave);
// whether an entry can be drawn: a known effect and a period
bool led_anim_valid(const led_anim_t *anim);

// demo mode (R5, 5.34.0): every key, dpad and encoder led, the layer fin and WLED run each of the board's presets in
// turn, LED_ANIM_DEMO_MS each, from `at` (g_rgb_timer, the same on both halves), until a key is pressed. the master
// starts it from the host's _DEMO packet and keeps the slave in step through the ui sync
// or, to test the leds (6.12.0), a rainbow that runs from left to right over every led of both halves, whatever the
// layers have there; WLED and the pedals run a rainbow of their own then
typedef enum { LED_DEMO_OFF, LED_DEMO_PRESETS, LED_DEMO_WAVE } led_demo_t; // as _DEMO's type_id has them; the ui sync has 2 bits for it
#ifndef LED_ANIM_DEMO_MS
#    define LED_ANIM_DEMO_MS 6000
#endif
void              led_anim_demo_start(led_demo_t demo);   // master: from the host; wakes the keyboard
void              led_anim_demo_stop(void);               // master
void              led_anim_demo_task(void);               // master, every pass: a key press ends it; WLED follows each preset
void              led_anim_demo_set(led_demo_t demo, uint32_t at); // slave: from the ui sync
led_demo_t        led_anim_demo_on(uint32_t *at);          // both halves: which one is on, and since when
bool              led_anim_demo_awake(void);               // both halves: one started less than SCREEN_TIMEOUT ago, which counts as input
void              led_anim_wave_draw(uint16_t base);       // both halves: the wave on all of this half's leds, from its first one
const led_anim_t *led_anim_demo(void);                     // both halves: the preset running now; NULL when off
