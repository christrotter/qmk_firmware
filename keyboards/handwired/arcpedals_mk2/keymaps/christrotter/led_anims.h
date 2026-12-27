// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations on the pedals (the mk22's led-animations.md, R6, 1.6.0): a pedal's led animates as its layers have
// it (rgb_ledmaps.c), a layer's own animation runs on the pedal leds that fall through it and on the
// indicators, and the keyboard's demo runs here too. the effects are the mk22's (its led_anims.c; keep the maths in
// step), timed off the keyboard's clock, which its _LAYER_STATE carries, so the pedals breathe with the keys
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "../../../arcboard_mk22/keymaps/christrotter/layer_fields.h" // led_anim_t and its numbers

// the demo's animation as the keyboard sends it: effect, depth, period (2, big-endian), h, s, h2, s2, flags.
// false (and *out cleared) when it can't be drawn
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
// both feet, once a frame, when the foot's leds (from first) hold their normal look: while the keyboard sleeps (its
// _LAYER_STATE, the mk22's 5.40.0) they twinkle in its sparkle palette instead (1.7.0), and falling asleep and waking
// they cross-fade over the keyboard's times (2.2.0). does nothing while it's awake
void led_anims_sleep_mix(uint8_t first);
