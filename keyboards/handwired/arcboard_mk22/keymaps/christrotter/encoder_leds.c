// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "encoder_leds.h"
#include "arcboard_mk22.h"
#include "keymap.h"
#include "led_anims.h"
#include "layers_run.h"
#if defined(VOLUME_LEDS_ENABLE)
#    include "volume_leds.h"
#endif

#define ENC_LED_ENCODERS 3 // per half: the ring and the two top encoders, by ENCODER_INDEX_*

enum turn { TURN_STILL, TURN_UP, TURN_DOWN, TURN_STATES };

typedef struct {
    uint8_t  start, count; // the segment, from this half's first led
    uint16_t side_a, side_b;
    uint8_t  brightness;
} enc_leds_t;

static const enc_leds_t enc_leds[ENC_LED_ENCODERS] = {
    [ENCODER_INDEX_TOP_LOWER] = {RGB_ENC1_START, RGB_ENC1_COUNT, RGB_ENC_SIDE_A, RGB_ENC_SIDE_B, ENCODER_BRIGHTNESS},
    [ENCODER_INDEX_TOP_UPPER] = {RGB_ENC2_START, RGB_ENC2_COUNT, RGB_ENC_SIDE_A, RGB_ENC_SIDE_B, ENCODER_BRIGHTNESS},
    [ENCODER_INDEX_RING]      = {RGB_RING_START, RGB_RING_COUNT, RGB_RING_SIDE_A, RGB_RING_SIDE_B, INDICATOR_BRIGHTNESS_RING},
};

// encoder_default_colours, [left, right][encoder][turn]: the board template's colours.encoders, generated into layers.c
_Static_assert(ENC_LED_ENCODERS == 3 && TURN_STATES == ENCODER_DEFAULT_TURNS, "encoder_default_colours' shape");

static uint8_t  enc_turn[ENC_LED_ENCODERS];    // the last step's direction, TURN_STILL once its hold is over
static uint32_t enc_turn_at[ENC_LED_ENCODERS]; // the last step
// how far each side has faded from the still colour to its turn colour, 0 to UINT16_MAX. the up and down sides fade
// apart, so a reversal crossfades: one side fades out as the other fades in
static uint16_t enc_level[ENC_LED_ENCODERS][2];
// the meter turn style (R4): how full each encoder's bar is, 0 to UINT16_MAX, and the way it last turned
static uint16_t enc_meter[ENC_LED_ENCODERS];
static uint8_t  enc_meter_turn[ENC_LED_ENCODERS];

#if defined(ENCODER_ENABLE)
_Static_assert(NUM_ENCODERS_LEFT == ENC_LED_ENCODERS && NUM_ENCODERS_RIGHT == ENC_LED_ENCODERS, "encoder_leds.c expects three encoders per half");

// each half reads its own steps from qmk's encoder queue, so the slave's need nothing over serial. the queue's
// enqueued count only goes up, and the newest events sit just before head whether or not they've since been dequeued
// (the master, every scan) or drained (the slave, once the master has them). the master's queue also holds the slave's
// steps, under the other half's indices, which are skipped
static void enc_leds_read_turns(uint32_t now) {
    static bool    started;
    static uint8_t seen;

    encoder_events_t events;
    encoder_retrieve_events(&events);
    uint8_t fresh = events.enqueued - seen;
    seen          = events.enqueued;
    if (!started) {
        started = true; // steps from before the first frame aren't shown
        return;
    }
    if (fresh > MAX_QUEUED_ENCODER_EVENTS) {
        fresh = MAX_QUEUED_ENCODER_EVENTS; // only the newest are still there, and only the last step per encoder matters
    }

    const uint8_t first = is_keyboard_left() ? 0 : NUM_ENCODERS_LEFT;
    const uint8_t up_cw = is_keyboard_left() ? LEFT_ENCODER_UP_CW : RIGHT_ENCODER_UP_CW;
    for (uint8_t age = fresh; age > 0; age--) { // oldest first, so an encoder's newest step wins
        const encoder_event_t event = events.queue[(events.head + MAX_QUEUED_ENCODER_EVENTS - age) % MAX_QUEUED_ENCODER_EVENTS];
        if (event.index < first || event.index >= first + ENC_LED_ENCODERS) {
            continue;
        }
        const uint8_t enc  = event.index - first;
        const bool    up   = (bool)event.clockwise == (bool)(up_cw & (1 << enc));
        enc_turn[enc]      = up ? TURN_UP : TURN_DOWN;
        enc_turn_at[enc]   = now;
        // the meter: a step the other way starts the bar again that way
        if (enc_meter_turn[enc] != enc_turn[enc]) enc_meter[enc] = 0;
        enc_meter_turn[enc] = enc_turn[enc];
        enc_meter[enc]      = MIN((uint32_t)enc_meter[enc] + UINT16_MAX / ENCODER_METER_STEPS + 1, UINT16_MAX);
    }
}
#endif

