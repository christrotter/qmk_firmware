// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations on the pedals (led_anims.h; the mk22's led-animations.md, R6). the effects are the mk22's led_anims.c's
// maths, timed off g_rgb_timer (which qmk keeps in step on both feet) plus the keyboard's lead over it, so the pedals
// animate with the keyboard. the master works that lead out from the keyboard's _LAYER_STATE, which comes through the
// host's relay: each packet's keyboard time less this foot's is the lead less however long the packet took, so the
// largest of the last CLOCK_SAMPLES (the quickest) is kept, and the window lets it follow the two clocks drifting apart

#include QMK_KEYBOARD_H
#include <string.h>
#include "lib/lib8tion/lib8tion.h"
#include "transactions.h"
#include "ws2812.h"
#include "led_anims.h"
#include "../../../arcboard_mk22/keymaps/christrotter/sleep_fade.h"

#define CLOCK_SAMPLES 8          // _LAYER_STATEs whose lead is kept: 16 s of the keyboard's 2 s resend
#define CLOCK_SYNC_MS 2000       // master: the other foot's clock and demo again this often, even if unchanged
#define CLOCK_SYNC_RETRY_MS 100  // after a failed rpc
#define WAVE_STRIPES 24          // construction as a layer's wave: the mk22's (keyboard.json units)
#define SLEEP_PALETTE_BYTES 10   // the keyboard's _LAYER_STATE asleep, bytes 14-23: rainbow, then three colours as rgb
#define SLEEP_TIMES_AT 24        // and bytes 24-27: ms to fall asleep and to wake, big-endian (the mk22's 6.4.0; 0 before, at once)
#define SLEEP_COLOURS 3
#define SLEEP_LEDS 8             // a foot's
#ifndef SLEEP_SPARKLE_BRIGHTNESS // keymap config.h, with the rgb matrix ledmaps
#    define SLEEP_SPARKLE_BRIGHTNESS 60
#    define SLEEP_SPARKLE_TWINKLE_MS 5000
#    define SLEEP_SPARKLE_INTERVAL_MS 800
#    define SLEEP_FADE_LED_MS 2000
#endif

bool led_anim_valid(const led_anim_t *anim) {
    return anim->effect >= LED_ANIM_BREATHE && anim->effect < LED_ANIM_EFFECTS && anim->period > 0;
}

bool led_anim_read(const uint8_t *b, led_anim_t *out) {
    *out = (led_anim_t){
        .effect = b[0],
        .depth  = MIN(b[1], 100),
        .period = (uint16_t)b[2] << 8 | b[3],
        .h      = b[4],
        .s      = b[5],
        .h2     = b[6],
        .s2     = b[7],
        .flags  = b[8],
    };
    if (led_anim_valid(out)) return true;
    memset(out, 0, sizeof(*out));
    return false;
}

// MARK: the keyboard's clock and demo

// what the other foot needs: the lead, whether it's known, the demo, the keyboard's sleep
typedef struct { // not packed: its demo is pointed at; both feet run the same build
    uint8_t    flags; // 1 the lead is known, 2 a demo, 4 the keyboard sleeps (1.7.0)
    uint32_t   lead;
    led_anim_t demo;
    uint8_t    palette[SLEEP_PALETTE_BYTES]; // asleep: the keyboard's sparkle palette, 1 for rainbow then three rgb
    uint16_t   replace_ms, wake_ms;          // how long the keyboard takes to fall asleep and to wake (2.2.0)
} clock_sync_t;
_Static_assert(sizeof(clock_sync_t) <= RPC_M2S_BUFFER_SIZE, "clock_sync_t doesn't fit the split rpc buffer");

static clock_sync_t kb_clock;         // both feet: what's in use
static uint32_t     samples[CLOCK_SAMPLES];
static uint8_t      sample_count, sample_next;
static bool         clock_dirty = true; // master: the other foot hasn't had this one
static clock_sync_t incoming;       // slave: copied in on the serial thread
static volatile bool incoming_ready;

