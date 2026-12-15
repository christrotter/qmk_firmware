// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "encoder_leds.h"
#include "arcboard_mk22.h"
#include "keymap.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
_Static_assert((int)APP_ENC_LED_STILL == (int)ENCODER_LED_OWN && (int)APP_ENC_LED_CCW == (int)ENCODER_LED_CCW && (int)APP_ENC_LED_CW == (int)ENCODER_LED_CW,
               "one order for an encoder's colours");
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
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

// [left, right][encoder][turn]
static const hsv_t enc_colours[2][ENC_LED_ENCODERS][TURN_STATES] = {
    {
        [ENCODER_INDEX_TOP_LOWER] = {{LEFT_ENC1_COLOUR}, {LEFT_ENC1_UP_COLOUR}, {LEFT_ENC1_DOWN_COLOUR}},
        [ENCODER_INDEX_TOP_UPPER] = {{LEFT_ENC2_COLOUR}, {LEFT_ENC2_UP_COLOUR}, {LEFT_ENC2_DOWN_COLOUR}},
        [ENCODER_INDEX_RING]      = {{LEFT_RING_COLOUR}, {LEFT_RING_UP_COLOUR}, {LEFT_RING_DOWN_COLOUR}},
    },
    {
        [ENCODER_INDEX_TOP_LOWER] = {{RIGHT_ENC1_COLOUR}, {RIGHT_ENC1_UP_COLOUR}, {RIGHT_ENC1_DOWN_COLOUR}},
        [ENCODER_INDEX_TOP_UPPER] = {{RIGHT_ENC2_COLOUR}, {RIGHT_ENC2_UP_COLOUR}, {RIGHT_ENC2_DOWN_COLOUR}},
        [ENCODER_INDEX_RING]      = {{RIGHT_RING_COLOUR}, {RIGHT_RING_UP_COLOUR}, {RIGHT_RING_DOWN_COLOUR}},
    },
};

static uint8_t  enc_turn[ENC_LED_ENCODERS];    // the last step's direction, TURN_STILL once its hold is over
static uint32_t enc_turn_at[ENC_LED_ENCODERS]; // the last step
// how far each side has faded from the still colour to its turn colour, 0 to UINT16_MAX. the up and down sides fade
// apart, so a reversal crossfades: one side fades out as the other fades in
static uint16_t enc_level[ENC_LED_ENCODERS][2];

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
    }
}
#endif

static rgb_t enc_leds_rgb(hsv_t hsv, uint8_t brightness) {
    hsv.v = brightness;
    return hsv_to_rgb(hsv);
}

// an encoder's colour for a turn state, from the layer stack as a key led's (rgb_ledmaps.c's layer_stack_color): the
// highest active layer that sets it wins, _APP's from the app profile, every other's from the layers overlay or the
// compiled encoder_ledmaps[]. ___t___ goes on down; ___b___, or nothing set on any layer, is config.h's colour;
// ___o___ is off. colours are named by direction (ccw, cw), so up is whichever direction is this encoder's turn up
static rgb_t enc_leds_colour(uint8_t half, uint8_t enc, uint8_t turn, bool up_is_cw, uint8_t brightness) {
#if defined(ENCODER_ENABLE)
    const uint8_t which   = turn == TURN_STILL ? ENCODER_LED_OWN : ((turn == TURN_UP) == up_is_cw ? ENCODER_LED_CW : ENCODER_LED_CCW);
    const uint8_t encoder = (half ? NUM_ENCODERS_LEFT : 0) + enc;
    for (int8_t layer = get_highest_layer(layer_state | default_layer_state); layer >= 0; layer--) {
        if (!layer_state_is(layer) && layer != 0) {
            continue;
        }
#    if defined(APP_PROFILE_ENABLE)
        if (layer == _APP) {
            hsv_t hsv;
            if (app_profile_encoder_colour(encoder, which, &hsv)) {
                return enc_leds_rgb(hsv, brightness);
            }
            continue; // the profile leaves it to the layers below
        }
#    endif
        uint8_t h = encoder_ledmaps[layer][encoder][which][0];
        uint8_t s = encoder_ledmaps[layer][encoder][which][1];
#    if defined(LAYERS_OVERLAY_ENABLE)
        layers_overlay_encoder_colour(layer, encoder, which, &h, &s); // leaves h and s as they are where it sets nothing
#    endif
        if (h == 255 && s == 255) {
            continue; // ___t___
        }
        if (h == 254 && s == 255) {
            return (rgb_t){0, 0, 0}; // ___o___
        }
        if (h == 0 && s == 0) {
            break; // ___b___: config.h's
        }
        return enc_leds_rgb((hsv_t){h, s, 0}, brightness);
    }
#endif
    return enc_leds_rgb(enc_colours[half][enc][turn], brightness);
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
        const rgb_t    still    = enc_leds_colour(half, enc, TURN_STILL, up_is_cw, leds->brightness);
        rgb_t          side_rgb[2];
        for (uint8_t side = 0; side < 2; side++) {
            const uint8_t turn     = side ? TURN_DOWN : TURN_UP;
            enc_level[enc][side]   = enc_leds_fade(enc_level[enc][side], enc_turn[enc] == turn, dt);
            side_rgb[side]         = still;
            if (enc_level[enc][side]) {
                side_rgb[side] = enc_leds_blend(still, enc_leds_colour(half, enc, turn, up_is_cw, leds->brightness), enc_level[enc][side]);
            }
        }
        for (uint8_t i = 0; i < leds->count; i++) {
            const rgb_t rgb = (sides[0] & (1 << i)) ? side_rgb[0] : (sides[1] & (1 << i)) ? side_rgb[1] : still;
            rgb_matrix_set_color(base + leds->start + i, rgb.r, rgb.g, rgb.b);
        }
    }
}