// an encoder's colour for a turn state, from the layer stack as a key led's (rgb_ledmaps.c's layer_stack_color).
// ___t___ goes on down; ___b___, or nothing set on any layer, is the template's colour (encoder_default_colours);
// ___o___ is off. colours are named by direction (ccw, cw), so up is whichever direction is this encoder's turn up
// as hsv, its v the brightness; false for off
static bool enc_leds_hsv(uint8_t half, uint8_t enc, uint8_t turn, bool up_is_cw, uint8_t brightness, hsv_t *out) {
#if defined(ENCODER_ENABLE)
    const uint8_t which   = turn == TURN_STILL ? ENCODER_LED_OWN : ((turn == TURN_UP) == up_is_cw ? ENCODER_LED_CW : ENCODER_LED_CCW);
    const uint8_t encoder = (half ? NUM_ENCODERS_LEFT : 0) + enc;
    for (int8_t layer = get_highest_layer(layer_state | default_layer_state); layer >= 0; layer--) {
        if (!layer_state_is(layer) && layer != 0) {
            continue;
        }
        const uint8_t *led = layer_at(layer)->encoder_leds[encoder][which];
        const uint8_t  h = led[0], s = led[1];
        if (h == 255 && s == 255) {
            continue; // ___t___
        }
        if (h == 254 && s == 255) {
            return false; // ___o___
        }
        if (h == 0 && s == 0) {
            break; // ___b___: the template's
        }
        *out = (hsv_t){h, s, brightness};
        return true;
    }
#endif
    *out   = encoder_default_colours[half][enc][turn];
    out->v = brightness;
    return true;
}

static rgb_t enc_leds_colour(uint8_t half, uint8_t enc, uint8_t turn, bool up_is_cw, uint8_t brightness) {
    hsv_t hsv;
    return enc_leds_hsv(half, enc, turn, up_is_cw, brightness, &hsv) ? hsv_to_rgb(hsv) : (rgb_t){0, 0, 0};
}

// an encoder's still animation and turn style down the layer stack (R4): the highest active layer that sets each,
// whichever layer the colour comes from; sides without one. the volume only counts where it can be shown
static const led_anim_t *enc_leds_anim(uint8_t encoder, bool has_volume, uint8_t *style) {
    const led_anim_t *anim = led_anim_demo(); // demo mode: the preset on every encoder's still colour (R5)
    *style                 = 0;
    for (int8_t layer = get_highest_layer(layer_state | default_layer_state); layer >= 0 && !(anim && *style); layer--) {
        if (!layer_state_is(layer) && layer != 0) continue;
        uint8_t           turn;
        const led_anim_t *a = encoder_anim_for(layer, encoder, &turn);
        if (!anim && a && (has_volume || a->effect != LED_ANIM_VOLUME)) anim = a;
        if (!*style) *style = turn;
    }
    if (!*style) *style = LED_ANIM_TURN_SIDES;
    return anim;
}

// the meter's chain offset for its k-th led from the start of the bar: the bar starts at the far end from the side the
// turn heads towards and grows towards it. the ring is an arc chained end to end; a top encoder's four leds are two
// on each side of its roll, so the far side's two fill first
static uint8_t enc_meter_led(const enc_leds_t *leds, uint16_t heading, uint8_t k) {
    if (leds->count > 4) return heading & 1 ? leds->count - 1 - k : k;
    uint8_t n = 0;
    for (uint8_t pass = 0; pass < 2; pass++) {
        for (uint8_t i = 0; i < leds->count; i++) {
            if (((heading >> i) & 1) != pass) continue;
            if (n++ == k) return i;
        }
    }
    return k;
}

