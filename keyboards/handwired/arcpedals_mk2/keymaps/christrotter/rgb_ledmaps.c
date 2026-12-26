// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "rgb_ledmaps.h"
#include "arcpedals_mk2.h"
#include "print.h"
#include "keymap.h"
#include "pedal_layers.h"
#include "led_anims.h"

__attribute__((weak)) bool rgb_matrix_indicators_keymap(void) { return true; }
__attribute__((weak)) bool rgb_matrix_indicators_advanced_keymap(uint8_t led_min, uint8_t led_max) { return true; }
bool process_record_user_rgb_matrix(uint16_t keycode, keyrecord_t *record) { return true; }
bool rgb_matrix_indicators_user(void) { return rgb_matrix_indicators_keymap(); }

// a pedal's colour as the layer stack shows it: from the highest active layer down, the first that has one for it.
// *found: that layer, -1 for none
static const uint8_t *stack_led(layer_state_t state, uint8_t pedal, int8_t *found) {
    for (int8_t layer = PEDAL_LAYER_COUNT - 1; layer >= 0; layer--) {
        if (!(state & ((layer_state_t)1 << layer))) continue;
        const uint8_t *led = pedal_layer_led(layer, pedal);
        if (led[0] == 255 && led[1] == 255) continue;
        *found = layer;
        return led;
    }
    *found = -1;
    static const uint8_t base[2] = {0, 0};
    return base;
}

// a pedal's animation: the one of the layer its colour comes from, else of the highest layer above that has one for it,
// or for the leds that fall through it (*wave: construction as stripes). as the mk22's rgb_ledmaps.c, fall_through_anim
static const led_anim_t *pedal_anim(layer_state_t state, uint8_t pedal, int8_t found, bool *wave) {
    *wave = false;
    if (found < 0) return NULL;
    const led_anim_t *anim = pedal_layer_led_anim(found, pedal);
    for (int8_t layer = PEDAL_LAYER_COUNT - 1; !anim && layer > found; layer--) {
        if (!(state & ((layer_state_t)1 << layer))) continue;
        anim  = pedal_layer_led_anim(layer, pedal);
        *wave = anim == NULL;
        if (!anim) anim = pedal_layer_anim(layer, LED_ANIM_TARGET_LEDS);
    }
    return anim;
}

void set_rgb_range(uint8_t first_led, uint8_t last_led, int hue, int sat, int val) {
    for (int i = first_led; i <= last_led; i++) {
        HSV hsv = {
            .h = hue,
            .s = sat,
            .v = RGB_INDICATOR_BRIGHTNESS,
        };
        if (hsv.h || hsv.s) {
            RGB rgb = hsv_to_rgb(hsv);
            rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
        }
    }
}

void set_rgb_array(uint8_t ledArray[], int hue, int sat, int val) {
    for (int i = 0; i <= 23; i++) {
        HSV hsv = {
            .h = hue,
            .s = sat,
            .v = RGB_INDICATOR_BRIGHTNESS,
        };
        if (hsv.h || hsv.s) {
            RGB rgb = hsv_to_rgb(hsv);
            rgb_matrix_set_color(ledArray[i], rgb.r, rgb.g, rgb.b);
        }
    }
}

// this is not great, but then I'm not great with C
static uint8_t layerIndicatorLeds[] = {16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39};

// each foot's leds: four pedals, then four indicators (keyboard.json); the right foot's start at 8
#define FOOT_LEDS 8
#define PEDAL_LEDS 4

static void set_led_hsv(uint8_t led, uint8_t h, uint8_t s, uint8_t v) {
    const RGB rgb = hsv_to_rgb((HSV){.h = h, .s = s, .v = v});
    rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
}

// a led in its colour, animated when anim is set (led_anims.c). 0 0 leaves the rgb matrix effect there
static void draw_led(uint8_t led, uint8_t h, uint8_t s, uint8_t v, const led_anim_t *anim, bool wave) {
    rgb_t rgb;
    if (anim && led_anim_rgb(led, (hsv_t){h, s, v}, anim, wave, &rgb)) {
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
        return;
    }
    if (h || s) set_led_hsv(led, h, s, v);
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    const layer_state_t state = layer_state | default_layer_state;
    const uint8_t       layer = get_highest_layer(state);
    const uint8_t       first = is_keyboard_left() ? 0 : FOOT_LEDS;
    const uint8_t       val   = rgb_matrix_get_val();

    // the keyboard sleeps: every led on the foot sparkles with it, the retired ring off (led_anims.c, 1.7.0)
    if (led_anims_sleep_draw(first, FOOT_LEDS)) {
        if (!is_keyboard_left()) set_rgb_array(layerIndicatorLeds, 0, 0, 0);
        return rgb_matrix_indicators_advanced_keymap(led_min, led_max);
    }

    // each led's animation (led_anims.c): the keyboard's demo on every one, else its layers'
    const led_anim_t *demo = led_anim_demo();
    for (uint8_t i = 0; i < PEDAL_LEDS; i++) {
        const uint8_t  pedal = is_keyboard_left() ? i : PEDAL_LEDS + i;
        int8_t         found;
        const uint8_t *led = stack_led(state, pedal, &found);
        if (led[0] == 254 && led[1] == 255) { // off
            rgb_matrix_set_color(first + i, 0, 0, 0);
            continue;
        }
        bool              wave = true;
        const led_anim_t *anim = demo ? demo : pedal_anim(state, pedal, found, &wave);
        draw_led(first + i, led[0], led[1], val, anim, wave);
    }
    // the indicators: the top layer's colour, and its own animation when that runs on the fin
    const uint8_t    *colour = pedal_layer_colour(layer);
    const led_anim_t *own    = demo ? demo : pedal_layer_anim(layer, LED_ANIM_TARGET_FIN);
    for (uint8_t i = first + PEDAL_LEDS; i < first + FOOT_LEDS; i++) draw_led(i, colour[0], colour[1], val, own, false);
    // the trackball ring (retired: issue 10) in the same colour
    if (!is_keyboard_left()) set_rgb_array(layerIndicatorLeds, colour[0], colour[1], val);
    return rgb_matrix_indicators_advanced_keymap(led_min, led_max);
}
