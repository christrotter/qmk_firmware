// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "sleep_leds.h"
#include QMK_KEYBOARD_H
#include <string.h>
#include "ws2812.h"
#include "lib/lib8tion/lib8tion.h" // random8
#include "sleep_fade.h"
#include "ui.h"

// global index of this half's first led
static uint16_t half_base(void) {
    return is_keyboard_left() ? 0 : RGB_LEDS_PER_HALF;
}

// MARK: the sparkle

_Static_assert(SLEEP_SPARKLE_PER_SEC > 0 && SLEEP_SPARKLE_PER_SEC <= 1000, "SLEEP_SPARKLE_PER_SEC must be 1-1000");
_Static_assert(SLEEP_SPARKLE_TWINKLE_MS >= 2 && SLEEP_SPARKLE_TWINKLE_MS < 32768, "SLEEP_SPARKLE_TWINKLE_MS must be 2-32767");
_Static_assert(SLEEP_SPARKLE_MAX_LIT > 0 && SLEEP_SPARKLE_MAX_LIT <= RGB_LEDS_PER_HALF, "SLEEP_SPARKLE_MAX_LIT must be 1-RGB_LEDS_PER_HALF");
_Static_assert(RGB_LEDS_PER_HALF <= 255, "sleep sparkle stores led offsets in a uint8_t");
#define SLEEP_SPARKLE_INTERVAL_MS (1000 / SLEEP_SPARKLE_PER_SEC)
#ifndef SLEEP_SPARKLE_DITHER
#    error "SLEEP_SPARKLE_DITHER must be defined (0 or 1) in the keymap config.h"
#endif

// every led on the half twinkles softly in the sparkle panel's palette: every SLEEP_SPARKLE_INTERVAL_MS a random unlit
// led takes a colour, eases up to SLEEP_SPARKLE_BRIGHTNESS and back down over SLEEP_SPARKLE_TWINKLE_MS, and is black
// otherwise. each half runs its own, so they don't match.
// a fade that low only has ~60 whole steps per channel, and the bottom few (1 -> 2 is twice as bright) look like jumps,
// so the level is worked out in float on a perceptual curve and each channel is dithered between its two nearest
// steps, frame to frame, carrying the remainder over so the average is exact. twinkles live in a small pool rather
// than per led, so the float work is only for the lit ones (~PER_SEC x TWINKLE_MS / 1000).
// new twinkles start in step, and each run of leds draws only the twinkles inside it, so each is worked out once a frame
typedef struct {
    rgb_t    colour; // at full brightness
    float    error[3];
    uint16_t started;
    uint8_t  led; // offset from this half's first led
    bool     lit;
} sleep_twinkle_t;

static sleep_twinkle_t sleep_twinkles[SLEEP_SPARKLE_MAX_LIT];

void sleep_sparkle_step(void) {
    const uint16_t  now = (uint16_t)g_rgb_timer; // fixed for the frame, so every run of leds agrees
    static uint16_t last_spawn;
    if (TIMER_DIFF_16(now, last_spawn) < SLEEP_SPARKLE_INTERVAL_MS) {
        return;
    }
    last_spawn = now;
    // a free slot, and a led that isn't already twinkling; a busy pick just skips this spawn
    sleep_twinkle_t *slot = NULL;
    const uint8_t    led  = random8_max(RGB_LEDS_PER_HALF);
    for (uint8_t t = 0; t < SLEEP_SPARKLE_MAX_LIT; t++) {
        if (!sleep_twinkles[t].lit) {
            if (!slot) slot = &sleep_twinkles[t];
        } else if (sleep_twinkles[t].led == led) {
            return;
        }
    }
    if (!slot) {
        return;
    }
    hsv_t hsv      = ui_sparkle_colour();
    hsv.v          = 255;
    slot->colour   = hsv_to_rgb(hsv);
    slot->led      = led;
    slot->lit      = true;
    slot->started  = now;
    slot->error[0] = slot->error[1] = slot->error[2] = 0.0f;
}

static void draw_twinkle(sleep_twinkle_t *tw, uint16_t now) {
    const uint16_t elapsed = TIMER_DIFF_16(now, tw->started);
    if (elapsed >= SLEEP_SPARKLE_TWINKLE_MS) {
        tw->lit = false;
        return;
    }
    // 0 -> 1 -> 0 over the twinkle, smoothstepped so it starts and turns gently, then through a ~2.5 gamma
    // so equal steps in time look like equal steps in brightness
    const float   half    = SLEEP_SPARKLE_TWINKLE_MS / 2.0f;
    const float   x       = (elapsed < half ? elapsed : SLEEP_SPARKLE_TWINKLE_MS - elapsed) / half;
    const float   p       = x * x * (3.0f - 2.0f * x);
    const float   gain    = (p * p + p * p * p) / 2.0f * (SLEEP_SPARKLE_BRIGHTNESS / 255.0f);
    const uint8_t full[3] = {tw->colour.r, tw->colour.g, tw->colour.b};
    uint8_t       out[3];
    for (uint8_t c = 0; c < 3; c++) {
        const float target = full[c] * gain;
#if SLEEP_SPARKLE_DITHER
        const float acc = target + tw->error[c];
        out[c]          = (uint8_t)acc;
        tw->error[c]    = acc - out[c];
#else
        out[c] = (uint8_t)(target + 0.5f);
#endif
    }
    rgb_matrix_set_color(half_base() + tw->led, out[0], out[1], out[2]);
}

