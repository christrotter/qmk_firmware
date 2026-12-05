// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "rgb_ledmaps.h"
#include "arcboard_mk22.h"
#include "keymap.h"
#include <lib/lib8tion/lib8tion.h>
#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#endif

_Static_assert(RGB_LEDS_PER_HALF * 2 == RGB_MATRIX_LED_COUNT, "RGB_LEDS_PER_HALF does not match the rgb_matrix layout in keyboard.json");
_Static_assert(ONESHOT_TIMEOUT > 0, "ONESHOT_TIMEOUT must be positive");

bool is_transparent_color(uint8_t h, uint8_t s) {
    return (h == 255 && s == 255); // Our ___t___ value
}

// global index of this half's first led
static uint16_t half_base(void) {
    return is_keyboard_left() ? 0 : RGB_LEDS_PER_HALF;
}

// Get color from the layer stack; map is a per-layer table of {h, s, unused} entries, layer_entries long per layer
static hsv_t layer_stack_color(const uint8_t (*map)[3], uint16_t layer_entries, uint16_t map_index) {
    const uint8_t highest_layer = get_highest_layer(layer_state | default_layer_state);

    // Start from highest active layer and work down
    for (int8_t layer = highest_layer; layer >= 0; layer--) {
        // Skip inactive layers
        if (!layer_state_is(layer) && layer != 0) {
            continue;
        }

        const uint8_t h = map[layer * layer_entries + map_index][0];
        const uint8_t s = map[layer * layer_entries + map_index][1];

        // If this key has a defined color on this layer (not transparent)
        if (!is_transparent_color(h, s)) {
            return (hsv_t){h, s, 0}; // Brightness will be set later
        }
    }

    // If we got here, all layers had transparent values for this LED
    // Return a default (black/off)
    return (hsv_t){0, 0, 0};
}

static void set_rgb_from_layer_stack(uint16_t led, hsv_t hsv, uint8_t val) {
    hsv.v = val;

    if (hsv.h || hsv.s) { // Only set if the color isn't black/off
        rgb_t rgb = hsv_to_rgb(hsv);
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
    }
}

void set_rgb_ledmap(uint16_t start, uint16_t count, uint8_t val) {
    // ledmaps[] holds the left half's entries, then the right half's
    const uint16_t half_offset = is_keyboard_left() ? 0 : RGB_LEDMAP_PER_HALF;

    for (uint16_t i = start; i < start + count; i++) {
        set_rgb_from_layer_stack(i, layer_stack_color(&ledmaps[0][0], RGB_MATRIX_LED_COUNT, half_offset + (i - half_base())), val);
    }
}

// same as set_rgb_ledmap, for the dpad leds from dpadmaps[]
void set_rgb_dpadmap(uint16_t start, uint16_t count, uint8_t val) {
    const uint16_t half_offset = is_keyboard_left() ? 0 : RGB_DPAD_COUNT;

    for (uint16_t i = start; i < start + count; i++) {
        set_rgb_from_layer_stack(i, layer_stack_color(&dpadmaps[0][0], RGB_DPAD_COUNT * 2, half_offset + (i - start)), val);
    }
}

void set_rgb_range(uint16_t start, uint16_t count, hsv_t hsv, uint8_t val) {
    hsv.v = val;
    if (!(hsv.h || hsv.s)) {
        return;
    }
    rgb_t rgb = hsv_to_rgb(hsv);
    for (uint16_t i = start; i < start + count; i++) {
        rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
    }
}

// which fin (0-3, front to back) an indicator led belongs to
static uint8_t indicator_fin(uint8_t i) {
    if (is_keyboard_left()) {
        // the left indicator pcb is mounted rotated 90deg and its chain snakes: each group of four is a column, and odd columns run the other way
        const uint8_t row = ((i / 4) % 2) ? 3 - (i % 4) : i % 4;
        return row;
    }
    return 3 - i / 4;
}

// brightness of a fin counting down a timeout: full at the start, fading linearly to 0 as the timeout runs out
static uint8_t fin_fade_val(uint32_t armed_at, uint16_t timeout, uint8_t brightness) {
    const uint32_t elapsed = timer_elapsed32(armed_at);
    if (elapsed >= timeout) {
        return 0;
    }
    return (uint32_t)brightness * (timeout - elapsed) / timeout;
}

