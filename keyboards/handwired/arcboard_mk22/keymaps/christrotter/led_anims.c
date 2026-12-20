// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led_anims.h, led-animations.md). each frame rgb_ledmaps.c finds a led's colour down the layer stack,
// then the animation its layer gives that led, and draws it here. timed off g_rgb_timer, which qmk keeps in step on both
// halves, so the halves animate together; a staggered animation offsets each led by its x in keyboard.json

#include QMK_KEYBOARD_H
#include "lib/lib8tion/lib8tion.h"
#include "led_anims.h"
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
#endif

// layers.c (generated from the template's animations and the layers' ledAnims and dpadAnims)
extern const led_anim_t   led_anim_table[LED_ANIMS_MAX];
extern const uint8_t      led_anim_count;
extern const key_animmap  key_animmaps[];
extern const dpad_animmap dpad_animmaps[];
extern const uint8_t      led_animmap_layers;

bool led_anim_valid(const led_anim_t *anim) {
    return anim->effect >= LED_ANIM_BREATHE && anim->effect < LED_ANIM_EFFECTS && anim->period > 0;
}

const led_anim_t *led_anim_for(uint8_t layer, bool dpad, uint16_t index) {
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

void led_anim_draw(uint16_t led, hsv_t hsv, const led_anim_t *anim) {
    uint32_t t = g_rgb_timer;
    if (anim->flags & LED_ANIM_STAGGER) {
        t += (uint32_t)g_led_config.point[led].x * anim->period / 224; // one sweep across the board per cycle
    }
    const uint8_t phase = (uint32_t)(t % anim->period) * 256 / anim->period;
    if (anim->flags & LED_ANIM_COLOUR) {
        hsv.h = anim->h;
        hsv.s = anim->s;
    }
    if (anim->effect == LED_ANIM_RAINBOW) {
        hsv.h += phase;
        if (hsv.s < 128) hsv.s = 255; // a white key's rainbow in full colour
        const rgb_t rgb = hsv_to_rgb(hsv);
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
        return;
    }
    if (!(hsv.h || hsv.s)) return; // white shows the base effect, as an unanimated led does (rgb_ledmaps.c)
    const rgb_t   from   = hsv_to_rgb(hsv);
    const rgb_t   to     = anim->flags & LED_ANIM_COLOUR2 ? hsv_to_rgb((hsv_t){anim->h2, anim->s2, hsv.v}) : (rgb_t){0, 0, 0};
    const uint8_t amount = scale8(effect_level(anim->effect, phase), (uint16_t)MIN(anim->depth, 100) * 255 / 100);
    rgb_matrix_set_color(led, blend8(from.r, to.r, amount), blend8(from.g, to.g, amount), blend8(from.b, to.b, amount));
}