// one frame of a side's fade towards its turn colour (on) or back to the still colour; dt is ms since the last frame,
// capped by the caller so dt * UINT16_MAX fits. a fade of 0 ms jumps straight there
static uint16_t enc_leds_fade(uint16_t level, bool on, uint32_t dt) {
    const uint32_t ms   = on ? ENCODER_TURN_FADE_IN_MS : ENCODER_TURN_FADE_OUT_MS;
    const uint32_t step = ms ? dt * UINT16_MAX / ms : UINT16_MAX;
    if (on) {
        return MIN((uint32_t)level + step, UINT16_MAX);
    }
    return level > step ? level - step : 0;
}

static uint8_t enc_leds_mix(uint8_t from, uint8_t to, uint16_t level) {
    return from + ((int32_t)to - from) * level / UINT16_MAX;
}

static rgb_t enc_leds_blend(rgb_t from, rgb_t to, uint16_t level) {
    return (rgb_t){.r = enc_leds_mix(from.r, to.r, level), .g = enc_leds_mix(from.g, to.g, level), .b = enc_leds_mix(from.b, to.b, level)};
}

#if defined(VOLUME_LEDS_ENABLE)
// a vu meter's colours along the bar: 6 parts of the first, 4 of the second and 2 of the third (the user, 2026-12-27),
// by where a led's middle is. that's 8, 5 and 3 of the ring's 16 leds, and 2, 1 and 1 of a top encoder's 4
#    define VOLUME_LOW 6
#    define VOLUME_MIDDLE 4
#    define VOLUME_HIGH 2

static hsv_t enc_leds_volume_hsv(const led_anim_t *anim, uint8_t k, uint8_t count) {
    const uint16_t at = (2 * k + 1) * (VOLUME_LOW + VOLUME_MIDDLE + VOLUME_HIGH); // in 2 * count-ths of a part
    if (at < 2 * count * VOLUME_LOW) return (hsv_t){.h = anim->h, .s = anim->s};
    if (at < 2 * count * (VOLUME_LOW + VOLUME_MIDDLE)) return (hsv_t){.h = anim->h2, .s = anim->s2};
    return (hsv_t){.h = LED_ANIM_VOLUME_H3(anim), .s = LED_ANIM_VOLUME_S3(anim)};
}

// an encoder's leds as the computer's volume: every led has its colour of the meter, bright up to the volume. after it
// they're dim, or all one colour. the one that the volume ends in is in between. the ring's chain runs from right to left: seen on the left
// half (the user, 2026-12-27), and the right's is the same pcb the same way up. a top encoder's bar grows towards its
// top side
static void enc_leds_volume(uint8_t level, const led_anim_t *anim, const enc_leds_t *leds, uint16_t top, uint16_t base) {
    const uint8_t  bright = MIN(LED_ANIM_VOLUME_BRIGHT(anim), 100) * 255 / 100;
    const uint8_t  after  = LED_ANIM_VOLUME_REST(anim);
    const bool     is_one = after >= LED_ANIM_VOLUME_REST_COLOUR;
    const uint8_t  dim    = is_one ? MIN(after - LED_ANIM_VOLUME_REST_COLOUR, 100) * 255 / 100 : (uint16_t)bright * after / 100;
    const uint32_t fill   = (uint32_t)level * leds->count * 256 / UINT8_MAX; // leds in the bar, in 256ths
    for (uint8_t k = 0; k < leds->count; k++) {
        const uint32_t in   = fill > (uint32_t)k * 256 ? MIN(fill - (uint32_t)k * 256, 256) : 0;
        hsv_t          lit  = enc_leds_volume_hsv(anim, k, leds->count);
        hsv_t          rest = is_one ? (hsv_t){.h = anim->h4, .s = anim->s4} : lit;
        lit.v               = bright;
        rest.v              = dim;
        const rgb_t   rgb  = enc_leds_blend(hsv_to_rgb(rest), hsv_to_rgb(lit), in * UINT16_MAX / 256);
        const uint8_t i    = leds->count > 4 ? leds->count - 1 - k : enc_meter_led(leds, top, k);
        rgb_matrix_set_color(base + leds->start + i, rgb.r, rgb.g, rgb.b);
    }
}
#endif

