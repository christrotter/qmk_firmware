// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led_anims.h, led-animations.md). each frame rgb_ledmaps.c finds a led's colour down the layer stack,
// then the animation its layer gives that led, and draws it here. timed off g_rgb_timer, which qmk keeps in step on both
// halves, so the halves animate together; a staggered animation offsets each led by its x in keyboard.json

#include QMK_KEYBOARD_H
#include "lib/lib8tion/lib8tion.h"
#include "led_anims.h"
#if defined(RAW_ENABLE)
#    include "hid_functionality.h"
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
#endif
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif

// layers.c (generated from the template's animations and the layers' ledAnims and dpadAnims)
extern const led_anim_t   led_anim_table[LED_ANIMS_MAX];
extern const uint8_t      led_anim_count;
extern const key_animmap  key_animmaps[];
extern const dpad_animmap dpad_animmaps[];
extern const uint8_t      led_animmap_layers;
extern const encoder_animmap encoder_animmaps[];
extern const uint8_t         encoder_animmap_layers;
extern const layer_anim_t layer_anims[];
extern const uint8_t      layer_anim_layers;

bool led_anim_valid(const led_anim_t *anim) {
    return anim->effect >= LED_ANIM_BREATHE && anim->effect < LED_ANIM_EFFECTS && anim->period > 0;
}

// MARK: demo mode (R5)

static bool     demo_on;
static uint32_t demo_at;       // g_rgb_timer when it started
static uint32_t demo_activity; // master: the matrix's last activity when it started; a newer one ends it

// the table the layers use now: the layer file's when it has animations, else the compiled one
static const led_anim_t *active_table(uint8_t *count) {
    const led_anim_t *table = led_anim_table;
    *count                  = led_anim_count;
#if defined(LAYERS_OVERLAY_ENABLE)
    if (layers_overlay_anims(&table)) *count = LED_ANIMS_MAX;
#endif
    return table;
}

const led_anim_t *led_anim_demo(void) {
    if (!demo_on) return NULL;
    uint8_t           count;
    const led_anim_t *table = active_table(&count);
    uint8_t           valid = 0;
    for (uint8_t i = 0; i < count; i++) valid += led_anim_valid(&table[i]);
    if (!valid) return NULL;
    uint8_t k = ((g_rgb_timer - demo_at) / LED_ANIM_DEMO_MS) % valid;
    for (uint8_t i = 0; i < count; i++) {
        if (led_anim_valid(&table[i]) && k-- == 0) return &table[i];
    }
    return NULL;
}

bool led_anim_demo_on(uint32_t *at) {
    if (at) *at = demo_at;
    return demo_on;
}

void led_anim_demo_set(bool on, uint32_t at) {
    demo_on = on;
    demo_at = at;
}

void led_anim_demo_start(void) {
    demo_on       = true;
    demo_at       = g_rgb_timer;
    demo_activity = last_matrix_activity_time();
}

void led_anim_demo_stop(void) {
    if (!demo_on) return;
    demo_on = false;
#if defined(RAW_ENABLE)
    send_wled_layer(layer_state); // WLED back to the layer's own
    send_layer_state_again();     // and the pedals (R6)
#endif
}

void led_anim_demo_task(void) {
    static const led_anim_t *sent;
    if (!demo_on) {
        sent = NULL;
        return;
    }
    if (last_matrix_activity_time() != demo_activity) {
        led_anim_demo_stop(); // the key still does what it does
        return;
    }
    const led_anim_t *now = led_anim_demo();
    if (now != sent) {
        sent = now;
#if defined(RAW_ENABLE)
        send_wled_layer(layer_state); // WLED runs the preset too
        send_layer_state_again();     // and the pedals (R6)
#endif
    }
}

const led_anim_t *led_anim_for(uint8_t layer, bool dpad, uint16_t index) {
#if defined(APP_PROFILE_ENABLE)
    if (layer == _APP) return app_profile_led_anim(dpad, index); // the app profile's (R3)
#endif
    if (dpad ? index >= RGB_DPAD_COUNT * 2 : index >= RGB_LEDMAP_PER_HALF * 2) return NULL;
    const led_anim_t *table = led_anim_table;
    uint8_t           count = led_anim_count;
    uint8_t           entry = LED_ANIM_NONE;
#if defined(LAYERS_OVERLAY_ENABLE)
    // a layer file with animations replaces the compiled table and every compiled cell
    if (layers_overlay_anims(&table)) {
        count = LED_ANIMS_MAX;
        entry = layers_overlay_anim(layer, dpad, index);
    } else
#endif
        if (layer < led_animmap_layers) {
        entry = dpad ? dpad_animmaps[layer][index] : key_animmaps[layer][index];
    }
    if (entry >= count || !led_anim_valid(&table[entry])) return NULL;
    return &table[entry];
}

