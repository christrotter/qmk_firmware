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
#include "led_anims.h"

__attribute__((weak)) bool rgb_matrix_indicators_keymap(void) { return true; }
__attribute__((weak)) bool rgb_matrix_indicators_advanced_keymap(uint8_t led_min, uint8_t led_max) { return true; }
bool process_record_user_rgb_matrix(uint16_t keycode, keyrecord_t *record) { return true; }
bool rgb_matrix_indicators_user(void) { return rgb_matrix_indicators_keymap(); }


// a pedal led's cell in the block (0-3 the left foot's, 4-7 the right's), -1 for an indicator
static int8_t pedal_cell(uint8_t led) {
    return led < 4 ? led : (led >= 8 && led < 12) ? 4 + led - 8 : -1;
}

// a led as the layer stack shows it (layers-on-pedals.md): from the highest active layer down, the first layer whose
// cell isn't transparent; its colour, off, or (PEDAL_LED_BASE, or transparent all the way down) the rgb matrix effect.
// *found: the layer it came from, -1 for PEDAL_LED_BASE
static uint8_t stack_led(layer_state_t state, uint8_t led, uint8_t *h, uint8_t *s, int8_t *found) {
#if defined(PEDAL_LAYERS_ENABLE)
    // a pedal's led (each foot's first 4): the host's layer block first (layer_block.c)
    const int8_t cell = pedal_cell(led);
#endif
    for (int8_t layer = PEDAL_LAYER_COUNT - 1; layer >= 0; layer--) {
        if (!(state & ((layer_state_t)1 << layer))) {
            continue;
        }
        *found = layer;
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
    *found = -1;
    return PEDAL_LED_BASE;
}

// a pedal led's animation (the mk22's led-animations.md, R6): the layer its colour comes from has it (_APP's the
// profile's slot), else a layer above that one: _APP's slot animation, or a layer's own on the leds that fall through it
// (*wave: construction as stripes). As the mk22's rgb_ledmaps.c, fall_through_anim
static const led_anim_t *pedal_anim(layer_state_t state, uint8_t led, int8_t found, bool *wave) {
    *wave = false;
    if (found < 0) {
        return NULL;
    }
    const led_anim_t *anim = NULL;
#if defined(APP_PROFILE_ENABLE)
    if (found == _APP) anim = app_profile_led_anim(led);
#endif
#if defined(PEDAL_LAYERS_ENABLE)
    if (found != _APP) anim = layer_block_led_anim(found, pedal_cell(led));
#endif
    if (anim) {
        return anim;
    }
    for (int8_t layer = PEDAL_LAYER_COUNT - 1; layer > found; layer--) {
        if (!(state & ((layer_state_t)1 << layer))) {
            continue;
        }
        if (layer == _APP) {
#if defined(APP_PROFILE_ENABLE)
            anim = app_profile_led_anim(led);
            if (anim) return anim;
            anim = app_profile_anim(LED_ANIM_TARGET_LEDS);
#endif
        } else {
#if defined(PEDAL_LAYERS_ENABLE)
            anim = layer_block_layer_anim(layer, LED_ANIM_TARGET_LEDS);
#endif
        }
        if (anim) {
            *wave = true;
            return anim;
        }
    }
    return NULL;
}

// the indicators' animation: the top layer's own (_APP's the profile's) when it runs on the fin
static const led_anim_t *indicator_anim(uint8_t layer) {
#if defined(APP_PROFILE_ENABLE)
    if (layer == _APP) return app_profile_anim(LED_ANIM_TARGET_FIN);
#endif
#if defined(PEDAL_LAYERS_ENABLE)
    return layer_block_layer_anim(layer, LED_ANIM_TARGET_FIN);
#else
    return NULL;
#endif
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

// a led in its colour, animated when anim is set (led_anims.c; white stays as it is)
static void draw_led(uint8_t led, uint8_t h, uint8_t s, uint8_t v, const led_anim_t *anim, bool wave) {
    rgb_t rgb;
    if (anim && led_anim_rgb(led, (hsv_t){h, s, v}, anim, wave, &rgb)) {
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
        return;
    }
    set_led_hsv(led, h, s, v);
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

    // the pedals and the indicators, each from the layer stack; _APP's cells are all transparent, so it shows the
    // layers under it, with the profile's colours on top (below)
    // each led's animation (led_anims.c, R6): the keyboard's demo on every one, else the layer's
    const led_anim_t *demo = led_anim_demo();
    const bool        app  = layer == _APP;
    HSV               app_colour = {RING_APP};
#if defined(APP_PROFILE_ENABLE)
    if (app) app_profile_colour(&app_colour.h, &app_colour.s);
#endif
    uint8_t ring_h = 0, ring_s = 0;
    bool    ring   = false;
    for (uint8_t i = first; i < first + FOOT_LEDS; i++) {
        const bool indicator = i >= first + PEDAL_LEDS;
        uint8_t    h = 0, s = 0;
        int8_t     found = -1;
        uint8_t    how   = stack_led(state, i, &h, &s, &found);
#if defined(APP_PROFILE_ENABLE)
        // on _APP the indicators take the profile's colour and a pedal its slot's, over the stack (app_profile_key_colour
        // writes its no-colour value even when it says no, so into its own)
        uint8_t slot_h, slot_s;
        if (app && (indicator || app_profile_key_colour(i, &slot_h, &slot_s))) {
            h = indicator ? app_colour.h : slot_h, s = indicator ? app_colour.s : slot_s;
            how = PEDAL_LED_COLOUR, found = _APP;
        }
#endif
        switch (how) {
            case PEDAL_LED_COLOUR: {
                bool              wave = false;
                const led_anim_t *anim = demo ? demo : indicator ? indicator_anim(layer) : pedal_anim(state, i, found, &wave);
                draw_led(i, h, s, val, anim, demo ? !indicator : wave);
                if (i == first + PEDAL_LEDS) {
                    ring_h = h, ring_s = s, ring = true;
                }
                break;
            }
            case PEDAL_LED_OFF:
                rgb_matrix_set_color(i, 0, 0, 0);
                break;
            default:
                break;
        }
    }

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
