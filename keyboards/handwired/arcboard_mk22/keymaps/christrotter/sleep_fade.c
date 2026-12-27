// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "sleep_fade.h"

void sleep_fade_set(sleep_fade_t *fade, bool asleep, uint32_t now) {
    if (asleep == fade->asleep) return;
    for (uint16_t led = 0; led < fade->count; led++) {
        fade->from[led] = sleep_fade_level(fade, led, now);
    }
    fade->asleep   = asleep;
    fade->since    = now;
    fade->changing = true;
}

bool sleep_fade_step(sleep_fade_t *fade, uint32_t now) {
    // kept as a flag, so the clock coming round again in 49 days doesn't start it over
    if (fade->changing && now - fade->since >= (fade->asleep ? fade->replace_ms : fade->wake_ms)) {
        fade->changing = false;
    }
    return fade->asleep || fade->changing;
}

uint8_t sleep_fade_level(const sleep_fade_t *fade, uint16_t led, uint32_t now) {
    if (!fade->changing) return fade->asleep ? 0 : SLEEP_FADE_NORMAL;
    const uint32_t elapsed = now - fade->since;
    const uint8_t  from    = fade->from[led];
    if (!fade->asleep) {
        if (elapsed >= fade->wake_ms) return SLEEP_FADE_NORMAL;
        return from + (SLEEP_FADE_NORMAL - from) * elapsed / fade->wake_ms;
    }
    const uint16_t led_ms = fade->led_ms < fade->replace_ms ? fade->led_ms : fade->replace_ms;
    const uint32_t turn   = (uint32_t)fade->turns[led] * (fade->replace_ms - led_ms) / 255;
    if (elapsed < turn) return from;
    if (elapsed - turn >= led_ms) return 0;
    return from - from * (elapsed - turn) / led_ms;
}

// how bright something is at a level, of 255 * 255: squared, since equal steps of a led's value look bigger the darker
// it is, and a straight fade would seem to be over early
static uint32_t gain(uint8_t level) {
    return (uint32_t)level * level;
}

uint8_t sleep_fade_mix(uint8_t normal, uint8_t sleeping, uint8_t level) {
    return (normal * gain(level) + sleeping * gain(255 - level) + 255 * 255 / 2) / (255 * 255);
}
