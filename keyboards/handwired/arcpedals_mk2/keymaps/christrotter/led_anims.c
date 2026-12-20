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
#include "led_anims.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif

#define CLOCK_SAMPLES 8          // _LAYER_STATEs whose lead is kept: 16 s of the keyboard's 2 s resend
#define CLOCK_SYNC_MS 2000       // master: the other foot's clock and demo again this often, even if unchanged
#define CLOCK_SYNC_RETRY_MS 100  // after a failed rpc
#define WAVE_STRIPES 24          // construction as a layer's wave: the mk22's (keyboard.json units)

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

// what the other foot needs: the lead, whether it's known, the demo
typedef struct { // not packed: its demo is pointed at; both feet run the same build
    uint8_t    op; // ANIMS_RPC_CLOCK
    uint8_t    flags; // 1 the lead is known, 2 a demo
    uint32_t   lead;
    led_anim_t demo;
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
    samples[sample_next] = ((uint32_t)data[10] << 24 | (uint32_t)data[11] << 16 | (uint32_t)data[12] << 8 | data[13]) - g_rgb_timer;
    sample_next          = (sample_next + 1) % CLOCK_SAMPLES;
    if (sample_count < CLOCK_SAMPLES) sample_count++;
    const uint32_t lead = window_lead();
    led_anim_t     demo = {0};
    if (flags & 2) led_anim_read(&data[14], &demo);
    const uint8_t now = 1 | (led_anim_valid(&demo) ? 2 : 0);
    if (lead != kb_clock.lead || now != kb_clock.flags || memcmp(&demo, &kb_clock.demo, sizeof(demo))) {
        kb_clock.lead  = lead;
        kb_clock.flags = now;
        kb_clock.demo  = demo;
        clock_dirty = true;
    }
}

void led_anims_keyboard_gone(void) {
    if (kb_clock.flags & 2) {
        kb_clock.flags &= ~2;
        memset(&kb_clock.demo, 0, sizeof(kb_clock.demo));
        clock_dirty = true;
    }
}

// slave, on the serial thread mid-transaction: only copies; led_anims_task takes it
static void anims_rpc_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    const uint8_t *in = in_data;
    if (in_len < 1) return;
    if (in[0] == ANIMS_RPC_CLOCK && in_len == sizeof(incoming)) {
        memcpy(&incoming, in_data, sizeof(incoming));
        incoming_ready = true;
    }
#if defined(APP_PROFILE_ENABLE)
    if (in[0] == ANIMS_RPC_PROFILE) app_profile_anims_rpc(in, in_len);
#endif
}

void led_anims_post_init(void) {
    kb_clock.op = ANIMS_RPC_CLOCK;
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
