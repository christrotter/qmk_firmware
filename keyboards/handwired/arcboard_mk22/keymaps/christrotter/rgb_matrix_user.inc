// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// custom rgb matrix effects. qmk includes this twice: once in rgb_matrix.h to number the effects
// (RGB_MATRIX_CUSTOM_<name>), and once in rgb_matrix.c with RGB_MATRIX_CUSTOM_EFFECT_IMPLS for the code.
// the sleep effects are switched in by rgb_sleep_task (rgb_ledmaps.c) while the displays sleep; the sparkle's palette
// and sleep state are the display's, so it needs quantum painter.

#if defined(QUANTUM_PAINTER_ENABLE)
RGB_MATRIX_EFFECT(SLEEP_SPARKLE)
#    ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#        include "ui.h"

_Static_assert(SLEEP_SPARKLE_PER_SEC > 0 && SLEEP_SPARKLE_PER_SEC <= 1000, "SLEEP_SPARKLE_PER_SEC must be 1-1000");
_Static_assert(SLEEP_SPARKLE_TWINKLE_MS >= 2 && SLEEP_SPARKLE_TWINKLE_MS < 32768, "SLEEP_SPARKLE_TWINKLE_MS must be 2-32767");
_Static_assert(SLEEP_SPARKLE_MAX_LIT > 0 && SLEEP_SPARKLE_MAX_LIT <= RGB_LEDS_PER_HALF, "SLEEP_SPARKLE_MAX_LIT must be 1-RGB_LEDS_PER_HALF");
_Static_assert(RGB_LEDS_PER_HALF <= 255, "sleep sparkle stores led offsets in a uint8_t");
#        define SLEEP_SPARKLE_INTERVAL_MS (1000 / SLEEP_SPARKLE_PER_SEC)
#        ifndef SLEEP_SPARKLE_DITHER
#            error "SLEEP_SPARKLE_DITHER must be defined (0 or 1) in the keymap config.h"
#        endif

// every led on the half twinkles softly in the sparkle panel's palette: every SLEEP_SPARKLE_INTERVAL_MS a random unlit
// led takes a colour, eases up to SLEEP_SPARKLE_BRIGHTNESS and back down over SLEEP_SPARKLE_TWINKLE_MS, and is black
// otherwise. each half runs its own, so they don't match.
// a fade that low only has ~60 whole steps per channel, and the bottom few (1 -> 2 is twice as bright) look like jumps,
// so the level is worked out in float on a perceptual curve and each channel is dithered between its two nearest
// steps, frame to frame, carrying the remainder over so the average is exact. twinkles live in a small pool rather
// than per led, so the float work is only for the lit ones (~PER_SEC x TWINKLE_MS / 1000).
// qmk renders an effect in chunks of leds over several loop passes (params->iter, RGB_MATRIX_USE_LIMITS): new twinkles
// start on the first chunk, and each chunk draws only the twinkles inside it, so each one is still worked out once a frame
typedef struct {
    rgb_t    colour; // at full brightness
    float    error[3];
    uint16_t started;
    uint8_t  led; // offset from this half's first led
    bool     lit;
} sleep_twinkle_t;

static sleep_twinkle_t sleep_twinkles[SLEEP_SPARKLE_MAX_LIT];

static void sleep_sparkle_spawn(uint16_t now) {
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

static void sleep_sparkle_draw(sleep_twinkle_t *tw, uint16_t now, uint16_t base) {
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
#        if SLEEP_SPARKLE_DITHER
        const float acc = target + tw->error[c];
        out[c]          = (uint8_t)acc;
        tw->error[c]    = acc - out[c];
#        else
        out[c] = (uint8_t)(target + 0.5f);
#        endif
    }
    rgb_matrix_set_color(base + tw->led, out[0], out[1], out[2]);
}

static bool SLEEP_SPARKLE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    const uint16_t base = is_keyboard_left() ? 0 : RGB_LEDS_PER_HALF;
    const uint16_t now  = (uint16_t)g_rgb_timer; // fixed for the frame, so every chunk agrees

    if (params->init) {
        // a fresh sleep starts dark rather than resuming the last one's twinkles
        memset(sleep_twinkles, 0, sizeof(sleep_twinkles));
    }
    if (params->iter == 0) {
        sleep_sparkle_spawn(now);
    }
    for (led_index_t i = led_min; i < led_max; i++) {
        rgb_matrix_set_color(i, 0, 0, 0);
    }
    for (uint8_t t = 0; t < SLEEP_SPARKLE_MAX_LIT; t++) {
        sleep_twinkle_t *tw = &sleep_twinkles[t];
        if (tw->lit && base + tw->led >= led_min && base + tw->led < led_max) {
            sleep_sparkle_draw(tw, now, base);
        }
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#    endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#endif     // QUANTUM_PAINTER_ENABLE
