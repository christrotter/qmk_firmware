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

__attribute__((weak)) bool rgb_matrix_indicators_keymap(void) { return true; }
__attribute__((weak)) bool rgb_matrix_indicators_advanced_keymap(uint8_t led_min, uint8_t led_max) { return true; }
bool process_record_user_rgb_matrix(uint16_t keycode, keyrecord_t *record) { return true; }
bool rgb_matrix_indicators_user(void) { return rgb_matrix_indicators_keymap(); }


void set_rgb_ledmap(uint8_t first_led, uint8_t last_led, int val, int layer) {
    const ledmap *l = &(ledmaps[layer]);

    for (int i = first_led; i <= last_led; i++) {
        HSV hsv = {
            .h = (*l)[i][0],
            .s = (*l)[i][1],
            .v = val,
        };
        if (hsv.h || hsv.s) {
            RGB rgb = hsv_to_rgb(hsv);
            rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
        }
    }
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

    // _APP has no ledmap of its own: it shows the layer under it, with the profile's colours on top
    const bool app = layer == _APP;
    set_rgb_ledmap(first, first + FOOT_LEDS - 1, val, app ? get_highest_layer(state & ~((layer_state_t)1 << _APP)) : layer);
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
        // set trackball module leds to layer colour
        switch (layer) {
            case _SCROLL:
                set_rgb_array(layerIndicatorLeds, RING_SCROLL);
                break;
            case _APP:
                set_rgb_array(layerIndicatorLeds, app_colour.h, app_colour.s, app_colour.v);
                break;
            case _MOUSE:
                set_rgb_array(layerIndicatorLeds, RING_MOUSE);
                break;
            case _MGMT:
                set_rgb_array(layerIndicatorLeds, RING_MGMT);
                break;
            default:
                break;
        }
    }
    return rgb_matrix_indicators_advanced_keymap(led_min, led_max);
}