void encoder_leds_draw(uint16_t base) {
    static uint32_t last_frame;
    const uint32_t  now   = g_rgb_timer;
    const uint32_t  dt    = MIN(now - last_frame, UINT16_MAX);
    const uint8_t   half  = is_keyboard_left() ? 0 : 1;
    const uint8_t   top_a = is_keyboard_left() ? LEFT_ENCODER_TOP_A : RIGHT_ENCODER_TOP_A;
    const uint8_t   up_cw = is_keyboard_left() ? LEFT_ENCODER_UP_CW : RIGHT_ENCODER_UP_CW;
    last_frame            = now;
#if defined(ENCODER_ENABLE)
    enc_leds_read_turns(now);
#endif

    for (uint8_t enc = 0; enc < ENC_LED_ENCODERS; enc++) {
        const enc_leds_t *leds = &enc_leds[enc];
        if (enc_turn[enc] != TURN_STILL && now - enc_turn_at[enc] >= ENCODER_TURN_LED_MS) {
            enc_turn[enc] = TURN_STILL; // the hold's over: fade out
        }
        const bool     top_is_a = top_a & (1 << enc);
        const uint16_t sides[2] = {top_is_a ? leds->side_a : leds->side_b, top_is_a ? leds->side_b : leds->side_a}; // up, down
        const bool     up_is_cw = up_cw & (1 << enc);
        const uint8_t     encoder    = half * NUM_ENCODERS_LEFT + enc;
        bool              has_volume = false;
#if defined(VOLUME_LEDS_ENABLE)
        uint8_t level;
        has_volume = volume_leds_shown(encoder, &level);
#endif
        uint8_t           style;
        const led_anim_t *anim = enc_leds_anim(encoder, has_volume, &style);
#if defined(VOLUME_LEDS_ENABLE)
        if (anim && anim->effect == LED_ANIM_VOLUME) {
            enc_leds_volume(level, anim, leds, sides[0], base);
            enc_level[enc][0] = enc_level[enc][1] = enc_meter[enc] = 0; // no turn left over from before it
            continue;
        }
#endif
        hsv_t             still_hsv;
        const bool        lit      = enc_leds_hsv(half, enc, TURN_STILL, up_is_cw, leds->brightness, &still_hsv);
        const rgb_t       still    = lit ? hsv_to_rgb(still_hsv) : (rgb_t){0, 0, 0};
        rgb_t             side_rgb[2]; // each side's turn colour, blended over each led's still colour below
        for (uint8_t side = 0; side < 2; side++) {
            const uint8_t turn   = side ? TURN_DOWN : TURN_UP;
            enc_level[enc][side] = enc_leds_fade(enc_level[enc][side], enc_turn[enc] == turn, dt);
            side_rgb[side]       = enc_level[enc][side] ? enc_leds_colour(half, enc, turn, up_is_cw, leds->brightness) : still;
        }
        // the meter: holds, then empties
        if (enc_meter[enc] && now - enc_turn_at[enc] >= ENCODER_METER_HOLD_MS) {
            const uint32_t step = ENCODER_METER_DECAY_MS ? dt * UINT16_MAX / ENCODER_METER_DECAY_MS : UINT16_MAX;
            enc_meter[enc]      = enc_meter[enc] > step ? enc_meter[enc] - step : 0;
        }
        const bool  meter  = style == LED_ANIM_TURN_METER;
        const bool  m_up   = enc_meter_turn[enc] == TURN_UP;
        const rgb_t m_rgb  = meter && enc_meter[enc] ? enc_leds_colour(half, enc, m_up ? TURN_UP : TURN_DOWN, up_is_cw, leds->brightness) : still;
        const uint32_t fill = (uint32_t)enc_meter[enc] * leds->count * 256 / UINT16_MAX; // leds lit, in 256ths
        for (uint8_t i = 0; i < leds->count; i++) {
            const uint16_t led = base + leds->start + i;
            rgb_t          own = still;
            if (anim && lit) led_anim_rgb(led, still_hsv, anim, false, &own); // white leaves it as it is
            rgb_t rgb;
            if (meter) {
                rgb = own;
                for (uint8_t k = 0; k < leds->count; k++) {
                    if (enc_meter_led(leds, sides[m_up ? 0 : 1], k) != i) continue;
                    const uint32_t lit_here = fill > (uint32_t)k * 256 ? MIN(fill - (uint32_t)k * 256, 256) : 0;
                    rgb                     = enc_leds_blend(own, m_rgb, lit_here * UINT16_MAX / 256);
                    break;
                }
            } else {
                rgb = own;
                for (uint8_t side = 0; side < 2; side++) {
                    if ((sides[side] & (1 << i)) && enc_level[enc][side]) {
                        rgb = enc_leds_blend(own, side_rgb[side], enc_level[enc][side]);
                    }
                }
            }
            rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
        }
    }
}