const led_anim_t *encoder_anim_for(uint8_t layer, uint8_t encoder, uint8_t *turn) {
    *turn = 0;
    if (encoder >= NUM_ENCODERS) return NULL;
#if defined(APP_PROFILE_ENABLE)
    if (layer == _APP) return app_profile_encoder_anim(encoder, turn);
#endif
    const led_anim_t *table = led_anim_table;
    uint8_t           count = led_anim_count;
    uint8_t           entry = LED_ANIM_NONE;
#if defined(LAYERS_OVERLAY_ENABLE)
    if (layers_overlay_anims(&table)) {
        count = LED_ANIMS_MAX;
        entry = layers_overlay_encoder_anim(layer, encoder, turn);
    } else
#endif
        if (layer < encoder_animmap_layers) {
        entry = encoder_animmaps[layer].anims[encoder];
        *turn = encoder_animmaps[layer].turns[encoder];
    }
    if (entry >= count || !led_anim_valid(&table[entry])) return NULL;
    return &table[entry];
}

const led_anim_t *layer_anim_for(uint8_t layer, uint8_t target) {
#if defined(APP_PROFILE_ENABLE)
    if (layer == _APP) return app_profile_anim(target);
#endif
    const led_anim_t *table = led_anim_table;
    uint8_t           count = led_anim_count;
    uint8_t           entry = LED_ANIM_NONE, targets = 0;
#if defined(LAYERS_OVERLAY_ENABLE)
    if (layers_overlay_anims(&table)) {
        count = LED_ANIMS_MAX;
        entry = layers_overlay_layer_anim(layer, &targets);
    } else
#endif
        if (layer < layer_anim_layers) {
        entry   = layer_anims[layer].entry;
        targets = layer_anims[layer].targets;
    }
    if (!(targets & target) || entry >= count || !led_anim_valid(&table[entry])) return NULL;
    return &table[entry];
}

// how far towards colour2 (or dark) the effect is at this point of its cycle, 0-255
static uint8_t effect_level(uint8_t effect, uint8_t phase) {
    switch (effect) {
        case LED_ANIM_BREATHE:
            return 255 - cos8(phase); // a raised cosine: 0 at the ends, 255 half way
        case LED_ANIM_PULSE:
            // dark, a quick rise to the colour in the first eighth, then a slow fall back to dark
            return phase < 32 ? 255 - phase * 8 : (uint16_t)(phase - 32) * 255 / 223;
        case LED_ANIM_BLINK:
        case LED_ANIM_CONSTRUCTION:
            return phase < 128 ? 0 : 255;
        default:
            return 0;
    }
}

// construction as a layer's wave: stripes this wide across the diagonal (keyboard.json units, a key is about 6),
// each colour half of it, moving one stripe pair along per period
#define WAVE_STRIPES 24

bool led_anim_rgb(uint16_t led, hsv_t hsv, const led_anim_t *anim, bool wave, rgb_t *out) {
    uint32_t t = g_rgb_timer;
    if (anim->flags & LED_ANIM_STAGGER) {
        t += (uint32_t)g_led_config.point[led].x * anim->period / 224; // one sweep across the board per cycle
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
        if (hsv.s < 128) hsv.s = 255; // a white key's rainbow in full colour
        *out = hsv_to_rgb(hsv);
        return true;
    }
    if (!(hsv.h || hsv.s)) return false; // white shows the base effect, as an unanimated led does (rgb_ledmaps.c)
    const rgb_t   from   = hsv_to_rgb(hsv);
    const rgb_t   to     = anim->flags & LED_ANIM_COLOUR2 ? hsv_to_rgb((hsv_t){anim->h2, anim->s2, hsv.v}) : (rgb_t){0, 0, 0};
    const uint8_t amount = scale8(effect_level(anim->effect, phase), (uint16_t)MIN(anim->depth, 100) * 255 / 100);
    *out = (rgb_t){blend8(from.r, to.r, amount), blend8(from.g, to.g, amount), blend8(from.b, to.b, amount)};
    return true;
}

void led_anim_draw(uint16_t led, hsv_t hsv, const led_anim_t *anim, bool wave) {
    rgb_t rgb;
    if (led_anim_rgb(led, hsv, anim, wave, &rgb)) rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
}
