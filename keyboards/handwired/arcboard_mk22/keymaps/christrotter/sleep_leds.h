// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// this half's leds asleep and on the way there and back (sleep-mode.md): the sleep sparkle, and the cross-fade between it
// and the normal look (sleep_fade.h). the display's sleep state and palette are in it, so it needs quantum painter
#pragma once

#include <stdbool.h>
#include <stdint.h>

// both halves, once a frame before anything is drawn over the effect: takes up falling asleep and waking. true while the
// normal look isn't all there is, so sleep_leds_mix is needed after drawing it
bool sleep_leds_step(bool asleep);
// both halves: the leds hold the normal look; replaces it as far as the fade has it
void sleep_leds_mix(void);
// asleep, and nothing of the normal look is left, so the sleep effect can take over
bool sleep_leds_replaced(void);

// the sleep sparkle, for its rgb matrix effect (rgb_matrix_user.inc): once a frame, then draw for each run of leds
void sleep_sparkle_step(void);
void sleep_sparkle_draw(uint16_t led_min, uint16_t led_max);