static uint32_t anim_time(void) {
    return g_rgb_timer + ((kb_clock.flags & 1) ? kb_clock.lead : 0);
}

const led_anim_t *led_anim_demo(void) {
    return (kb_clock.flags & 2) && led_anim_valid(&kb_clock.demo) ? &kb_clock.demo : NULL;
}

// the largest lead of the window, compared as differences from the newest so a wrap doesn't upset it
static uint32_t window_lead(void) {
    const uint32_t newest = samples[(sample_next + CLOCK_SAMPLES - 1) % CLOCK_SAMPLES];
    int32_t        most   = 0;
    for (uint8_t i = 0; i < sample_count; i++) {
        const int32_t d = (int32_t)(samples[i] - newest);
        if (d > most) most = d;
    }
    return newest + most;
}

void led_anims_keyboard_state(const uint8_t *data) {
    const uint8_t flags = data[9];
    if (!(flags & 1)) return; // a keyboard older than 5.35.0: no clock in it
    // asleep (the mk22's 5.40.0): its sparkle palette instead of a demo, which sleeping ends
    const bool asleep = flags & 4;
    uint8_t    palette[SLEEP_PALETTE_BYTES] = {0};
    if (asleep) {
        memcpy(palette, &data[14], sizeof(palette));
        // with the sleep itself, which marks the other foot's copy as old
        kb_clock.replace_ms = (uint16_t)data[SLEEP_TIMES_AT] << 8 | data[SLEEP_TIMES_AT + 1];
        kb_clock.wake_ms    = (uint16_t)data[SLEEP_TIMES_AT + 2] << 8 | data[SLEEP_TIMES_AT + 3];
    }
    samples[sample_next] = ((uint32_t)data[10] << 24 | (uint32_t)data[11] << 16 | (uint32_t)data[12] << 8 | data[13]) - g_rgb_timer;
    sample_next          = (sample_next + 1) % CLOCK_SAMPLES;
    if (sample_count < CLOCK_SAMPLES) sample_count++;
    const uint32_t lead = window_lead();
    led_anim_t     demo = {0};
    if ((flags & 2) && !asleep) led_anim_read(&data[14], &demo);
    const uint8_t now = 1 | (led_anim_valid(&demo) ? 2 : 0) | (asleep ? 4 : 0);
    if (lead != kb_clock.lead || now != kb_clock.flags || memcmp(&demo, &kb_clock.demo, sizeof(demo)) ||
        memcmp(palette, kb_clock.palette, sizeof(palette))) {
        kb_clock.lead  = lead;
        kb_clock.flags = now;
        kb_clock.demo  = demo;
        memcpy(kb_clock.palette, palette, sizeof(palette));
        clock_dirty = true;
    }
}

void led_anims_keyboard_gone(void) {
    if (kb_clock.flags & (2 | 4)) {
        kb_clock.flags &= ~(2 | 4);
        memset(&kb_clock.demo, 0, sizeof(kb_clock.demo));
        memset(kb_clock.palette, 0, sizeof(kb_clock.palette));
        clock_dirty = true;
    }
}

// slave, on the serial thread mid-transaction: only copies; led_anims_task takes it
static void anims_rpc_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(incoming)) return;
    memcpy(&incoming, in_data, sizeof(incoming));
    incoming_ready = true;
}

void led_anims_post_init(void) {
    transaction_register_rpc(RPC_ID_USER_ANIMS, anims_rpc_handler);
}

void led_anims_task(void) {
    static uint32_t last;
    static bool     failed;
    if (!is_keyboard_master()) {
        if (incoming_ready) {
            incoming_ready = false;
            memcpy(&kb_clock, &incoming, sizeof(kb_clock));
        }
        return;
    }
    const uint32_t wait = failed ? CLOCK_SYNC_RETRY_MS : clock_dirty ? 0 : CLOCK_SYNC_MS;
    if (wait && timer_elapsed32(last) < wait) return;
    last   = timer_read32();
    failed = !transaction_rpc_send(RPC_ID_USER_ANIMS, sizeof(kb_clock), &kb_clock);
    if (!failed) clock_dirty = false;
}

