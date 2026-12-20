// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led-animations.md, R1, 5.30.0): a key or dpad led can breathe, pulse, blink, show construction
// stripes or run a rainbow, as set on the layer its colour comes from. a layer can have its own (R2, 5.31.0), on the
// leds that fall through it, its fin and WLED's layer segment. the animations the layers use are a table of
// resolved presets, compiled into layers.c from the board template (gen-layers.py) or replaced by the layer file's
// (layers_overlay.c, entry kinds 9 and 10)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"

enum { LED_ANIM_BREATHE = 1, LED_ANIM_PULSE = 2, LED_ANIM_BLINK = 3, LED_ANIM_CONSTRUCTION = 4, LED_ANIM_RAINBOW = 5, LED_ANIM_EFFECTS };
// a led_anim_t's flags
enum { LED_ANIM_STAGGER = 1, LED_ANIM_COLOUR = 2, LED_ANIM_COLOUR2 = 4 };
// what a layer's own animation (R2) runs on: the leds that fall through it to a lower layer, its fin, WLED's layer segment
enum { LED_ANIM_TARGET_LEDS = 1, LED_ANIM_TARGET_FIN = 2, LED_ANIM_TARGET_WLED = 4, LED_ANIM_TARGETS = 7 };
#define LED_ANIM_NONE 255 // a map's cell with no animation
#define LED_ANIMS_MAX 32  // table entries; gen-layers.py's ANIM_TABLE_MAX and qmk-hid-host's say the same

// one animation, resolved: its effect, how far towards colour2 (or dark) it goes (0-100), one cycle in ms, its colour
// (over the led's own, with LED_ANIM_COLOUR) and colour2 (black without LED_ANIM_COLOUR2), and LED_ANIM_STAGGER to
// offset each led's phase by its x
typedef struct {
    uint8_t  effect;
    uint8_t  depth;
    uint16_t period;
    uint8_t  h, s, h2, s2;
    uint8_t  flags;
} led_anim_t;

// per layer, each key led's table entry in LEDMAP's order, and each dpad led's in DPADMAP's (layers.c)
typedef uint8_t key_animmap[RGB_LEDMAP_PER_HALF * 2];
typedef uint8_t dpad_animmap[RGB_DPAD_COUNT * 2];

// both halves: a key led's (index as ledmaps[]': LEDMAP's order over both halves) or a dpad led's (DPADMAP's) animation
// on a layer; NULL for none
const led_anim_t *led_anim_for(uint8_t layer, bool dpad, uint16_t index);
// an encoder's turn style (R4): the side it heads towards lights (as before 5.33.0), or a meter
enum { LED_ANIM_TURN_SIDES = 1, LED_ANIM_TURN_METER = 2 };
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
#ifndef LED_ANIM_DEMO_MS
#    define LED_ANIM_DEMO_MS 6000
#endif
void              led_anim_demo_start(void);              // master: from the host
void              led_anim_demo_stop(void);               // master
void              led_anim_demo_task(void);               // master, every pass: a key press ends it; WLED follows each preset
void              led_anim_demo_set(bool on, uint32_t at); // slave: from the ui sync
bool              led_anim_demo_on(uint32_t *at);          // both halves: whether it's on, and since when
const led_anim_t *led_anim_demo(void);                     // both halves: the preset running now; NULL when off