// four fins of four leds: layer colour, shift, cmd, mouse layer; an unlit fin is explicitly black
// shift and cmd are solid while held (or locked) and fade out over ONESHOT_TIMEOUT while only a oneshot is pending
// mouse is solid while the automouse is active (moving, mouse key held, toggled) and fades out over the automouse timeout once it stops
static void set_indicator_fins(uint16_t base) {
    static const hsv_t layer_colors[] = {
        {LAYER_0_COLOUR}, {LAYER_1_COLOUR}, {LAYER_2_COLOUR}, {LAYER_3_COLOUR}, {LAYER_4_COLOUR},
        {LAYER_5_COLOUR}, {LAYER_6_COLOUR}, {LAYER_7_COLOUR}, {LAYER_8_COLOUR}, {LAYER_9_COLOUR},
    };
    static const uint8_t fin_mod_mask[4] = {0, MOD_MASK_SHIFT, MOD_MASK_GUI, 0};
    static uint8_t       fin_oneshot_seen[4];
    static uint32_t      fin_armed_at[4];

    const uint8_t layer      = get_highest_layer(layer_state | default_layer_state);
    const uint8_t held_mods  = get_mods() | get_weak_mods() | get_oneshot_locked_mods();
    const uint8_t oneshot    = get_oneshot_mods();

    static const uint8_t fin_brightness[4] = {FIN_BRIGHTNESS_LAYER, FIN_BRIGHTNESS_ONESHOT, FIN_BRIGHTNESS_ONESHOT, FIN_BRIGHTNESS_MOUSE};

    const uint16_t fin_timeout[4] = {0, ONESHOT_TIMEOUT, ONESHOT_TIMEOUT, get_auto_mouse_timeout()};

    const bool mouse_layer  = layer_state_is(_MOUSE);
    const bool mouse_active = mouse_layer && kb_get_auto_mouse_active();

    const bool  fin_solid[4]  = {true, held_mods & MOD_MASK_SHIFT, held_mods & MOD_MASK_GUI, mouse_active};
    const hsv_t fin_color[4]  = {
        layer < ARRAY_SIZE(layer_colors) ? layer_colors[layer] : (hsv_t){HSV_WHITE},
        {HSV_GREEN},
        {HSV_PURPLE},
        {HSV_BLUE},
    };

    rgb_t fin_rgb[4];
    for (uint8_t fin = 0; fin < 4; fin++) {
        // the oneshot timeout restarts whenever the pending oneshot mods change
        const uint8_t pending = oneshot & fin_mod_mask[fin];
        if (pending && pending != fin_oneshot_seen[fin]) {
            fin_armed_at[fin] = timer_read32();
        }
        fin_oneshot_seen[fin] = pending;

        bool fading = pending;
        if (fin == 3) {
            // the automouse timeout counts down from the last activity
            if (mouse_active) {
                fin_armed_at[fin] = timer_read32();
            }
            fading = mouse_layer && !mouse_active;
        }

        hsv_t hsv = fin_color[fin];
        if (fin_solid[fin]) {
            hsv.v = fin_brightness[fin];
        } else if (fading) {
            hsv.v = fin_fade_val(fin_armed_at[fin], fin_timeout[fin], fin_brightness[fin]);
        } else {
            hsv.v = 0;
        }
        fin_rgb[fin] = hsv_to_rgb(hsv);
    }

    for (uint8_t i = 0; i < RGB_INDICATOR_COUNT; i++) {
        const rgb_t rgb = fin_rgb[indicator_fin(i)];
        rgb_matrix_set_color(base + RGB_INDICATOR_START + i, rgb.r, rgb.g, rgb.b);
    }
}

#if defined(QUANTUM_PAINTER_ENABLE)
_Static_assert(SLEEP_SPARKLE_PER_SEC > 0 && SLEEP_SPARKLE_PER_SEC <= 1000, "SLEEP_SPARKLE_PER_SEC must be 1-1000");
_Static_assert(SLEEP_SPARKLE_TWINKLE_MS >= 2 && SLEEP_SPARKLE_TWINKLE_MS < 32768, "SLEEP_SPARKLE_TWINKLE_MS must be 2-32767");
#    define SLEEP_SPARKLE_INTERVAL_MS (1000 / SLEEP_SPARKLE_PER_SEC)
#    ifndef SLEEP_SPARKLE_DITHER
#        error "SLEEP_SPARKLE_DITHER must be defined (0 or 1) in the keymap config.h"
#    endif

