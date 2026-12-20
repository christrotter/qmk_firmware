// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led-animations.md, R1, 5.30.0): a key or dpad led can breathe, pulse, blink, show construction
// stripes or run a rainbow, as set on the layer its colour comes from. the animations the layers use are a table of
// resolved presets, compiled into layers.c from the board template (gen-layers.py) or replaced by the layer file's
// (layers_overlay.c, entry kinds 9 and 10)
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"

enum { LED_ANIM_BREATHE = 1, LED_ANIM_PULSE = 2, LED_ANIM_BLINK = 3, LED_ANIM_CONSTRUCTION = 4, LED_ANIM_RAINBOW = 5, LED_ANIM_EFFECTS };
// a led_anim_t's flags
enum { LED_ANIM_STAGGER = 1, LED_ANIM_COLOUR = 2, LED_ANIM_COLOUR2 = 4 };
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
// both halves: sets led to hsv (its v the brightness) as the animation has it now
void led_anim_draw(uint16_t led, hsv_t hsv, const led_anim_t *anim);
// whether an entry can be drawn: a known effect and a period
bool led_anim_valid(const led_anim_t *anim);
