// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "rgb_ledmaps.h"
#include "arcpedals_mk2.h"
#include "print.h"
#include "keymap.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif
#if defined(PEDAL_LAYERS_ENABLE)
#    include "layer_block.h"
#endif

__attribute__((weak)) bool rgb_matrix_indicators_keymap(void) { return true; }
__attribute__((weak)) bool rgb_matrix_indicators_advanced_keymap(uint8_t led_min, uint8_t led_max) { return true; }
bool process_record_user_rgb_matrix(uint16_t keycode, keyrecord_t *record) { return true; }
bool rgb_matrix_indicators_user(void) { return rgb_matrix_indicators_keymap(); }


// a led as the layer stack shows it (layers-on-pedals.md): from the highest active layer down, the first layer whose
// cell isn't transparent; its colour, off, or (PEDAL_LED_BASE, or transparent all the way down) the rgb matrix effect
static uint8_t stack_led(layer_state_t state, uint8_t led, uint8_t *h, uint8_t *s) {
#if defined(PEDAL_LAYERS_ENABLE)
    // a pedal's led (each foot's first 4): the host's layer block first (layer_block.c)
    const int8_t cell = led < 4 ? led : (led >= 8 && led < 12) ? 4 + led - 8 : -1;
#endif
    for (int8_t layer = PEDAL_LAYER_COUNT - 1; layer >= 0; layer--) {
        if (!(state & ((layer_state_t)1 << layer))) {
            continue;
        }
#if defined(PEDAL_LAYERS_ENABLE)
        uint8_t how;
        if (cell >= 0 && layer_block_led(layer, cell, h, s, &how)) {
            if (how == PEDAL_LED_TRANSPARENT) {
                continue;
            }
            return how;
        }
#endif
        const uint8_t *cell = ledmaps[layer][led];
        if (cell[2] == PEDAL_LED_TRANSPARENT) {
            continue;
        }
        *h = cell[0];
        *s = cell[1];
        return cell[2];
    }
    return PEDAL_LED_BASE;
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

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    const layer_state_t state = layer_state | default_layer_state;
    const uint8_t       layer = get_highest_layer(state);
    const uint8_t       first = is_keyboard_left() ? 0 : FOOT_LEDS;
    const uint8_t       val   = rgb_matrix_get_val();

    // the pedals and the indicators, each from the layer stack; _APP's cells are all transparent, so it shows the
    // layers under it, with the profile's colours on top (below)
    uint8_t ring_h = 0, ring_s = 0;
    bool    ring   = false;
    for (uint8_t i = first; i < first + FOOT_LEDS; i++) {
        uint8_t h = 0, s = 0;
        switch (stack_led(state, i, &h, &s)) {
            case PEDAL_LED_COLOUR:
                set_led_hsv(i, h, s, val);
                if (i == first + PEDAL_LEDS) {
                    ring_h = h, ring_s = s, ring = true;
                }
                break;
            case PEDAL_LED_OFF:
                rgb_matrix_set_color(i, 0, 0, 0);
                break;
            default:
                break;
        }
    }
    const bool app = layer == _APP;
    HSV app_colour = {RING_APP};
#if defined(APP_PROFILE_ENABLE)
    if (app) {
        app_profile_colour(&app_colour.h, &app_colour.s);
        for (uint8_t i = first + PEDAL_LEDS; i < first + FOOT_LEDS; i++) {
            set_led_hsv(i, app_colour.h, app_colour.s, val);
        }
        for (uint8_t i = first; i < first + PEDAL_LEDS; i++) {
            uint8_t h, s;
            if (app_profile_key_colour(i, &h, &s)) {
                set_led_hsv(i, h, s, val);
            }
        }
    }
#endif

    if (!is_keyboard_left()) {
        // the trackball ring (retired: issue 10) in the indicators' colour
        if (app) {
            set_rgb_array(layerIndicatorLeds, app_colour.h, app_colour.s, app_colour.v);
        } else if (ring) {
            set_rgb_array(layerIndicatorLeds, ring_h, ring_s, val);
        }
    }
    return rgb_matrix_indicators_advanced_keymap(led_min, led_max);
}
