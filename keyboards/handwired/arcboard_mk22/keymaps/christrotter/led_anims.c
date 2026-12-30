// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// led animations (led_anims.h, led-animations.md). each frame rgb_ledmaps.c finds a led's colour down the layer stack,
// then the animation its layer gives that led, and draws it here. timed off g_rgb_timer, which qmk keeps in step on both
// halves, so the halves animate together; a staggered animation offsets each led by its x in keyboard.json

#include QMK_KEYBOARD_H
#include "lib/lib8tion/lib8tion.h"
#include "led_anims.h"
#include "keymap_introspection.h"
#include <string.h>
#if defined(RAW_ENABLE)
#    include "hid_functionality.h"
#endif
#include "layers_run.h"
#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#endif

bool led_anim_valid(const led_anim_t *anim) {
    return anim->effect >= LED_ANIM_BREATHE && anim->effect < LED_ANIM_EFFECTS && anim->period > 0;
}

// MARK: demo mode (R5)

static led_demo_t demo_on;
static uint32_t   demo_at;       // g_rgb_timer when it started
static uint32_t   demo_activity; // master: the matrix's last activity when it started; a newer one ends it

// each effect as gen-layers.py's ANIM_EFFECTS has it by default, construction in its yellow, the rainbow across the board
static const led_anim_t demo_effects[] = {
    {.effect = LED_ANIM_BREATHE, .depth = 60, .period = 3000},
    {.effect = LED_ANIM_PULSE, .depth = 60, .period = 1500},
    {.effect = LED_ANIM_BLINK, .depth = 60, .period = 1000},
    {.effect = LED_ANIM_CONSTRUCTION, .depth = 100, .period = 1500, .h = 43, .s = 255, .flags = LED_ANIM_COLOUR},
    {.effect = LED_ANIM_RAINBOW, .depth = 100, .period = 4000, .flags = LED_ANIM_STAGGER},
};

// the presets the demo runs: those, as few of them may be on a layer (and a board that isn't in use gets no app layers),
// then each other animation that a layer has, in the layers' order, so both halves run the same ones. found again only
// when a layer changes
static const led_anim_t *demo_anims[LED_ANIMS_MAX];
static uint8_t           demo_count;

static void demo_find(void) {
    static uint16_t found_at;
    static bool     found;
    if (found && found_at == layers_generation()) return;
    found      = true;
    found_at   = layers_generation();
    demo_count = 0;
    for (uint8_t i = 0; i < ARRAY_SIZE(demo_effects); i++) demo_anims[demo_count++] = &demo_effects[i];
    for (uint8_t layer = 0; layer < keymap_layer_count(); layer++) {
        const led_anim_t *table = layer_at(layer)->anims;
        for (uint8_t i = 0; i < LED_ANIMS_MAX && demo_count < LED_ANIMS_MAX; i++) {
            if (!led_anim_valid(&table[i]) || table[i].effect == LED_ANIM_VOLUME) continue;
            uint8_t k = 0;
            while (k < demo_count && memcmp(demo_anims[k], &table[i], sizeof(led_anim_t)) != 0) k++;
            if (k == demo_count) demo_anims[demo_count++] = &table[i];
        }
    }
}

// what WLED, the pedals and anything else that asks for the demo's preset run beside the wave
static const led_anim_t wave_anim = {.effect = LED_ANIM_RAINBOW, .depth = 100, .period = LED_ANIM_WAVE_MS, .s = 255, .flags = LED_ANIM_STAGGER | LED_ANIM_COLOUR};

void led_anim_wave_draw(uint16_t base) {
    const uint8_t now = (uint32_t)(g_rgb_timer % LED_ANIM_WAVE_MS) * 256 / LED_ANIM_WAVE_MS;
    for (uint16_t led = base; led < base + RGB_LEDS_PER_HALF; led++) {
        // a colour is where x keeps up with the clock, so it moves to the right; x is 0-224 over both halves
        const uint8_t hue = now - (uint8_t)((uint16_t)g_led_config.point[led].x * 255 / 224);
        const rgb_t   rgb = hsv_to_rgb((hsv_t){hue, 255, LED_ANIM_WAVE_BRIGHTNESS});
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
    }
}

const led_anim_t *led_anim_demo(void) {
    if (!demo_on) return NULL;
    if (demo_on == LED_DEMO_WAVE) return &wave_anim;
    demo_find();
    return demo_count ? demo_anims[((g_rgb_timer - demo_at) / LED_ANIM_DEMO_MS) % demo_count] : NULL;
}

led_demo_t led_anim_demo_on(uint32_t *at) {
    if (at) *at = demo_at;
    return demo_on;
}

void led_anim_demo_set(led_demo_t demo, uint32_t at) {
    demo_on = demo;
    demo_at = at;
}

// signed, as the slave's clock can be a moment behind the start that the master sent
bool led_anim_demo_awake(void) {
    return demo_on && (int32_t)(g_rgb_timer - demo_at) < SCREEN_TIMEOUT;
}

void led_anim_demo_start(led_demo_t demo) {
#if defined(QUANTUM_PAINTER_ENABLE)
    ui_wake(); // else a keyboard that nobody types on would end it at once (ui_sync_task)
#endif
    demo_on       = demo;
    demo_at       = g_rgb_timer;
    demo_activity = last_matrix_activity_time();
}

void led_anim_demo_stop(void) {
    if (!demo_on) return;
    demo_on = LED_DEMO_OFF;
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

// an entry of a layer's table, NULL for none
static const led_anim_t *anim_of(const layer_t *layer, uint8_t entry) {
    return entry < LED_ANIMS_MAX && led_anim_valid(&layer->anims[entry]) ? &layer->anims[entry] : NULL;
}

const led_anim_t *led_anim_for(uint8_t layer, bool dpad, uint16_t index) {
    const layer_t *l = layer_at(layer);
    return anim_of(l, dpad ? l->dpad_anims[index] : l->led_anims[layer_led_place(index)]);
}

const led_anim_t *encoder_anim_for(uint8_t layer, uint8_t encoder, uint8_t *turn) {
    const layer_t *l = layer_at(layer);
    *turn            = l->encoder_turns[encoder];
    return anim_of(l, l->encoder_anims[encoder]);
}

const led_anim_t *layer_anim_for(uint8_t layer, uint8_t target) {
    const layer_t *l = layer_at(layer);
    return l->layer_anim_targets & target ? anim_of(l, l->layer_anim) : NULL;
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
    if (anim->effect == LED_ANIM_VOLUME) return false; // only an encoder shows that, in a way of its own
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
