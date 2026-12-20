// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "rgb_ledmaps.h"
#include "arcboard_mk22.h"
#include "keymap.h"
#include "encoder_leds.h"
#include "led_anims.h"
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif
#if defined(MEETING_ENABLE)
#    include "meeting.h"
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
#endif

_Static_assert(RGB_LEDS_PER_HALF * 2 == RGB_MATRIX_LED_COUNT, "RGB_LEDS_PER_HALF does not match the rgb_matrix layout in keyboard.json");
_Static_assert(ONESHOT_TIMEOUT_MIN > 0, "ONESHOT_TIMEOUT_MIN must be positive"); // ONESHOT_TIMEOUT is a setting (custom_keycodes.c)

bool is_transparent_color(uint8_t h, uint8_t s) {
    return (h == 255 && s == 255); // Our ___t___ value
}

static bool is_off_color(uint8_t h, uint8_t s) {
    return (h == 254 && s == 255); // ___o___
}

// global index of this half's first led
static uint16_t half_base(void) {
    return is_keyboard_left() ? 0 : RGB_LEDS_PER_HALF;
}

// Get color from the layer stack; map is a per-layer table of {h, s, unused} entries, layer_entries long per layer.
// _APP's entries come from the app profile instead, and the layers overlay's over the others; dpad: map is dpadmaps[],
// else ledmaps[]. *found: the layer the colour came from, -1 for none
static hsv_t layer_stack_color(const uint8_t (*map)[3], uint16_t layer_entries, uint16_t map_index, bool dpad, int8_t *found) {
    *found = -1;
    const uint8_t highest_layer = get_highest_layer(layer_state | default_layer_state);

    // Start from highest active layer and work down
    for (int8_t layer = highest_layer; layer >= 0; layer--) {
        // Skip inactive layers
        if (!layer_state_is(layer) && layer != 0) {
            continue;
        }

        uint8_t h = map[layer * layer_entries + map_index][0];
        uint8_t s = map[layer * layer_entries + map_index][1];
#if defined(LAYERS_OVERLAY_ENABLE)
        layers_overlay_colour(layer, dpad, map_index, &h, &s); // leaves h and s as they are where it sets nothing
#endif
#if defined(APP_PROFILE_ENABLE)
        if (layer == _APP && !(dpad ? app_profile_dpad_colour(map_index, &h, &s) : app_profile_key_colour(map_index, &h, &s))) {
            continue; // the profile leaves this led alone
        }
#endif

        // If this key has a defined color on this layer (not transparent)
        if (!is_transparent_color(h, s)) {
            *found = layer;
            return (hsv_t){h, s, 0}; // Brightness will be set later
        }
    }

    // If we got here, all layers had transparent values for this LED
    // Return a default (black/off)
    return (hsv_t){0, 0, 0};
}

// the animation a led whose colour falls through to `found` gets from a layer above it: the app profile's for that led
// when _APP is one of them (R3: a profile animates its slot whatever colour the key shows), else the highest active
// one whose own animation runs on its leds (R2; *wave: construction as moving stripes)
static const led_anim_t *fall_through_anim(int8_t found, bool dpad, uint16_t map_index, bool *wave) {
    if (found < 0) return NULL;
    for (int8_t layer = get_highest_layer(layer_state | default_layer_state); layer > found; layer--) {
        if (!layer_state_is(layer)) continue;
        const led_anim_t *anim = layer == _APP ? led_anim_for(layer, dpad, map_index) : NULL;
        *wave = anim == NULL;
        if (!anim) anim = layer_anim_for(layer, LED_ANIM_TARGET_LEDS);
        if (anim) return anim;
    }
    return NULL;
}

// a led from its layer stack colour, animated as the layer the colour came from has it (led_anims.c; _APP's the profile's),
// else as a layer it falls through has its own (R2)
static void set_rgb_from_layer_stack(uint16_t led, hsv_t hsv, uint8_t val, int8_t layer, bool dpad, uint16_t map_index) {
    if (is_off_color(hsv.h, hsv.s)) {
        rgb_matrix_set_color(led, 0, 0, 0);
        return;
    }
    hsv.v = val;
    const led_anim_t *anim = led_anim_demo(); // demo mode: every led runs the preset, construction as moving stripes (R5)
    if (anim) {
        led_anim_draw(led, hsv, anim, true);
        return;
    }
    anim = layer >= 0 ? led_anim_for(layer, dpad, map_index) : NULL;
    if (anim) {
        led_anim_draw(led, hsv, anim, false);
        return;
    }
    bool wave = false;
    anim      = fall_through_anim(layer, dpad, map_index, &wave);
    if (anim) {
        led_anim_draw(led, hsv, anim, wave);
        return;
    }

    if (hsv.h || hsv.s) { // Only set if the color isn't black/off
        rgb_t rgb = hsv_to_rgb(hsv);
        rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
    }
}