// while the displays sleep, the fins drop their usual duties and twinkle softly in the sparkle panel's palette: every
// SLEEP_SPARKLE_INTERVAL_MS a random unlit led takes a colour, eases up to SLEEP_SPARKLE_BRIGHTNESS and back down over
// SLEEP_SPARKLE_TWINKLE_MS, and is black otherwise.
// a fade that low only has ~60 whole steps per channel, and the bottom few (1 -> 2 is twice as bright) look like jumps,
// so the level is worked out in float on a perceptual curve and each channel is dithered between its two nearest
// steps, frame to frame, carrying the remainder over so the average is exact. it's float on the f407's fpu, 16 leds
// once a frame, and only while asleep
static void set_indicator_sleep_sparkle(uint16_t base) {
    static rgb_t    colour[RGB_INDICATOR_COUNT]; // at full brightness
    static float    error[RGB_INDICATOR_COUNT][3];
    static uint16_t started[RGB_INDICATOR_COUNT];
    static bool     lit[RGB_INDICATOR_COUNT];
    static uint16_t last_spawn;
    const uint16_t  now = timer_read();

    if (TIMER_DIFF_16(now, last_spawn) >= SLEEP_SPARKLE_INTERVAL_MS) {
        last_spawn      = now;
        const uint8_t i = random8_max(RGB_INDICATOR_COUNT);
        if (!lit[i]) {
            hsv_t hsv  = ui_sparkle_colour();
            hsv.v      = 255;
            colour[i]  = hsv_to_rgb(hsv);
            lit[i]     = true;
            started[i] = now;
            error[i][0] = error[i][1] = error[i][2] = 0.0f;
        }
    }
    for (uint8_t i = 0; i < RGB_INDICATOR_COUNT; i++) {
        uint8_t out[3] = {0, 0, 0};
        if (lit[i]) {
            const uint16_t elapsed = TIMER_DIFF_16(now, started[i]);
            if (elapsed >= SLEEP_SPARKLE_TWINKLE_MS) {
                lit[i] = false;
            } else {
                // 0 -> 1 -> 0 over the twinkle, smoothstepped so it starts and turns gently, then through a ~2.5 gamma
                // so equal steps in time look like equal steps in brightness
                const float half = SLEEP_SPARKLE_TWINKLE_MS / 2.0f;
                const float x    = (elapsed < half ? elapsed : SLEEP_SPARKLE_TWINKLE_MS - elapsed) / half;
                const float p    = x * x * (3.0f - 2.0f * x);
                const float gain = (p * p + p * p * p) / 2.0f * (SLEEP_SPARKLE_BRIGHTNESS / 255.0f);
                const uint8_t full[3] = {colour[i].r, colour[i].g, colour[i].b};
                for (uint8_t c = 0; c < 3; c++) {
                    const float target = full[c] * gain;
#    if SLEEP_SPARKLE_DITHER
                    const float acc = target + error[i][c];
                    out[c]          = (uint8_t)acc;
                    error[i][c]     = acc - out[c];
#    else
                    out[c] = (uint8_t)(target + 0.5f);
#    endif
                }
            }
        }
        rgb_matrix_set_color(base + RGB_INDICATOR_START + i, out[0], out[1], out[2]);
    }
}
#endif

bool rgb_matrix_indicators_user(void) {
    static const hsv_t panel_color             = {HSV_WHITE};
    static const hsv_t panel_logo_color        = {HSV_CYAN};

    const uint16_t b = half_base();

    // per-key leds (keys + thumbs) by ledmap
    set_rgb_ledmap(b + RGB_KEYS_START, RGB_LEDMAP_PER_HALF, KEYS_BRIGHTNESS);
    set_rgb_range(b + RGB_RING_START, RGB_RING_COUNT, is_keyboard_left() ? (hsv_t){LEFT_RING_COLOUR} : (hsv_t){RIGHT_RING_COLOUR}, INDICATOR_BRIGHTNESS_RING);
    set_rgb_range(b + RGB_ENC1_START, RGB_ENC1_COUNT, is_keyboard_left() ? (hsv_t){LEFT_ENC1_COLOUR} : (hsv_t){RIGHT_ENC1_COLOUR}, ENCODER_BRIGHTNESS);
    set_rgb_dpadmap(b + RGB_DPAD_START, RGB_DPAD_COUNT, DPAD_BRIGHTNESS);
    set_rgb_range(b + RGB_ENC2_START, RGB_ENC2_COUNT, is_keyboard_left() ? (hsv_t){LEFT_ENC2_COLOUR} : (hsv_t){RIGHT_ENC2_COLOUR}, ENCODER_BRIGHTNESS);

#if defined(QUANTUM_PAINTER_ENABLE)
    if (ui_asleep()) {
        set_indicator_sleep_sparkle(b);
    } else
#endif
    {
        set_indicator_fins(b);
    }

    // wing insert panel, with the logo inside it
    for (uint8_t i = 0; i < RGB_PANEL_COUNT; i++) {
        const bool is_logo = (i >= RGB_PANEL_LOGO_A_START && i < RGB_PANEL_LOGO_A_START + RGB_PANEL_LOGO_RUN_COUNT) ||
                             (i >= RGB_PANEL_LOGO_B_START && i < RGB_PANEL_LOGO_B_START + RGB_PANEL_LOGO_RUN_COUNT);
        set_rgb_range(b + RGB_PANEL_START + i, 1, is_logo ? panel_logo_color : panel_color, is_logo ? LOGO_BRIGHTNESS : PANEL_BRIGHTNESS);
    }
    return true;
}