// MARK: the effects (the mk22's led_anims.c)

// how far towards colour2 (or dark) the effect is at this point of its cycle, 0-255
static uint8_t effect_level(uint8_t effect, uint8_t phase) {
    switch (effect) {
        case LED_ANIM_BREATHE:
            return 255 - cos8(phase);
        case LED_ANIM_PULSE:
            return phase < 32 ? 255 - phase * 8 : (uint16_t)(phase - 32) * 255 / 223;
        case LED_ANIM_BLINK:
        case LED_ANIM_CONSTRUCTION:
            return phase < 128 ? 0 : 255;
        default:
            return 0;
    }
}

bool led_anim_rgb(uint8_t led, hsv_t hsv, const led_anim_t *anim, bool wave, rgb_t *out) {
    uint32_t t = anim_time();
    if (anim->flags & LED_ANIM_STAGGER) {
        t += (uint32_t)g_led_config.point[led].x * anim->period / 224;
    }
    uint8_t phase = (uint32_t)(t % anim->period) * 256 / anim->period;
    if (wave && anim->effect == LED_ANIM_CONSTRUCTION) {
        const uint16_t across = g_led_config.point[led].x + g_led_config.point[led].y;
        phase = (uint8_t)(phase - (uint8_t)((uint32_t)(across % WAVE_STRIPES) * 256 / WAVE_STRIPES));
    }
    if (anim->flags & LED_ANIM_COLOUR) {
        hsv.h = anim->h;
        hsv.s = anim->s;
    }
    if (anim->effect == LED_ANIM_RAINBOW) {
        hsv.h += phase;
        if (hsv.s < 128) hsv.s = 255;
        *out = hsv_to_rgb(hsv);
        return true;
    }
    if (!(hsv.h || hsv.s)) return false;
    const rgb_t   from   = hsv_to_rgb(hsv);
    const rgb_t   to     = anim->flags & LED_ANIM_COLOUR2 ? hsv_to_rgb((hsv_t){anim->h2, anim->s2, hsv.v}) : (rgb_t){0, 0, 0};
    const uint8_t amount = scale8(effect_level(anim->effect, phase), (uint16_t)MIN(anim->depth, 100) * 255 / 100);
    *out = (rgb_t){blend8(from.r, to.r, amount), blend8(from.g, to.g, amount), blend8(from.b, to.b, amount)};
    return true;
}

// MARK: the keyboard's sleep

// while the keyboard sleeps every led on the foot twinkles softly in its sparkle palette, as the keyboard's own sleep
// sparkle (its rgb_matrix_user.inc) and WLED do: every SLEEP_SPARKLE_INTERVAL_MS a random unlit led takes one of the
// palette's colours (a random hue for rainbow), eases up to SLEEP_SPARKLE_BRIGHTNESS and back down over
// SLEEP_SPARKLE_TWINKLE_MS, and is black otherwise. each foot runs its own, so they don't match (nor do the mk22's halves)
typedef struct {
    rgb_t    colour; // at full brightness
    uint16_t started;
    bool     lit;
} sleep_twinkle_t;

static sleep_twinkle_t sleep_twinkles[SLEEP_LEDS];

static rgb_t sleep_colour(void) {
    if (kb_clock.palette[0]) return hsv_to_rgb((hsv_t){random8(), 255, 255});
    const uint8_t *c = &kb_clock.palette[1 + 3 * random8_max(SLEEP_COLOURS)];
    return (rgb_t){c[0], c[1], c[2]};
}

