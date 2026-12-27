// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// how the leds go to sleep and wake (sleep-mode.md, 6.4.0). going to sleep, the normal look is replaced led by led: each
// led's turn comes at its own time, and it cross-fades to what it shows asleep. waking, they all fade in together.
// every led's level is worked out from when the last change was and what it had then, so a change halfway (a key pressed
// while the leds are still being replaced) carries on from what's on show.
// there's no qmk in it: the pedals build it too, and claude-tools/sleep-test tests it on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SLEEP_FADE_NORMAL 255 // a level: how much of its normal look a led has, 0 (as it is asleep) to this

typedef struct {
    // set by whoever has the leds
    uint8_t *turns;      // [count] when in the replacing a led's turn comes, 0 first, 255 last
    uint8_t *from;       // [count] each led's level at the last change
    uint16_t count;      // leds
    uint16_t replace_ms; // from falling asleep until the last led is replaced; 0 = at once
    uint16_t led_ms;     // one led's cross-fade, out of replace_ms
    uint16_t wake_ms;    // from waking until the normal look is all there; 0 = at once
    // its own
    uint32_t since; // the last change
    bool     asleep;
    bool     changing; // not there yet
} sleep_fade_t;

// falls asleep or wakes at now (ms, any clock that wraps at 32 bits), from whatever the leds show
void sleep_fade_set(sleep_fade_t *fade, bool asleep, uint32_t now);
// once a frame: whether the leds show anything but the normal look
bool sleep_fade_step(sleep_fade_t *fade, uint32_t now);
// a led's level now
uint8_t sleep_fade_level(const sleep_fade_t *fade, uint16_t led, uint32_t now);
// one channel of a led at a level, between its normal and its sleeping value
uint8_t sleep_fade_mix(uint8_t normal, uint8_t sleeping, uint8_t level);