void set_rgb_ledmap(uint16_t start, uint16_t count, uint8_t val) {
    // ledmaps[] holds the left half's entries, then the right half's
    const uint16_t half_offset = is_keyboard_left() ? 0 : RGB_LEDMAP_PER_HALF;

    for (uint16_t i = start; i < start + count; i++) {
        const uint16_t index = half_offset + (i - half_base());
        int8_t         layer;
        const hsv_t    hsv = layer_stack_color(&ledmaps[0][0], RGB_MATRIX_LED_COUNT, index, false, &layer);
        set_rgb_from_layer_stack(i, hsv, val, layer, false, index);
    }
}

// same as set_rgb_ledmap, for the dpad leds from dpadmaps[]
void set_rgb_dpadmap(uint16_t start, uint16_t count, uint8_t val) {
    const uint16_t half_offset = is_keyboard_left() ? 0 : RGB_DPAD_COUNT;

    for (uint16_t i = start; i < start + count; i++) {
        const uint16_t index = half_offset + (i - start);
        int8_t         layer;
        const hsv_t    hsv = layer_stack_color(&dpadmaps[0][0], RGB_DPAD_COUNT * 2, index, true, &layer);
        set_rgb_from_layer_stack(i, hsv, val, layer, true, index);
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

// layers.c (generated from layers.json's colours)
extern const hsv_t   layer_colours[];
extern const uint8_t layer_label_count;

// a layer's colour, the one source for both the layer fin and wled's layer segment (send_wled_layer): the layer file's
// (5.20.0), else layers.json's as compiled in (layers.c). _APP takes the app profile's colour first, when it has one
hsv_t layer_colour(uint8_t layer) {
#if defined(APP_PROFILE_ENABLE)
    hsv_t app;
    if (layer == _APP && app_profile_colour(&app)) {
        return app;
    }
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
    uint8_t h, s;
    if (layers_overlay_layer_colour(layer, &h, &s)) {
        return (hsv_t){h, s, 255};
    }
#endif
    return layer < layer_label_count ? layer_colours[layer] : (hsv_t){HSV_WHITE};
}

#define FIN_COUNT 4 // the indicator leds are this many fins, each lit as one colour
#include "sync_ui.h"

// one colour per fin onto the indicator leds
static void write_fins(uint16_t base, const rgb_t fin_rgb[FIN_COUNT]) {
    for (uint8_t i = 0; i < RGB_INDICATOR_COUNT; i++) {
        const rgb_t rgb = fin_rgb[indicator_fin(i)];
        rgb_matrix_set_color(base + RGB_INDICATOR_START + i, rgb.r, rgb.g, rgb.b);
    }
}

// four fins of four leds: layer colour, shift, cmd, mouse layer; an unlit fin is explicitly black
// shift and cmd are solid while held (or locked) and fade out over ONESHOT_TIMEOUT while only a oneshot is pending
// mouse is solid while the automouse is active (moving, mouse key held, toggled) and fades out over the automouse timeout once it stops
static void set_indicator_fins(uint16_t base) {
    static const uint8_t fin_mod_mask[4] = {0, MOD_MASK_SHIFT, MOD_MASK_GUI, 0};
    static uint8_t       fin_oneshot_seen[4];
    static uint32_t      fin_armed_at[4];

    // the layer fin leaves out the mouse layer (it has its own fin), like wled's layer segment
    const uint8_t layer      = get_highest_layer((layer_state | default_layer_state) & ~((layer_state_t)1 << _MOUSE));
    const uint8_t held_mods  = get_mods() | get_weak_mods() | get_oneshot_locked_mods();
    const uint8_t oneshot    = get_oneshot_mods();

    static const uint8_t fin_brightness[4] = {FIN_BRIGHTNESS_LAYER, FIN_BRIGHTNESS_ONESHOT, FIN_BRIGHTNESS_ONESHOT, FIN_BRIGHTNESS_MOUSE};

    const uint16_t fin_timeout[4] = {0, ONESHOT_TIMEOUT, ONESHOT_TIMEOUT, get_auto_mouse_timeout()};

    const bool mouse_layer  = layer_state_is(_MOUSE);
    const bool mouse_active = mouse_layer && kb_get_auto_mouse_active();

    const bool  fin_solid[4]  = {true, held_mods & MOD_MASK_SHIFT, held_mods & MOD_MASK_GUI, mouse_active};
    const hsv_t fin_color[4]  = {
        layer_colour(layer),
        {HSV_GREEN},
        {HSV_PURPLE},
        {HSV_BLUE},
    };

    rgb_t fin_rgb[FIN_COUNT];
    for (uint8_t fin = 0; fin < FIN_COUNT; fin++) {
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
        // the layer fin runs the layer's own animation when it's set on the fin (led-animations.md, R2)
        const led_anim_t *anim = !(fin == 0 && fin_solid[0]) ? NULL : led_anim_demo() ? led_anim_demo() : layer_anim_for(layer, LED_ANIM_TARGET_FIN);
        rgb_t             animated;
        if (anim && led_anim_rgb(base + RGB_INDICATOR_START, hsv, anim, false, &animated)) fin_rgb[fin] = animated;
    }
    write_fins(base, fin_rgb);
}

#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#    include "lib/lib8tion/lib8tion.h" // cos8, scale8 for the boot wave

// QK_BOOT: the fins step through the sparkle palette, front to back. the slave shows them from its indicators for as
// long as the master's in its bootloader, with a wave rolling through them front to back while it waits; the master
// shows them steady until it jumps (its rgb task won't run again to animate them), when tinyuf2 lets the led power go
static void set_boot_fins(uint16_t base, bool wave) {
    // each fin pulses once, starting a step after the one in front and overlapping it by half, so the pulses span the
    // whole sweep: a step plus a pulse per fin after the first. then they all rest until the next sweep
    enum { STEP = 256 / (FIN_COUNT + 1), PULSE = 2 * STEP };
    // one frame timer read: how far through the sweep, 0-255, or past it (resting) when the cycle's in its pause
    const uint32_t t     = wave ? g_rgb_timer % (FIN_BOOT_WAVE_MS + FIN_BOOT_WAVE_PAUSE_MS) : 0;
    const uint16_t sweep = t * 256 / FIN_BOOT_WAVE_MS;
    rgb_t          fin_rgb[FIN_COUNT];
    for (uint8_t fin = 0; fin < FIN_COUNT; fin++) {
        hsv_t hsv = ui_palette_step(fin, FIN_COUNT);
        hsv.v     = FIN_BRIGHTNESS_BOOT;
        if (wave) {
            const uint16_t start = fin * STEP;
            uint8_t        level = 0;
            if (sweep >= start && sweep < start + PULSE) {
                level = 255 - cos8((sweep - start) * 256 / PULSE); // raised cosine: 0 at the ends, 255 mid pulse
            }
            hsv.v = FIN_BRIGHTNESS_BOOT_WAVE_MIN + scale8(level, FIN_BRIGHTNESS_BOOT - FIN_BRIGHTNESS_BOOT_WAVE_MIN);
        }
        fin_rgb[fin] = hsv_to_rgb(hsv);
    }
    write_fins(base, fin_rgb);
}

#define KEY_ROWS 4                             // the key rows above the thumbs, one led per column in each
#define STARTUP_STAGES (KEY_ROWS + FIN_COUNT) // startup charges the key rows, then the fins

// which key row a key led is in, 0 = the n row up to 3 = the top row. LEDMAP chains each column's four keys as the
// y row, h row, n row, then the top row, on both halves
static uint8_t key_row(uint8_t i) {
    const uint8_t pos = i % KEY_ROWS;
    return pos == KEY_ROWS - 1 ? KEY_ROWS - 1 : KEY_ROWS - 2 - pos;
}

// one stage of the startup charge: the startup screen's hold is split evenly between the stages, so the last one is lit
// just as the screen starts to fade out. dark until its turn, fading in over its share in its step of the sparkle
// palette, then dimmed with the startup screen's fade out
static rgb_t startup_rgb(uint8_t stage, uint16_t progress, uint16_t fade, uint8_t brightness) {
    const int32_t charge = MIN(MAX((int32_t)progress * STARTUP_STAGES - (int32_t)stage * 1000, 0), 1000);
    hsv_t         hsv    = ui_palette_step(stage, STARTUP_STAGES);
    hsv.v                = (uint32_t)brightness * charge / 1000 * fade / 1000;
    return hsv_to_rgb(hsv);
}

// startup: the keyboard charges up from the n row through the h, y and top rows, then the fins from the layer fin to
// the mouse fin, and everything fades out with the startup screen
static void set_startup_leds(uint16_t base, uint16_t progress, uint16_t fade) {
    rgb_t row_rgb[KEY_ROWS];
    for (uint8_t row = 0; row < KEY_ROWS; row++) {
        row_rgb[row] = startup_rgb(row, progress, fade, KEYS_BRIGHTNESS_STARTUP);
    }
    for (uint8_t i = 0; i < RGB_KEYS_COUNT; i++) {
        const rgb_t rgb = row_rgb[key_row(i)];
        rgb_matrix_set_color(base + RGB_KEYS_START + i, rgb.r, rgb.g, rgb.b);
    }

    rgb_t fin_rgb[FIN_COUNT];
    for (uint8_t fin = 0; fin < FIN_COUNT; fin++) {
        fin_rgb[fin] = startup_rgb(KEY_ROWS + fin, progress, fade, FIN_BRIGHTNESS_STARTUP);
    }
    write_fins(base, fin_rgb);
}

void rgb_boot_fins_show(void) {
    set_boot_fins(half_base(), false);
    rgb_matrix_update_pwm_buffers();
}
#    ifndef SLEEP_RGB_MODE
#        define SLEEP_RGB_MODE RGB_MATRIX_CUSTOM_SLEEP_SPARKLE
#    endif
// the indicators step aside whenever the sleep mode is on, so it can't also be the awake mode
_Static_assert(SLEEP_RGB_MODE != RGB_MATRIX_DEFAULT_MODE, "SLEEP_RGB_MODE must differ from RGB_MATRIX_DEFAULT_MODE");

static bool rgb_sleep_mode_active(void) {
    return rgb_matrix_get_mode() == SLEEP_RGB_MODE;
}

// master only: the slave follows through qmk's own rgb config sync. mode, colour and speed are switched with the
// _noeeprom calls and put back on waking, so a reset while asleep comes back in the normal mode
void rgb_sleep_task(bool asleep) {
    static bool    was_asleep;
    static uint8_t awake_mode, awake_speed;
    static hsv_t   awake_hsv;
    if (asleep == was_asleep) {
        return;
    }
    was_asleep = asleep;
    if (asleep) {
        static const hsv_t sleep_hsv = {SLEEP_RGB_HSV};
        awake_mode  = rgb_matrix_get_mode();
        awake_hsv   = rgb_matrix_get_hsv();
        awake_speed = rgb_matrix_get_speed();
        rgb_matrix_sethsv_noeeprom(sleep_hsv.h, sleep_hsv.s, sleep_hsv.v);
        rgb_matrix_set_speed_noeeprom(SLEEP_RGB_SPEED);
        rgb_matrix_mode_noeeprom(SLEEP_RGB_MODE);
    } else {
        rgb_matrix_sethsv_noeeprom(awake_hsv.h, awake_hsv.s, awake_hsv.v);
        rgb_matrix_set_speed_noeeprom(awake_speed);
        rgb_matrix_mode_noeeprom(awake_mode == SLEEP_RGB_MODE ? RGB_MATRIX_DEFAULT_MODE : awake_mode);
    }
}
#endif

// a wing panel part's colour on this half, from the layer stack as a key led's (layer_stack_color): the highest active
// layer that sets it wins, _APP's from the app profile (5.29.0), every other's from the layers overlay or the compiled
// panelmaps[]. ___t___ goes on down; nothing set on any layer is the panel's usual colour, the logo cyan and the
// surround white, which shows the base effect (as before 5.28.0). ___b___ is the base effect, ___o___ off
static hsv_t panel_colour(uint8_t part) {
    static const hsv_t usual[PANEL_PARTS] = {[PANEL_LOGO] = {HSV_CYAN}, [PANEL_SURROUND] = {HSV_WHITE}};
    const uint8_t      half              = is_keyboard_left() ? 0 : 1;
    for (int8_t layer = get_highest_layer(layer_state | default_layer_state); layer >= 0; layer--) {
        if (!layer_state_is(layer) && layer != 0) {
            continue;
        }
#if defined(APP_PROFILE_ENABLE)
        if (layer == _APP) {
            uint8_t h, s;
            if (app_profile_panel_colour(half, part, &h, &s) && !is_transparent_color(h, s)) {
                return (hsv_t){h, s, 0};
            }
            continue; // the profile leaves it to the layers below
        }
#endif
        uint8_t h = panelmaps[layer][half][part][0];
        uint8_t s = panelmaps[layer][half][part][1];
#if defined(LAYERS_OVERLAY_ENABLE)
        layers_overlay_panel_colour(layer, half, part, &h, &s); // leaves h and s as they are where it sets nothing
#endif
        if (!is_transparent_color(h, s)) {
            return (hsv_t){h, s, 0};
        }
    }
    return usual[part];
}

// the wing panel, the logo inside it: each part's colour found once, then its leds set
static void set_panel(uint16_t b) {
    hsv_t colour[PANEL_PARTS] = {panel_colour(PANEL_LOGO), panel_colour(PANEL_SURROUND)};
    for (uint8_t part = 0; part < PANEL_PARTS; part++) {
        if (is_off_color(colour[part].h, colour[part].s)) continue; // drawn per led below, black
        colour[part].v = part == PANEL_LOGO ? LOGO_BRIGHTNESS : PANEL_BRIGHTNESS;
    }
    const rgb_t rgb[PANEL_PARTS] = {hsv_to_rgb(colour[PANEL_LOGO]), hsv_to_rgb(colour[PANEL_SURROUND])};
    for (uint8_t i = 0; i < RGB_PANEL_COUNT; i++) {
        const uint8_t part = (i >= RGB_PANEL_LOGO_A_START && i < RGB_PANEL_LOGO_A_START + RGB_PANEL_LOGO_RUN_COUNT) ||
                                     (i >= RGB_PANEL_LOGO_B_START && i < RGB_PANEL_LOGO_B_START + RGB_PANEL_LOGO_RUN_COUNT)
                                 ? PANEL_LOGO
                                 : PANEL_SURROUND;
        const hsv_t c = colour[part];
        if (is_off_color(c.h, c.s)) {
            rgb_matrix_set_color(b + RGB_PANEL_START + i, 0, 0, 0);
        } else if (c.h || c.s) { // white and ___b___ show the base effect, as set_rgb_range leaves them
            rgb_matrix_set_color(b + RGB_PANEL_START + i, rgb[part].r, rgb[part].g, rgb[part].b);
        }
    }
}

bool rgb_matrix_indicators_user(void) {
    const uint16_t b = half_base();

#if defined(QUANTUM_PAINTER_ENABLE)
    // the sleep effect owns every led. qmk doesn't clear on a mode change, and effects that only touch a led now and then
    // (pixel rain) would leave the awake colours up, so each half blanks its own leds on its first sleeping frame
    static bool sleep_cleared;
    if (rgb_sleep_mode_active()) {
        if (!sleep_cleared) {
            sleep_cleared = true;
            for (uint16_t i = 0; i < RGB_LEDS_PER_HALF; i++) {
                rgb_matrix_set_color(b + i, 0, 0, 0);
            }
        }
        return true;
    }
    sleep_cleared = false;
#endif

    // per-key leds (keys + thumbs) by ledmap
    set_rgb_ledmap(b + RGB_KEYS_START, RGB_LEDMAP_PER_HALF, KEYS_BRIGHTNESS);
#if defined(MEETING_ENABLE)
    meeting_leds(b + RGB_KEYS_START, RGB_LEDMAP_PER_HALF, MEETING_BRIGHTNESS); // over the ledmap
#endif
    encoder_leds_draw(b); // ring + top encoders
    set_rgb_dpadmap(b + RGB_DPAD_START, RGB_DPAD_COUNT, DPAD_BRIGHTNESS);

#if defined(QUANTUM_PAINTER_ENABLE)
    uint16_t startup_progress;
    uint16_t startup_fade;
    if (ui_bootloader()) {
        set_boot_fins(b, true); // slave: the master's in its bootloader
    } else if (ui_startup_showing(&startup_progress, &startup_fade)) {
        set_startup_leds(b, startup_progress, startup_fade); // over the keys' ledmap colours, drawn above
    } else
#endif
    {
        // a host sync takes the fins over as its progress bar (sync_ui.c), modifiers and all
        rgb_t sync_fins[FIN_COUNT];
        if (sync_ui_fins(sync_fins)) {
            write_fins(b, sync_fins);
        } else {
            set_indicator_fins(b);
        }
    }

    // wing insert panel, with the logo inside it
    set_panel(b);
    return true;
}