// the foot's twinkles now, into out
static void sleep_sparkle(rgb_t *out) {
    static uint16_t last_spawn;
    const uint16_t  now = (uint16_t)g_rgb_timer;
    if ((kb_clock.flags & 4) && TIMER_DIFF_16(now, last_spawn) >= SLEEP_SPARKLE_INTERVAL_MS) { // waking, no new ones
        last_spawn          = now;
        sleep_twinkle_t *tw = &sleep_twinkles[random8_max(SLEEP_LEDS)];
        if (!tw->lit) *tw = (sleep_twinkle_t){.colour = sleep_colour(), .started = now, .lit = true}; // a busy pick skips
    }
    for (uint8_t i = 0; i < SLEEP_LEDS; i++) {
        sleep_twinkle_t *tw      = &sleep_twinkles[i];
        const uint16_t   elapsed = TIMER_DIFF_16(now, tw->started);
        if (!tw->lit || elapsed >= SLEEP_SPARKLE_TWINKLE_MS) {
            tw->lit = false;
            out[i]  = (rgb_t){0, 0, 0};
            continue;
        }
        // 0 -> 1 -> 0, smoothstepped, then a ~2.5 gamma: the keyboard's curve, rounded (its SLEEP_SPARKLE_DITHER 0)
        const float half = SLEEP_SPARKLE_TWINKLE_MS / 2.0f;
        const float x    = (elapsed < half ? elapsed : SLEEP_SPARKLE_TWINKLE_MS - elapsed) / half;
        const float p    = x * x * (3.0f - 2.0f * x);
        const float gain = (p * p + p * p * p) / 2.0f * (SLEEP_SPARKLE_BRIGHTNESS / 255.0f);
        out[i] = (rgb_t){(uint8_t)(tw->colour.r * gain + 0.5f), (uint8_t)(tw->colour.g * gain + 0.5f), (uint8_t)(tw->colour.b * gain + 0.5f)};
    }
}

// a foot's leds as they'll be flushed: qmk's ws2812 driver keeps them in here, and rgb_matrix can't read them back
extern ws2812_led_t ws2812_leds[WS2812_LED_COUNT];
_Static_assert(WS2812_LED_COUNT >= SLEEP_LEDS, "the ws2812 driver has fewer leds than a foot");

// as the keyboard's sleep_leds.c: falling asleep, the leds are replaced one by one in an order that's new each time, and
// waking they fade in together, over the keyboard's own times
void led_anims_sleep_mix(uint8_t first) {
    static uint8_t      turns[SLEEP_LEDS], from[SLEEP_LEDS];
    static sleep_fade_t fade   = {.turns = turns, .from = from, .count = SLEEP_LEDS, .led_ms = SLEEP_FADE_LED_MS};
    const bool          asleep = kb_clock.flags & 4;
    if (asleep != fade.asleep) {
        if (asleep) {
            if (!fade.changing) memset(sleep_twinkles, 0, sizeof(sleep_twinkles)); // not the last sleep's
            // evenly spread, as there are few: shuffled, not picked at random
            for (uint8_t i = 0; i < SLEEP_LEDS; i++) {
                const uint8_t other = random8_max(i + 1);
                turns[i]            = turns[other];
                turns[other]        = i * 255 / (SLEEP_LEDS - 1);
            }
        }
        sleep_fade_set(&fade, asleep, g_rgb_timer);
        fade.replace_ms = kb_clock.replace_ms;
        fade.wake_ms    = kb_clock.wake_ms;
    }
    if (!sleep_fade_step(&fade, g_rgb_timer)) return;
    rgb_t sleeping[SLEEP_LEDS];
    sleep_sparkle(sleeping);
    for (uint8_t i = 0; i < SLEEP_LEDS; i++) {
        const uint8_t      level  = sleep_fade_level(&fade, i, g_rgb_timer);
        const ws2812_led_t normal = ws2812_leds[i];
        rgb_matrix_set_color(first + i, sleep_fade_mix(normal.r, sleeping[i].r, level), sleep_fade_mix(normal.g, sleeping[i].g, level),
                             sleep_fade_mix(normal.b, sleeping[i].b, level));
    }
}