void sleep_sparkle_draw(uint16_t led_min, uint16_t led_max) {
    const uint16_t base = half_base();
    const uint16_t now  = (uint16_t)g_rgb_timer;
    for (uint16_t i = led_min; i < led_max; i++) {
        rgb_matrix_set_color(i, 0, 0, 0);
    }
    for (uint8_t t = 0; t < SLEEP_SPARKLE_MAX_LIT; t++) {
        sleep_twinkle_t *tw = &sleep_twinkles[t];
        if (tw->lit && base + tw->led >= led_min && base + tw->led < led_max) {
            draw_twinkle(tw, now);
        }
    }
}

// MARK: falling asleep and waking

_Static_assert(SLEEP_FADE_MS >= 0 && SLEEP_FADE_MS <= UINT16_MAX, "SLEEP_FADE_MS must be 0-65535");
_Static_assert(SLEEP_FADE_LED_MS >= 0 && SLEEP_FADE_LED_MS <= UINT16_MAX, "SLEEP_FADE_LED_MS must be 0-65535");
_Static_assert(SLEEP_WAKE_MS >= 0 && SLEEP_WAKE_MS <= UINT16_MAX, "SLEEP_WAKE_MS must be 0-65535");
_Static_assert(SLEEP_FADE_SCATTER >= 0 && SLEEP_FADE_SCATTER <= 100, "SLEEP_FADE_SCATTER must be 0-100");

// this half's leds as they'll be flushed, from its first one: qmk's ws2812 drivers keep them in here, and rgb_matrix has
// no way to read back what has been drawn
extern ws2812_led_t ws2812_leds[WS2812_LED_COUNT];
_Static_assert(WS2812_LED_COUNT >= RGB_LEDS_PER_HALF, "the ws2812 driver has fewer leds than a half");

static uint8_t      turns[RGB_LEDS_PER_HALF];
static uint8_t      from[RGB_LEDS_PER_HALF];
static sleep_fade_t fade = {
    .turns      = turns,
    .from       = from,
    .count      = RGB_LEDS_PER_HALF,
    .replace_ms = SLEEP_FADE_MS,
    .led_ms     = SLEEP_FADE_LED_MS,
    .wake_ms    = SLEEP_WAKE_MS,
};

// when each led's turn comes, anew for every sleep: from the keyboard's left edge to its right one, over both halves, and
// as far off that as SLEEP_FADE_SCATTER has it
static void pick_turns(void) {
    uint8_t left = UINT8_MAX, right = 0;
    for (uint16_t i = 0; i < RGB_MATRIX_LED_COUNT; i++) {
        left  = MIN(left, g_led_config.point[i].x);
        right = MAX(right, g_led_config.point[i].x);
    }
    const uint16_t base = half_base();
    for (uint8_t i = 0; i < RGB_LEDS_PER_HALF; i++) {
        const uint8_t across = (uint16_t)(g_led_config.point[base + i].x - left) * 255 / MAX(right - left, 1);
        turns[i]             = ((uint16_t)across * (100 - SLEEP_FADE_SCATTER) + (uint16_t)random8() * SLEEP_FADE_SCATTER) / 100;
    }
}

bool sleep_leds_step(bool asleep) {
    if (asleep != fade.asleep) {
        if (asleep) {
            if (!fade.changing) memset(sleep_twinkles, 0, sizeof(sleep_twinkles)); // not the last sleep's
            pick_turns();
        }
        sleep_fade_set(&fade, asleep, g_rgb_timer);
    }
    return sleep_fade_step(&fade, g_rgb_timer);
}

void sleep_leds_mix(void) {
    static ws2812_led_t normal[RGB_LEDS_PER_HALF];
    const uint16_t      base = half_base();
    memcpy(normal, ws2812_leds, sizeof(normal));
    if (SLEEP_RGB_MODE == RGB_MATRIX_CUSTOM_SLEEP_SPARKLE) {
        sleep_sparkle_step();
        sleep_sparkle_draw(base, base + RGB_LEDS_PER_HALF);
    } else { // qmk's own effects can't be drawn next to the normal look: the leds go dark, and the effect starts after
        for (uint8_t i = 0; i < RGB_LEDS_PER_HALF; i++) {
            rgb_matrix_set_color(base + i, 0, 0, 0);
        }
    }
    for (uint8_t i = 0; i < RGB_LEDS_PER_HALF; i++) {
        const uint8_t       level    = sleep_fade_level(&fade, i, g_rgb_timer);
        const ws2812_led_t *sleeping = &ws2812_leds[i];
        rgb_matrix_set_color(base + i, sleep_fade_mix(normal[i].r, sleeping->r, level), sleep_fade_mix(normal[i].g, sleeping->g, level),
                             sleep_fade_mix(normal[i].b, sleeping->b, level));
    }
}

bool sleep_leds_replaced(void) {
    return fade.asleep && !fade.changing;
}
