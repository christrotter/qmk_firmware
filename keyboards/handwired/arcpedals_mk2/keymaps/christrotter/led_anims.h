// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations on the pedals (the mk22's led-animations.md, R6, 1.6.0): a pedal's led animates as the layer its colour
// comes from has it, a layer's (or app profile's) own animation runs on the pedal leds that fall through it and on the
// indicators, and the keyboard's demo runs here too. the effects are the mk22's (its led_anims.c; keep the maths in
// step), timed off the keyboard's clock, which its _LAYER_STATE carries, so the pedals breathe with the keys
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"

enum { LED_ANIM_BREATHE = 1, LED_ANIM_PULSE = 2, LED_ANIM_BLINK = 3, LED_ANIM_CONSTRUCTION = 4, LED_ANIM_RAINBOW = 5, LED_ANIM_EFFECTS };
// a led_anim_t's flags
enum { LED_ANIM_STAGGER = 1, LED_ANIM_COLOUR = 2, LED_ANIM_COLOUR2 = 4 };
// what a layer's own animation runs on: the pedal leds that fall through it, the indicators (the keyboard's fin; WLED's
// is the keyboard's)
enum { LED_ANIM_TARGET_LEDS = 1, LED_ANIM_TARGET_FIN = 2, LED_ANIM_TARGET_WLED = 4, LED_ANIM_TARGETS = 7 };
#define LED_ANIM_NONE 255 // a cell with no animation
#define LED_ANIM_BYTES 9  // an animation on the wire: effect, depth, period (2, big-endian), h, s, h2, s2, flags

// one animation, resolved, as the mk22's: its effect, how far towards colour2 (or dark) it goes (0-100), one cycle in
// ms, its colour (over the led's own, with LED_ANIM_COLOUR) and colour2 (black without LED_ANIM_COLOUR2)
typedef struct {
    uint8_t  effect;
    uint8_t  depth;
    uint16_t period;
    uint8_t  h, s, h2, s2;
    uint8_t  flags;
} led_anim_t;

// an animation from its LED_ANIM_BYTES; false (and *out cleared) when it can't be drawn
bool led_anim_read(const uint8_t *bytes, led_anim_t *out);
// whether an entry can be drawn: a known effect and a period
bool led_anim_valid(const led_anim_t *anim);
// led's colour as the animation has it now; false where it leaves the led alone (white, which shows the base effect).
// wave: a layer's animation on the leds that fall through it (construction as stripes)
bool led_anim_rgb(uint8_t led, hsv_t hsv, const led_anim_t *anim, bool wave, rgb_t *out);

// both feet: registers the rpc that carries the clock to the other foot
void led_anims_post_init(void);
// master: the keyboard's _LAYER_STATE (bytes 9-22: its clock and the demo's preset; the mk22's 5.35.0)
void led_anims_keyboard_state(const uint8_t *data);
// master: the keyboard went quiet (no _LAYER_STATE): its demo ends; the clock keeps its last offset
void led_anims_keyboard_gone(void);
// both feet, every housekeeping pass: the master keeps the other foot's clock and demo current
void led_anims_task(void);
// both feet: the demo's preset running now; NULL with no demo
const led_anim_t *led_anim_demo(void);
// both feet, every frame: while the keyboard sleeps (its _LAYER_STATE, the mk22's 5.40.0), twinkles leds first to
// first + count - 1 in its sparkle palette and says true; false, drawing nothing, while it's awake (1.7.0)
bool led_anims_sleep_draw(uint8_t first, uint8_t count);

// the rpc the master sends the other foot: the clock and demo (op 0) and the app profile's animations (app_profile.c,
// op 1), one id for both (RPC_ID_USER_ANIMS)
enum { ANIMS_RPC_CLOCK = 0, ANIMS_RPC_PROFILE = 1 };
// slave: app_profile.c's part of the rpc
void app_profile_anims_rpc(const uint8_t *in, uint8_t len);
