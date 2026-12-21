// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layers overlay (layers-overlay.md): the user's changes to the compiled layers, read from /host/layers.bin over
// them. qmk-hid-host builds the file from layers-overlay.json (layer and keycode names) with the numbers this firmware
// reports, and writes it over the file protocol; storage_replicate.c copies it to the other half, which reads its own
// copy for its leds.
//
// the file thread loads the file (at mount, and whenever the host or the other half changes it) into `pending`, checks
// it, and the main loop swaps it into `live`: the master once every key is up, so a held key can't come back up as a
// different keycode. lookups read `live` from the main loop only, so they take no lock

#include QMK_KEYBOARD_H
#include <string.h>
#include <ch.h>
#include "arcboard_mk22.h"
#include "keymap.h"
#include "raw_hid.h"
#include "transactions.h"
#include "keymap_introspection.h"
#include "hid_functionality.h"
#include "rgb_ledmaps.h"
#include "littlefs/lfs.h"
#include "littlefs/lfs_util.h"
#include "storage_files.h"
#include "layers_overlay.h"
#include "encoder_leds.h"
#include "layers_seed.h"
#include "keycode_section.h"
#include "custom_keycodes.h"
#include "pointing_layers.h"
#include "haptic_layers.h"

#define OVERLAY_PATH "/host/layers.bin"
#define FORMAT_VERSION 1 // the format the layout id and LAYERS_INFO name; files of FORMAT_FROM_LAYERS are read too
#define HEADER_SIZE 16
// format 2 (5.18.0, layers-on-keyboard.md): format 1's header, then the crc-32 of the /host/layers.json the file was
// built from. used only while layers.json is still that file, so a layers.bin can't outlive the layers it was made from
#define FORMAT_FROM_LAYERS 2
#define FROM_LAYERS_HEADER_SIZE 20
// format 3 (5.22.0, live-layer-edits.md phase 3): format 2's header, then the crc-32 of the factory layers.json the
// compiled layers are built from, and only the cells that differ from it (format 2 has every cell, ~6.3 KB, which the
// copy to the other half pays for). used only over the compiled layers of that factory file
#define FORMAT_SPARSE 3
#define SPARSE_HEADER_SIZE 24
// format 4 (5.27.0, custom-keycodes.md): format 3, then the keycode section's size (2 bytes) and two zero bytes; the
// section (keycode_section.h: the behaviours and hold mode overrides) follows the cells, and the crc covers both
#define FORMAT_KEYCODES 4
#define KEYCODES_HEADER_SIZE 28
#define KEYCODES_SECTION_MAX                                                                                                        \
    (KEYCODE_SECTION_HEADER + CUSTOM_KEYCODES_MAX_BEHAVIOURS * KEYCODE_SECTION_ENTRY + CUSTOM_KEYCODES_MAX_OVERRIDES * KEYCODE_SECTION_OVERRIDE + 2 + \
     CUSTOM_KEYCODES_MAX_POOL)
#define ENTRY_SIZE 6
static const uint8_t magic[4] = {'A', 'L', 'A', 'Y'};
// 5: 5.17.0. 6, 7 (5.20.0): a layer's colour (index 0, then h and s) and its label (index n: characters 2n and 2n + 1,
// 0 past the end), which _APP takes too: the app profile's own label and colour still come first. 8 (5.28.0): a wing
// panel part's colour (index half * 2 + part, rgb_ledmaps.h's PANEL_*; then h and s). 9, 10 (5.30.0, led-animations.md):
// a led's animation (index as kind 2's with sub 0, a dpad led's as kind 3's with sub 1; the value its table entry,
// LED_ANIM_NONE for none) and a table entry's field (layer 0, index the entry, sub an ANIM_FIELD_*). a file with any
// kind 10 replaces the compiled table and every compiled cell, so it carries every animated led. 11 (5.31.0, R2): a
// layer's own animation (index 0, sub 0; the value its table entry, LED_ANIM_NONE for none, then its LED_ANIM_TARGET_*s)
// 9 with sub 2 (5.33.0, R4): an encoder's still animation, index the encoder. 12 (5.33.0): an encoder's turn style
// (index the encoder, sub 0; the value LED_ANIM_TURN_*, 0 for the layer below's). 13 (5.36.0, trackball-and-haptics.md,
// T1): a layer's trackball field (index TB_RIGHT, TB_LEFT or TB_AUTOMOUSE, sub the field, pointing_layers.h; the value,
// TB_UNSET for none, which the host sends for a field taken out so the compiled one doesn't show through). 14, 15, 16
// (5.38.0, T2): a layer's haptic field (index enum haptic_device, or HAPTIC_LAYER_WHEN; sub 0), a key's (index its
// LAYOUT place, sub HAPTIC_CELL_EFFECT or _WHEN) and an encoder turn's (index the encoder, sub the direction, 0 ccw):
// the value an effect (0 off) or a when (HAPTIC_WHEN_*), 65535 none (haptic_layers.h)
enum { KIND_KEY = 1, KIND_LED = 2, KIND_DPAD = 3, KIND_ENCODER = 4, KIND_ENCODER_LED = 5, KIND_LAYER_COLOUR = 6, KIND_LAYER_LABEL = 7, KIND_PANEL_LED = 8, KIND_ANIM = 9, KIND_ANIM_FIELD = 10, KIND_LAYER_ANIM = 11, KIND_ENCODER_TURN = 12, KIND_TRACKBALL = 13, KIND_LAYER_HAPTIC = 14, KIND_KEY_HAPTIC = 15, KIND_ENCODER_HAPTIC = 16 };
enum { ANIM_FIELD_EFFECT = 0, ANIM_FIELD_PERIOD = 1, ANIM_FIELD_DEPTH = 2, ANIM_FIELD_COLOUR = 3, ANIM_FIELD_COLOUR2 = 4, ANIM_FIELD_FLAGS = 5 };
#define PANEL_LEDS (2 * PANEL_PARTS) // both halves
#define LABEL_LEN 8 // the screens' layer cell, as an app profile's label

// requests (data[3]) of the host's _LAYERS packets
enum { LAYERS_INFO = 0x01, LAYERS_NAME = 0x02, LAYERS_LIVE_BEGIN = 0x03, LAYERS_LIVE_ENTRIES = 0x04, LAYERS_LIVE_COMMIT = 0x05 };
// a live edit's replies (out[6]): live-layer-edits.md
enum { LIVE_OK = 0, LIVE_FULL = 1, LIVE_BAD = 2, LIVE_REFUSED = 3, LIVE_OTHER_FIRMWARE = 4 };
#define NAME_OFFSET 10

#ifndef LAYERS_OVERLAY_MAX_LAYERS
#    define LAYERS_OVERLAY_MAX_LAYERS 8 // layers the overlay has room for; a keymap with more gets none
#endif
_Static_assert(_MGMT < LAYERS_OVERLAY_MAX_LAYERS, "more layers than LAYERS_OVERLAY_MAX_LAYERS");

#define LAYOUT_KEYS 74 // LAYOUT's arguments
#define KEY_LEDS (RGB_LEDMAP_PER_HALF * 2)
#define DPAD_LEDS (RGB_DPAD_COUNT * 2)
#define SLOTS (MATRIX_ROWS * MATRIX_COLS)
#define BITS(n) (((n) + 31) / 32)

// each matrix position's LAYOUT argument (+1; 0 is no key), and each chain led's LEDMAP argument, as app_profile.c
// finds them; the file names keys and leds by their place in LAYOUT and LEDMAP, as layers.json does
static const uint8_t layout_arg[MATRIX_ROWS][MATRIX_COLS] = LAYOUT(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74);
static const uint8_t ledmap_arg[KEY_LEDS] = LEDMAP(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57);

// layers.c (generated from layers.json)
extern const char *const layer_enum_names[];

typedef struct {
    uint16_t keys[LAYERS_OVERLAY_MAX_LAYERS][SLOTS];
    uint32_t key_set[LAYERS_OVERLAY_MAX_LAYERS][BITS(SLOTS)];
    uint16_t encoders[LAYERS_OVERLAY_MAX_LAYERS][NUM_ENCODERS][NUM_DIRECTIONS];
    uint32_t encoder_set[LAYERS_OVERLAY_MAX_LAYERS];
    uint8_t  leds[LAYERS_OVERLAY_MAX_LAYERS][KEY_LEDS + DPAD_LEDS][2]; // h, s; the dpad's after the keys'
    uint32_t led_set[LAYERS_OVERLAY_MAX_LAYERS][BITS(KEY_LEDS + DPAD_LEDS)];
    uint8_t  encoder_leds[LAYERS_OVERLAY_MAX_LAYERS][NUM_ENCODERS][ENCODER_LEDS][2]; // h, s; own, ccw, cw
    uint32_t encoder_led_set[LAYERS_OVERLAY_MAX_LAYERS];
    uint8_t  panel_leds[LAYERS_OVERLAY_MAX_LAYERS][PANEL_LEDS][2]; // h, s; half * 2 + part
    uint8_t  panel_led_set[LAYERS_OVERLAY_MAX_LAYERS];             // a bit per panel led
    uint8_t  anims[LAYERS_OVERLAY_MAX_LAYERS][KEY_LEDS + DPAD_LEDS + NUM_ENCODERS]; // a table entry + 1, 0 none; the dpad's after the keys', the encoders' last
    uint8_t  encoder_turns[LAYERS_OVERLAY_MAX_LAYERS][NUM_ENCODERS];                // LED_ANIM_TURN_*, 0 none
    led_anim_t anim_table[LED_ANIMS_MAX];
    uint8_t    layer_anims[LAYERS_OVERLAY_MAX_LAYERS][2]; // a layer's own: its table entry + 1 (0 none), its targets
    bool       has_anims; // any kind 10: the table above replaces the compiled one, and these cells the compiled ones
    uint16_t trackball[LAYERS_OVERLAY_MAX_LAYERS][TB_FIELDS]; // a value or TB_UNSET, where trackball_set says
    uint16_t trackball_set[LAYERS_OVERLAY_MAX_LAYERS];         // a bit per field the file gives
    uint8_t  layer_haptic[LAYERS_OVERLAY_MAX_LAYERS][HAPTIC_LAYER_FIELDS]; // a value or HAPTIC_NONE, where layer_haptic_set says
    uint8_t  layer_haptic_set[LAYERS_OVERLAY_MAX_LAYERS];
    uint8_t  key_haptic[LAYERS_OVERLAY_MAX_LAYERS][SLOTS][HAPTIC_CELL_FIELDS];
    uint32_t key_haptic_set[LAYERS_OVERLAY_MAX_LAYERS][BITS(SLOTS * HAPTIC_CELL_FIELDS)];
    uint8_t  encoder_haptic[LAYERS_OVERLAY_MAX_LAYERS][NUM_ENCODERS][NUM_DIRECTIONS];
    uint32_t encoder_haptic_set[LAYERS_OVERLAY_MAX_LAYERS];
    uint8_t  layer_colour[LAYERS_OVERLAY_MAX_LAYERS][2]; // h, s
    char     label[LAYERS_OVERLAY_MAX_LAYERS][LABEL_LEN + 1];
    uint8_t  layer_colour_set; // a bit per layer
    uint8_t  label_set;
    uint16_t entries;
    uint32_t from_crc; // format 2: the crc of the layers.json the file was built from (0 for format 1)
    bool              has_keycodes; // format 4: the keycode section, checked
    keycode_section_t keycodes_info;
    uint8_t           keycodes[KEYCODES_SECTION_MAX];
} overlay_t;
_Static_assert(LAYERS_OVERLAY_MAX_LAYERS <= 8, "layer_colour_set and label_set are a byte each");
_Static_assert(NUM_ENCODERS * NUM_DIRECTIONS <= 32, "encoder_set is one word per layer");
_Static_assert(NUM_ENCODERS * ENCODER_LEDS <= 32, "encoder_led_set is one word per layer");
_Static_assert(PANEL_LEDS <= 8, "panel_led_set is a byte per layer");
_Static_assert(TB_FIELDS <= 16, "trackball_set is 16 bits per layer");
_Static_assert(HAPTIC_LAYER_FIELDS <= 8, "layer_haptic_set is a byte per layer");

static overlay_t live;                      // main loop
static layers_overlay_status_t live_status; // main loop
// main loop: lookups read `live`. true once a file is applied; kept while the file goes stale (STALE): the copy to the
// other half, and the host's own writes, bring layers.json and layers.bin one after the other, and between the two the
// old file is closer to both than the compiled layers are (issue 42). anything else (no file, damaged, other firmware,
// refused, safe start) drops back to the compiled layers
static bool      live_in_use;
static uint16_t  live_generation;           // main loop: counts the swaps and live edits, so the screens redraw a new label
static bool      safe_start;                // master: the safe start key was held at power-up

static overlay_t                        pending; // file thread, under `lock`
static volatile layers_overlay_status_t pending_status;
static volatile bool                    pending_ready;
static MUTEX_DECL(lock);

static uint32_t layout_id; // set at post_init, read by the file thread after

static inline bool bit(const uint32_t *set, uint16_t i) {
    return set[i / 32] & (1UL << (i % 32));
}
static inline void set_bit(uint32_t *set, uint16_t i) {
    set[i / 32] |= 1UL << (i % 32);
}

// a layer's name; empty for a number layers.json doesn't name
static const char *layer_name(uint8_t layer) {
    return layer_enum_names[layer] ? layer_enum_names[layer] : "";
}

static uint8_t layer_count(void) {
    return MIN(keymap_layer_count(), LAYERS_OVERLAY_MAX_LAYERS);
}

// ---- the firmware's numbering, which a file must have been built for

static uint32_t fnv(uint32_t h, const void *data, size_t len) {
    const uint8_t *p = data;
    for (size_t i = 0; i < len; i++) h = (h ^ p[i]) * 16777619UL;
    return h;
}
static uint32_t fnv16(uint32_t h, uint16_t v) {
    return fnv(h, &v, sizeof(v));
}

// changes when anything a built file's numbers depend on does: the layout's shape, the layers and their order, the
// keymap's custom keycodes, or qmk's keycode ranges. not on every build, so a reflash that changes none of them keeps
// the overlay without the host
#define CUSTOM_KEYCODE_NAME(name) #name,
static const char *const custom_names[] = {CUSTOM_KEYCODE_LIST(CUSTOM_KEYCODE_NAME)};
#undef CUSTOM_KEYCODE_NAME

static uint32_t compute_layout_id(void) {
    uint32_t h = 2166136261UL;
    h          = fnv16(h, FORMAT_VERSION);
    h          = fnv16(h, MATRIX_ROWS);
    h          = fnv16(h, MATRIX_COLS);
    h          = fnv16(h, NUM_ENCODERS);
    h          = fnv16(h, KEY_LEDS);
    h          = fnv16(h, DPAD_LEDS);
    h          = fnv16(h, keymap_layer_count());
    for (uint8_t l = 0; l < keymap_layer_count(); l++) {
        h = fnv(h, layer_name(l), strlen(layer_name(l)) + 1);
    }
    h = fnv16(h, SAFE_RANGE);
    for (uint8_t i = 0; i < ARRAY_SIZE(custom_names); i++) {
        h = fnv(h, custom_names[i], strlen(custom_names[i]) + 1);
    }
    static const uint16_t anchors[] = {KC_A, KC_ENTER, QK_MODS, QK_MOD_TAP, QK_LAYER_TAP, QK_MOMENTARY, QK_TO, QK_TOGGLE_LAYER, QK_ONE_SHOT_LAYER, QK_LAYER_TAP_TOGGLE, QK_LAYER_MOD, QK_BOOT, QK_KB_0, QK_USER_0};
    h = fnv(h, anchors, sizeof(anchors));
    // the keycode section's limits (5.27.0): a firmware with smaller ones takes a bigger file for other firmware's
    h = fnv16(h, CUSTOM_KEYCODES_MAX_BEHAVIOURS);
    h = fnv16(h, CUSTOM_KEYCODES_MAX_OVERRIDES);
    return fnv16(h, CUSTOM_KEYCODES_MAX_POOL);
}

// ---- the lockout check

static bool reaches_mgmt(uint16_t kc) {
    if (kc == QK_BOOT) return true;
    if (IS_QK_MOMENTARY(kc)) return QK_MOMENTARY_GET_LAYER(kc) == _MGMT;
    if (IS_QK_TOGGLE_LAYER(kc)) return QK_TOGGLE_LAYER_GET_LAYER(kc) == _MGMT;
    if (IS_QK_TO(kc)) return QK_TO_GET_LAYER(kc) == _MGMT;
    if (IS_QK_ONE_SHOT_LAYER(kc)) return QK_ONE_SHOT_LAYER_GET_LAYER(kc) == _MGMT;
    if (IS_QK_LAYER_TAP_TOGGLE(kc)) return QK_LAYER_TAP_TOGGLE_GET_LAYER(kc) == _MGMT;
    if (IS_QK_LAYER_MOD(kc)) return QK_LAYER_MOD_GET_LAYER(kc) == _MGMT;
    if (IS_QK_LAYER_TAP(kc)) return QK_LAYER_TAP_GET_LAYER(kc) == _MGMT;
    return false;
}

// some key, on some layer, is QK_BOOT or a way to _MGMT, with the overlay over the compiled layers (o NULL: without)
static bool has_way_out(const overlay_t *o) {
    for (uint8_t l = 0; l < layer_count(); l++) {
        if (l == _APP) continue; // the host fills it, and may not be running
        for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
            for (uint8_t col = 0; col < MATRIX_COLS; col++) {
                const uint16_t slot = row * MATRIX_COLS + col;
                const uint16_t kc   = o && bit(o->key_set[l], slot) ? o->keys[l][slot] : keycode_at_keymap_location(l, row, col);
                if (reaches_mgmt(kc)) return true;
            }
        }
    }
    return false;
}

// ---- loading (file thread)

static uint16_t get16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}
static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

// one entry into o (`pending`, or `live` for a live edit), or only checked when o is NULL; false if this firmware has no
// such cell
static bool take_entry(overlay_t *o, const uint8_t *e) {
    const uint8_t layer = e[0], kind = e[1], index = e[2], sub = e[3];
    const uint16_t value = get16(&e[4]);
    if (layer >= layer_count()) return false;
    if (layer == _APP && kind != KIND_LAYER_COLOUR && kind != KIND_LAYER_LABEL) return false; // the host fills its keys
    switch (kind) {
        case KIND_KEY: {
            if (index >= LAYOUT_KEYS) return false;
            for (uint16_t slot = 0; slot < SLOTS; slot++) {
                if (layout_arg[slot / MATRIX_COLS][slot % MATRIX_COLS] == index + 1) {
                    if (!o) return true;
                    o->keys[layer][slot] = value;
                    set_bit(o->key_set[layer], slot);
                    return true;
                }
            }
            return false;
        }
        case KIND_LED:
            if (index >= KEY_LEDS) return false;
            for (uint8_t chain = 0; chain < KEY_LEDS; chain++) {
                if (ledmap_arg[chain] == index) {
                    if (!o) return true;
                    o->leds[layer][chain][0] = e[4];
                    o->leds[layer][chain][1] = e[5];
                    set_bit(o->led_set[layer], chain);
                    return true;
                }
            }
            return false;
        case KIND_DPAD:
            if (index >= DPAD_LEDS) return false;
            if (!o) return true;
            o->leds[layer][KEY_LEDS + index][0] = e[4];
            o->leds[layer][KEY_LEDS + index][1] = e[5];
            set_bit(o->led_set[layer], KEY_LEDS + index);
            return true;
        case KIND_ENCODER:
            if (index >= NUM_ENCODERS || sub >= NUM_DIRECTIONS) return false;
            if (!o) return true;
            o->encoders[layer][index][sub] = value;
            o->encoder_set[layer] |= 1UL << (index * NUM_DIRECTIONS + sub);
            return true;
        case KIND_ENCODER_LED:
            if (index >= NUM_ENCODERS || sub >= ENCODER_LEDS) return false;
            if (!o) return true;
            o->encoder_leds[layer][index][sub][0] = e[4];
            o->encoder_leds[layer][index][sub][1] = e[5];
            o->encoder_led_set[layer] |= 1UL << (index * ENCODER_LEDS + sub);
            return true;
        case KIND_PANEL_LED:
            if (index >= PANEL_LEDS || sub != 0) return false;
            if (!o) return true;
            o->panel_leds[layer][index][0] = e[4];
            o->panel_leds[layer][index][1] = e[5];
            o->panel_led_set[layer] |= 1U << index;
            return true;
        case KIND_ANIM: {
            if (sub > 2 || (e[4] >= LED_ANIMS_MAX && e[4] != LED_ANIM_NONE) || e[5] != 0) return false;
            uint16_t at = KEY_LEDS + index; // the dpad's
            if (sub == 2) {
                if (index >= NUM_ENCODERS) return false;
                at = KEY_LEDS + DPAD_LEDS + index;
            } else if (sub == 0) {
                if (index >= KEY_LEDS) return false;
                for (at = 0; at < KEY_LEDS && ledmap_arg[at] != index; at++) {
                }
                if (at == KEY_LEDS) return false;
            } else if (index >= DPAD_LEDS) {
                return false;
            }
            if (!o) return true;
            o->anims[layer][at] = e[4] == LED_ANIM_NONE ? 0 : e[4] + 1;
            return true;
        }
        case KIND_ENCODER_TURN:
            if (index >= NUM_ENCODERS || sub != 0 || e[4] != 0 || e[5] > LED_ANIM_TURN_METER) return false;
            if (!o) return true;
            o->encoder_turns[layer][index] = e[5];
            return true;
        case KIND_TRACKBALL: {
            const uint8_t field = TB_FIELD(index, sub);
            if (index >= TB_INDEXES || sub >= (index == TB_AUTOMOUSE ? TB_AUTOMOUSE_FIELDS : TB_BALL_FIELDS) || !tb_valid(field, value)) return false;
            if (!o) return true;
            o->trackball[layer][field] = value;
            o->trackball_set[layer] |= 1U << field;
            return true;
        }
        case KIND_LAYER_HAPTIC:
        case KIND_KEY_HAPTIC:
        case KIND_ENCODER_HAPTIC: {
            // an effect or a when, or none
            const bool when = (kind == KIND_LAYER_HAPTIC && index == HAPTIC_LAYER_WHEN) || (kind == KIND_KEY_HAPTIC && sub == HAPTIC_CELL_WHEN);
            if (value != 0xFFFF && value >= (when ? HAPTIC_WHENS : DRV2605L_EFFECT_COUNT)) return false;
            const uint8_t v = value == 0xFFFF ? HAPTIC_NONE : value;
            if (kind == KIND_LAYER_HAPTIC) {
                if (index >= HAPTIC_LAYER_FIELDS || sub != 0) return false;
                if (!o) return true;
                o->layer_haptic[layer][index] = v;
                o->layer_haptic_set[layer] |= 1U << index;
                return true;
            }
            if (kind == KIND_ENCODER_HAPTIC) {
                if (index >= NUM_ENCODERS || sub >= NUM_DIRECTIONS) return false;
                if (!o) return true;
                o->encoder_haptic[layer][index][sub] = v;
                o->encoder_haptic_set[layer] |= 1UL << (index * NUM_DIRECTIONS + sub);
                return true;
            }
            if (index >= LAYOUT_KEYS || sub >= HAPTIC_CELL_FIELDS) return false;
            for (uint16_t slot = 0; slot < SLOTS; slot++) {
                if (layout_arg[slot / MATRIX_COLS][slot % MATRIX_COLS] == index + 1) {
                    if (!o) return true;
                    o->key_haptic[layer][slot][sub] = v;
                    set_bit(o->key_haptic_set[layer], slot * HAPTIC_CELL_FIELDS + sub);
                    return true;
                }
            }
            return false;
        }
        case KIND_LAYER_ANIM:
            if (index != 0 || sub != 0 || (e[4] >= LED_ANIMS_MAX && e[4] != LED_ANIM_NONE) || e[5] > LED_ANIM_TARGETS) return false;
            if (!o) return true;
            o->layer_anims[layer][0] = e[4] == LED_ANIM_NONE ? 0 : e[4] + 1;
            o->layer_anims[layer][1] = e[5];
            return true;
        case KIND_ANIM_FIELD: {
            if (layer != 0 || index >= LED_ANIMS_MAX || sub > ANIM_FIELD_FLAGS) return false;
            if (sub == ANIM_FIELD_EFFECT && (value < LED_ANIM_BREATHE || value >= LED_ANIM_EFFECTS)) return false;
            if (sub == ANIM_FIELD_PERIOD && value == 0) return false;
            if (sub == ANIM_FIELD_DEPTH && value > 100) return false;
            if (!o) return true;
            led_anim_t *a = &o->anim_table[index];
            switch (sub) {
                case ANIM_FIELD_EFFECT: a->effect = value; break;
                case ANIM_FIELD_PERIOD: a->period = value; break;
                case ANIM_FIELD_DEPTH: a->depth = value; break;
                case ANIM_FIELD_COLOUR: a->h = e[4], a->s = e[5]; break;
                case ANIM_FIELD_COLOUR2: a->h2 = e[4], a->s2 = e[5]; break;
                default: a->flags = value; break;
            }
            o->has_anims = true;
            return true;
        }
        case KIND_LAYER_COLOUR:
            if (index != 0 || sub != 0) return false;
            if (!o) return true;
            o->layer_colour[layer][0] = e[4];
            o->layer_colour[layer][1] = e[5];
            o->layer_colour_set |= 1U << layer;
            return true;
        case KIND_LAYER_LABEL:
            if (index >= LABEL_LEN / 2 || sub != 0) return false;
            for (uint8_t i = 0; i < 2; i++) {
                const uint8_t c = e[4 + i];
                if (c != 0 && (c < 32 || c > 126)) return false; // the screens' font has printable ascii only
            }
            if (!o) return true;
            for (uint8_t i = 0; i < 2; i++) o->label[layer][index * 2 + i] = (char)e[4 + i];
            o->label_set |= 1U << layer;
            return true;
        default:
            return false;
    }
}

static layers_overlay_status_t load(lfs_t *fs) {
    static uint8_t                buffer[STORAGE_FS_CACHE_SIZE];
    static uint8_t                chunk[ENTRY_SIZE * 40];
    static struct lfs_file_config config = {.buffer = buffer};
    lfs_file_t                    file;
    memset(&pending, 0, sizeof(pending));
    if (lfs_file_opencfg(fs, &file, OVERLAY_PATH, LFS_O_RDONLY, &config) != LFS_ERR_OK) return LAYERS_OVERLAY_NONE;

    layers_overlay_status_t status = LAYERS_OVERLAY_DAMAGED;
    uint8_t                 header[KEYCODES_HEADER_SIZE];
    const lfs_soff_t        size = lfs_file_size(fs, &file);
    if (lfs_file_read(fs, &file, header, HEADER_SIZE) == HEADER_SIZE && memcmp(header, magic, sizeof(magic)) == 0 &&
        header[4] >= FORMAT_VERSION && header[4] <= FORMAT_KEYCODES) {
        const uint16_t count        = get16(&header[6]);
        const bool     has_keycodes = header[4] == FORMAT_KEYCODES;
        const bool     sparse       = header[4] == FORMAT_SPARSE || has_keycodes;
        const bool     from_layers  = header[4] == FORMAT_FROM_LAYERS || sparse;
        const uint8_t  header_size  = has_keycodes ? KEYCODES_HEADER_SIZE : sparse ? SPARSE_HEADER_SIZE : from_layers ? FROM_LAYERS_HEADER_SIZE : HEADER_SIZE;
        uint32_t       layers_crc;
        uint16_t       section = 0;
        if (header_size > HEADER_SIZE && lfs_file_read(fs, &file, &header[HEADER_SIZE], header_size - HEADER_SIZE) != header_size - HEADER_SIZE) {
            status = LAYERS_OVERLAY_DAMAGED;
        } else if (get32(&header[8]) != layout_id || (sparse && get32(&header[FROM_LAYERS_HEADER_SIZE]) != layers_seed_factory_crc())) {
            status = LAYERS_OVERLAY_OTHER_FIRMWARE; // a format 3 file's cells are over another build's factory layers
        } else if (from_layers && (!storage_files_crc(fs, LAYERS_SEED_LAYERS_FILE, &layers_crc) || layers_crc != get32(&header[HEADER_SIZE]))) {
            status = LAYERS_OVERLAY_STALE;
        } else if (has_keycodes && ((section = get16(&header[SPARSE_HEADER_SIZE])) > KEYCODES_SECTION_MAX || header[26] != 0 || header[27] != 0)) {
            status = LAYERS_OVERLAY_DAMAGED;
        } else if (size == header_size + (lfs_soff_t)count * ENTRY_SIZE + section) {
            uint32_t crc  = 0xFFFFFFFF;
            bool     good = true;
            for (uint16_t done = 0; good && done < count;) {
                const uint16_t n   = MIN(count - done, sizeof(chunk) / ENTRY_SIZE);
                const lfs_ssize_t got = lfs_file_read(fs, &file, chunk, n * ENTRY_SIZE);
                if (got != n * ENTRY_SIZE) {
                    good = false;
                    break;
                }
                crc = lfs_crc(crc, chunk, got);
                for (uint16_t i = 0; good && i < n; i++) good = take_entry(&pending, &chunk[i * ENTRY_SIZE]);
                done += n;
            }
            // the keycode section, checked whole (a damaged one makes the file damaged); an index it leaves to the
            // factory's has to be there
            if (good && has_keycodes) {
                good = lfs_file_read(fs, &file, pending.keycodes, section) == section;
                if (good) crc = lfs_crc(crc, pending.keycodes, section);
                good = good && keycode_section_check(pending.keycodes, section, CUSTOM_KEYCODES_MAX_BEHAVIOURS, CUSTOM_KEYCODES_MAX_OVERRIDES,
                                                     CUSTOM_KEYCODES_MAX_POOL, custom_keycodes_factory(), &pending.keycodes_info);
                pending.has_keycodes = good;
            }
            if (good && (crc ^ 0xFFFFFFFF) == get32(&header[12])) {
                pending.entries  = count;
                pending.from_crc = from_layers ? get32(&header[HEADER_SIZE]) : 0;
                // a file that would lock the keyboard out is refused, unless the compiled layers have no way out either
                status = has_way_out(&pending) || !has_way_out(NULL) ? LAYERS_OVERLAY_APPLIED : LAYERS_OVERLAY_REFUSED;
            }
        }
    }
    lfs_file_close(fs, &file);
    if (status != LAYERS_OVERLAY_APPLIED) memset(&pending, 0, sizeof(pending));
    return status;
}

// storage_files.c, on the file thread: a host file changed, or (name NULL) the file system was just mounted
void storage_file_changed_user(lfs_t *fs, const char *name) {
    if (name) {
        layers_seed_changed(fs, name);
    } else {
        layers_seed_mounted(fs); // first: a format 2 layers.bin is checked against the layers.json this leaves
    }
    // layers.json too: a format 2 layers.bin is used only while layers.json is the one it was built from
    if (name && strcmp(name, "layers.bin") != 0 && strcmp(name, LAYERS_SEED_LAYERS_FILE) != 0) return;
    chMtxLock(&lock);
    pending_status = load(fs);
    pending_ready  = true;
    chMtxUnlock(&lock);
}

static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) return true;
    }
    return false;
}

// ---- live edits (live-layer-edits.md, 5.21.0)
//
// one save's changed cells, sent by the host as a batch the moment the menu-bar app saves, and written over `live` at
// once, while layers.json and layers.bin are written and copied to the other half in the background (seconds on this
// half, most of a minute on the other). every half keeps its batches, oldest first, and writes them over `live` again
// whenever a new file is swapped in, so what a half shows only moves forward. a half drops a batch once it has applied
// a layers.bin built from that batch's layers.json (its target) or a later batch's; one built from the layers.json the
// batch was made against (its base) is the older file still arriving, and keeps it; any other (a reset, a merge, a save
// the host sent as files only) drops them all, and the file wins.
//
// keys are the master's alone; the master sends a batch's led cells to the other half over RPC_ID_USER_FW_SYNC (qmk's
// 32 split transactions are all taken; firmware.c tells the two apart by length), on commit and every
// LAYERS_LIVE_SYNC_MS after, and keeps the batch until the other half answers with a layers.bin that has it, so a
// restart there is repaired

#ifndef LAYERS_LIVE_MAX_BATCHES
#    define LAYERS_LIVE_MAX_BATCHES 4 // saves held at once, per half
#endif
#ifndef LAYERS_LIVE_MAX_ENTRIES
#    define LAYERS_LIVE_MAX_ENTRIES 64 // cells held at once, per half; a bigger save goes by the files alone
#endif
#ifndef LAYERS_LIVE_SYNC_MS
#    define LAYERS_LIVE_SYNC_MS 2000 // master: resends the batches the other half hasn't got in a file this often
#endif
#define LIVE_RPC_ENTRIES 3 // cells per rpc
#define LIVE_RPC_QUEUE 8   // slave: rpcs waiting for the main loop
_Static_assert(LAYERS_LIVE_MAX_ENTRIES <= 64, "staging_got is one 64-bit word");

typedef struct {
    uint32_t target;     // crc-32 of the layers.json these cells are from
    uint32_t base;       // crc-32 of the layers.json the host compared it with
    uint8_t  number;     // the host's, 1-255; with target, which batch this is
    uint8_t  first;      // its cells in live_entries
    uint8_t  count;
    bool     in_live;    // written over `live`
    bool     done_here;  // this half applied a layers.bin with these cells
    bool     done_there; // master: so has the other half (or it has none of them)
    bool     sent;       // master: sent to the other half at least once
} live_batch_t;

static uint8_t      live_entries[LAYERS_LIVE_MAX_ENTRIES][ENTRY_SIZE]; // as layers.bin's; each batch's together
static live_batch_t batches[LAYERS_LIVE_MAX_BATCHES];                  // oldest first
static uint8_t      batch_count;
static live_batch_t staging; // the batch coming in (the host's on the master, the master's on the slave), after the rest
static bool         staging_open;
static bool         staging_held;   // master: a resend of a batch already held; commit only acks it
static uint64_t     staging_got;    // a bit per cell received
static uint32_t     passed[LAYERS_LIVE_MAX_BATCHES]; // slave: targets lately dropped as in a file, so a resend crossing
static uint8_t      passed_next;                     // the drop isn't taken again

// rpc, master to slave: a batch's led cells, LIVE_RPC_ENTRIES at a time. the slave answers with its own layers.bin's
typedef struct PACKED {
    uint8_t  tag; // LIVE_RPC_TAG
    uint8_t  number;
    uint8_t  count; // the batch's led cells
    uint8_t  first; // this rpc's first
    uint32_t target;
    uint32_t base;
    uint8_t  entries[LIVE_RPC_ENTRIES][ENTRY_SIZE];
} layers_live_rpc_t;
typedef struct PACKED {
    uint8_t  has_file; // a format 2 layers.bin is in use
    uint32_t crc;      // the layers.json it was built from
    uint8_t  batches;
} layers_live_reply_t;
#define LIVE_RPC_TAG 'L'
_Static_assert(sizeof(layers_live_rpc_t) == LAYERS_OVERLAY_RPC_SIZE, "layers_live_rpc_t isn't LAYERS_OVERLAY_RPC_SIZE");
_Static_assert(sizeof(layers_live_rpc_t) <= RPC_M2S_BUFFER_SIZE && sizeof(layers_live_reply_t) <= RPC_S2M_BUFFER_SIZE, "a live edit rpc doesn't fit the split rpc buffers");

// slave: the handler (serial thread) leaves rpcs here for the main loop
static layers_live_rpc_t     rpc_queue[LIVE_RPC_QUEUE];
static volatile uint8_t      rpc_head, rpc_tail; // the handler moves head, the main loop tail
static volatile layers_live_reply_t rpc_reply;   // the main loop keeps it current, the handler copies it

static bool live_has_cells(void) {
    return live_in_use || batch_count > 0;
}

static bool is_led_cell(const uint8_t *e) {
    return e[1] != KIND_KEY && e[1] != KIND_ENCODER;
}

static uint8_t used_entries(void) {
    return batch_count ? batches[batch_count - 1].first + batches[batch_count - 1].count : 0;
}

// the n oldest batches out of the table. `live` keeps their cells: a file has them, or the swap that dropped them writes
// `live` again
static void drop_batches(uint8_t n) {
    if (n == 0) return;
    const uint8_t gone = batches[n - 1].first + batches[n - 1].count;
    const uint8_t end  = used_entries() + (staging_open ? staging.count : 0); // staging's cells follow the table's
    memmove(live_entries[0], live_entries[gone], (end - gone) * ENTRY_SIZE);
    memmove(&batches[0], &batches[n], (batch_count - n) * sizeof(batches[0]));
    batch_count -= n;
    for (uint8_t i = 0; i < batch_count; i++) batches[i].first -= gone;
    if (staging_open) staging.first -= gone;
}

static bool was_passed(uint32_t target) {
    for (uint8_t i = 0; i < LAYERS_LIVE_MAX_BATCHES; i++) {
        if (passed[i] == target && target != 0) return true;
    }
    return false;
}

// drops the oldest batches both halves have in a file (the slave: this one)
static void drop_done(void) {
    uint8_t n = 0;
    while (n < batch_count && batches[n].done_here && (batches[n].done_there || !is_keyboard_master())) n++;
    if (!is_keyboard_master()) {
        for (uint8_t i = 0; i < n; i++) {
            passed[passed_next] = batches[i].target;
            passed_next         = (passed_next + 1) % LAYERS_LIVE_MAX_BATCHES;
        }
    }
    drop_batches(n);
}

// this half just swapped in a layers.bin built from the layers.json with this crc (0: format 1)
static void live_file_applied(uint32_t crc) {
    int8_t newest = -1;
    bool   older  = false;
    for (uint8_t i = 0; i < batch_count; i++) {
        if (batches[i].target == crc) newest = i;
        if (batches[i].base == crc) older = true;
    }
    if (newest >= 0) {
        for (int8_t i = 0; i <= newest; i++) batches[i].done_here = true;
        drop_done();
    } else if (!older) {
        drop_batches(batch_count);
    }
}

// master: the other half's answer, the layers.bin it has in use
static void live_other_has(const layers_live_reply_t *reply) {
    if (!reply->has_file) return;
    int8_t newest = -1;
    for (uint8_t i = 0; i < batch_count; i++) {
        if (batches[i].target == reply->crc) newest = i;
    }
    for (int8_t i = 0; i <= newest; i++) batches[i].done_there = true;
    drop_done();
}

static bool live_waiting(void) {
    for (uint8_t i = 0; i < batch_count; i++) {
        if (!batches[i].in_live) return true;
    }
    return false;
}

// writes the batches not yet over `live` over it, oldest first
static void live_apply(void) {
    for (uint8_t b = 0; b < batch_count; b++) {
        if (batches[b].in_live) continue;
        for (uint8_t i = 0; i < batches[b].count; i++) take_entry(&live, live_entries[batches[b].first + i]);
        batches[b].in_live = true;
    }
    live_generation++;
    if (is_keyboard_master()) send_wled_layer(layer_state); // same layer, maybe a new colour
#if defined(POINTING_DEVICE_ENABLE)
    pointing_layers_changed();
#endif
}

// some key, on some layer, is QK_BOOT or a way to _MGMT, with the cells from..to of live_entries over `live` over the
// compiled layers
static bool live_has_way_out(uint8_t from, uint8_t to) {
    for (uint8_t l = 0; l < layer_count(); l++) {
        if (l == _APP) continue;
        for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
            for (uint8_t col = 0; col < MATRIX_COLS; col++) {
                const uint16_t slot  = row * MATRIX_COLS + col;
                const uint8_t  arg   = layout_arg[row][col];
                bool           found = false;
                uint16_t       kc    = 0;
                for (uint8_t i = to; arg && i-- > from;) {
                    const uint8_t *e = live_entries[i];
                    if (e[0] == l && e[1] == KIND_KEY && e[2] == arg - 1) {
                        kc    = get16(&e[4]);
                        found = true;
                        break;
                    }
                }
                if (!found) kc = bit(live.key_set[l], slot) ? live.keys[l][slot] : keycode_at_keymap_location(l, row, col); // `live` is all clear without a file
                if (reaches_mgmt(kc)) return true;
            }
        }
    }
    return false;
}

// opens staging for a batch of count cells, making room by dropping batches this half already has in a file (on the
// master, the other half's repair goes with them); false if there's no room
static bool live_open(uint8_t number, uint32_t target, uint32_t base, uint8_t count) {
    staging_open = false;
    while (batch_count > 0 && (batch_count == LAYERS_LIVE_MAX_BATCHES || used_entries() + count > LAYERS_LIVE_MAX_ENTRIES) && batches[0].done_here) {
        drop_batches(1);
    }
    if (batch_count == LAYERS_LIVE_MAX_BATCHES || used_entries() + count > LAYERS_LIVE_MAX_ENTRIES) return false;
    staging      = (live_batch_t){.number = number, .target = target, .base = base, .first = used_entries(), .count = count};
    staging_got  = 0;
    staging_held = false;
    staging_open = true;
    return true;
}

static void live_put(uint8_t index, const uint8_t *e) {
    if (index >= staging.count) return;
    memcpy(live_entries[staging.first + index], e, ENTRY_SIZE);
    staging_got |= 1ULL << index;
}

static bool live_complete(void) {
    return staging_got == (staging.count == 64 ? ~0ULL : (1ULL << staging.count) - 1);
}

// staging into the table, to be written over `live` on the main loop
static void live_commit(void) {
    staging.done_here = live_in_use && live.from_crc == staging.target; // the file in use already has it
    if (is_keyboard_master()) {
        staging.done_there = true; // unless it has a cell for the other half
        for (uint8_t i = 0; i < staging.count; i++) {
            if (is_led_cell(live_entries[staging.first + i])) staging.done_there = false;
        }
    }
    batches[batch_count++] = staging;
    staging_open           = false;
}

static int8_t held_batch(uint8_t number, uint32_t target) {
    for (uint8_t i = 0; i < batch_count; i++) {
        if (batches[i].number == number && batches[i].target == target) return i;
    }
    return -1;
}

// master: the host's live edit requests; the reply's result
static uint8_t live_begin(const uint8_t *data) {
    const uint8_t  number = data[6];
    const uint32_t target = get32(&data[7]), base = get32(&data[11]), layout = get32(&data[15]);
    const uint8_t  count  = data[19];
    staging_open          = false;
    if (layout != layout_id) return LIVE_OTHER_FIRMWARE;
    if (number == 0 || count == 0) return LIVE_BAD;
    if (safe_start) return LIVE_REFUSED;
    if (held_batch(number, target) >= 0) {
        // the host didn't hear the ack and sent it again: take the cells, and only ack the commit
        staging      = (live_batch_t){.number = number, .target = target, .first = used_entries(), .count = 0};
        staging_held = true;
        staging_open = true;
        return LIVE_OK;
    }
    if (count > LAYERS_LIVE_MAX_ENTRIES) return LIVE_FULL;
    return live_open(number, target, base, count) ? LIVE_OK : LIVE_FULL;
}

static void live_entries_in(const uint8_t *data) {
    if (!staging_open || staging_held || data[6] != staging.number) return;
    const uint8_t first = data[7];
    for (uint8_t i = 0; i < 4; i++) live_put(first + i, &data[8 + i * ENTRY_SIZE]);
}

static uint8_t live_commit_in(const uint8_t *data) {
    if (!staging_open || data[6] != staging.number) return LIVE_BAD;
    if (staging_held) {
        staging_open = false;
        return LIVE_OK;
    }
    if (!live_complete()) return LIVE_BAD; // staging stays open for the rest
    bool keys = false;
    for (uint8_t i = 0; i < staging.count; i++) {
        const uint8_t *e = live_entries[staging.first + i];
        if (!take_entry(NULL, e)) {
            staging_open = false;
            return LIVE_BAD;
        }
        keys |= e[1] == KIND_KEY;
    }
    // the batches not yet written over `live` (keys held), then this one
    uint8_t from = staging.first;
    for (uint8_t i = 0; i < batch_count; i++) {
        if (!batches[i].in_live) {
            from = batches[i].first;
            break;
        }
    }
    // as a file: refused if it would lock the keyboard out, unless the compiled layers have no way out either
    if (keys && !live_has_way_out(from, staging.first + staging.count) && has_way_out(NULL)) {
        staging_open = false;
        return LIVE_REFUSED;
    }
    live_commit();
    return LIVE_OK;
}

// master: sends a batch's led cells to the other half; false if the link failed
static bool live_send(live_batch_t *b) {
    layers_live_rpc_t rpc = {.tag = LIVE_RPC_TAG, .number = b->number, .target = b->target, .base = b->base};
    for (uint8_t i = 0; i < b->count; i++) {
        if (is_led_cell(live_entries[b->first + i])) rpc.count++;
    }
    uint8_t led = 0;
    for (uint8_t i = 0; i < b->count; i++) {
        const uint8_t *e = live_entries[b->first + i];
        if (!is_led_cell(e)) continue;
        memcpy(rpc.entries[led % LIVE_RPC_ENTRIES], e, ENTRY_SIZE);
        led++;
        if (led % LIVE_RPC_ENTRIES == 0 || led == rpc.count) {
            rpc.first = (led - 1) / LIVE_RPC_ENTRIES * LIVE_RPC_ENTRIES;
            layers_live_reply_t reply;
            if (!transaction_rpc_exec(RPC_ID_USER_FW_SYNC, sizeof(rpc), &rpc, sizeof(reply), &reply)) return false;
            live_other_has(&reply); // may drop batches, b among them, and move the rest
            const int8_t at = held_batch(rpc.number, rpc.target);
            if (at < 0) return true;
            b = &batches[at];
            memset(rpc.entries, 0, sizeof(rpc.entries));
        }
    }
    b->sent = true;
    return true;
}

// master: a new batch at once, then every LAYERS_LIVE_SYNC_MS while the other half hasn't got one in a file
static void live_sync_task(void) {
    static uint32_t last;
    if (batch_count == 0) return; // no timer read on an idle pass
    bool due = timer_elapsed32(last) >= LAYERS_LIVE_SYNC_MS;
    for (uint8_t i = 0; i < batch_count; i++) {
        if (!batches[i].done_there && !batches[i].sent) due = true;
    }
    if (!due) return;
    last = timer_read32();
    for (uint8_t i = 0; i < batch_count; i++) {
        if (batches[i].done_there) continue;
        const uint8_t  number = batches[i].number;
        const uint32_t target = batches[i].target;
        if (!live_send(&batches[i])) return;
        // a reply can drop batches: carry on after this one, wherever it is now (the rest go next pass if it's gone)
        const int8_t at = held_batch(number, target);
        if (at < 0) return;
        i = at;
    }
}

// slave, on the serial thread mid-transaction (firmware.c's handler): queues the rpc and answers
bool layers_overlay_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(layers_live_rpc_t) || ((const layers_live_rpc_t *)in_data)->tag != LIVE_RPC_TAG) return false;
    const uint8_t next = (rpc_head + 1) % LIVE_RPC_QUEUE;
    if (next != rpc_tail) { // full: the master's resend brings it again
        memcpy(&rpc_queue[rpc_head], in_data, sizeof(layers_live_rpc_t));
        rpc_head = next;
    }
    if (out_len == sizeof(layers_live_reply_t)) memcpy(out_data, (const void *)&rpc_reply, sizeof(layers_live_reply_t));
    return true;
}

// slave: one of the master's rpcs into staging, and staging into the table once it has every cell
static void live_rpc_one(const layers_live_rpc_t *rpc) {
    if (held_batch(rpc->number, rpc->target) >= 0 || was_passed(rpc->target)) return;
    if (live_in_use && live.from_crc == rpc->target) return; // the file in use already has it
    if (!staging_open || staging.number != rpc->number || staging.target != rpc->target) {
        if (rpc->count == 0 || rpc->count > LAYERS_LIVE_MAX_ENTRIES) return;
        // no room: the oldest go (this half shows the newest; its files bring the rest)
        while (batch_count > 0 && (batch_count == LAYERS_LIVE_MAX_BATCHES || used_entries() + rpc->count > LAYERS_LIVE_MAX_ENTRIES)) {
            drop_batches(1);
        }
        live_open(rpc->number, rpc->target, rpc->base, rpc->count);
    }
    for (uint8_t i = 0; i < LIVE_RPC_ENTRIES; i++) live_put(rpc->first + i, rpc->entries[i]);
    if (!live_complete()) return;
    for (uint8_t i = 0; i < staging.count; i++) {
        if (!take_entry(NULL, live_entries[staging.first + i])) {
            staging_open = false;
            return;
        }
    }
    live_commit();
}

// slave: the master's batches into the table
static void live_rpc_take(void) {
    while (rpc_tail != rpc_head) {
        live_rpc_one(&rpc_queue[rpc_tail]);
        rpc_tail = (rpc_tail + 1) % LIVE_RPC_QUEUE;
    }
}

static void live_task(void) {
    if (!is_keyboard_master()) {
        live_rpc_take();
        rpc_reply.has_file = live_in_use && live.from_crc != 0;
        rpc_reply.crc      = live.from_crc;
        rpc_reply.batches  = batch_count;
    }
    if (live_waiting() && !(is_keyboard_master() && any_key_down())) live_apply();
    if (is_keyboard_master()) live_sync_task();
}

// ---- main loop

void layers_overlay_post_init(void) {
    layout_id = compute_layout_id();
    layers_seed_post_init();
    if (is_keyboard_master()) {
        // the matrix still holds bootmagic's scan from power-up (quantum_init); the key is the second thumb key on the
        // half with usb, beside bootmagic's first
        safe_start = matrix_is_on(is_keyboard_left() ? LAYERS_OVERLAY_SAFE_ROW_LEFT : LAYERS_OVERLAY_SAFE_ROW_RIGHT, LAYERS_OVERLAY_SAFE_COL);
    }
}

static void swap_task(void) {
    if (!pending_ready) return;
    if (is_keyboard_master() && any_key_down()) return; // the old one stays in use meanwhile
    if (!chMtxTryLock(&lock)) return; // the file thread is loading a newer one
    layers_overlay_status_t status = pending_status;
    if (status == LAYERS_OVERLAY_APPLIED && safe_start) status = LAYERS_OVERLAY_SAFE_START;
    bool swapped = true;
    if (status == LAYERS_OVERLAY_APPLIED) {
        memcpy(&live, &pending, sizeof(live));
        live_in_use = true;
        live_file_applied(live.from_crc);
    } else if (status != LAYERS_OVERLAY_STALE || !live_in_use) {
        memset(&live, 0, sizeof(live));
        live_in_use = false;
        if (status == LAYERS_OVERLAY_NONE) drop_batches(batch_count); // LAYERS_RESET, or no layers.bin yet
    } else {
        swapped = false; // stale with a file in use: keep it until its matching layers.json or layers.bin arrives
    }
    live_status   = status;
    pending_ready = false;
    chMtxUnlock(&lock);
    if (swapped) {
        custom_keycodes_file_changed(); // a macro from the old file stops
        // the live edits still held go back over the new `live`; live_task writes them this pass
        for (uint8_t i = 0; i < batch_count; i++) batches[i].in_live = false;
        live_generation++;
        if (is_keyboard_master()) send_wled_layer(layer_state); // same layer, maybe a new colour
#if defined(POINTING_DEVICE_ENABLE)
        pointing_layers_changed();
#endif
    }
}

void layers_overlay_task(void) {
    swap_task();
    live_task();
}

bool layers_overlay_keycode(uint8_t layer, keypos_t key, uint16_t *keycode) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return false;
    if (key.row < MATRIX_ROWS && key.col < MATRIX_COLS) {
        const uint16_t slot = key.row * MATRIX_COLS + key.col;
        if (!bit(live.key_set[layer], slot)) return false;
        *keycode = live.keys[layer][slot];
        return true;
    }
    if ((key.row == KEYLOC_ENCODER_CW || key.row == KEYLOC_ENCODER_CCW) && key.col < NUM_ENCODERS) {
        const uint8_t dir = key.row == KEYLOC_ENCODER_CW ? 1 : 0;
        if (!(live.encoder_set[layer] & (1UL << (key.col * NUM_DIRECTIONS + dir)))) return false;
        *keycode = live.encoders[layer][key.col][dir];
        return true;
    }
    return false;
}

bool layers_overlay_colour(uint8_t layer, bool dpad, uint16_t index, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return false;
    if (dpad ? index >= DPAD_LEDS : index >= KEY_LEDS) return false;
    const uint16_t at = dpad ? KEY_LEDS + index : index;
    if (!bit(live.led_set[layer], at)) return false;
    *h = live.leds[layer][at][0];
    *s = live.leds[layer][at][1];
    return true;
}

bool layers_overlay_anims(const led_anim_t **table) {
    if (!live_has_cells() || !live.has_anims) return false;
    *table = live.anim_table;
    return true;
}

uint8_t layers_overlay_anim(uint8_t layer, bool dpad, uint16_t index) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || (dpad ? index >= DPAD_LEDS : index >= KEY_LEDS)) return LED_ANIM_NONE;
    const uint8_t cell = live.anims[layer][dpad ? KEY_LEDS + index : index];
    return cell ? cell - 1 : LED_ANIM_NONE;
}

uint8_t layers_overlay_encoder_anim(uint8_t layer, uint8_t encoder, uint8_t *turn) {
    *turn = 0;
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || encoder >= NUM_ENCODERS) return LED_ANIM_NONE;
    *turn              = live.encoder_turns[layer][encoder];
    const uint8_t cell = live.anims[layer][KEY_LEDS + DPAD_LEDS + encoder];
    return cell ? cell - 1 : LED_ANIM_NONE;
}

uint8_t layers_overlay_layer_anim(uint8_t layer, uint8_t *targets) {
    *targets = 0;
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live.layer_anims[layer][0]) return LED_ANIM_NONE;
    *targets = live.layer_anims[layer][1];
    return live.layer_anims[layer][0] - 1;
}

bool layers_overlay_encoder_colour(uint8_t layer, uint8_t encoder, uint8_t which, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return false;
    if (encoder >= NUM_ENCODERS || which >= ENCODER_LEDS) return false;
    if (!(live.encoder_led_set[layer] & (1UL << (encoder * ENCODER_LEDS + which)))) return false;
    *h = live.encoder_leds[layer][encoder][which][0];
    *s = live.encoder_leds[layer][encoder][which][1];
    return true;
}

bool layers_overlay_panel_colour(uint8_t layer, uint8_t half, uint8_t part, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return false;
    if (half > 1 || part >= PANEL_PARTS) return false;
    const uint8_t at = half * PANEL_PARTS + part;
    if (!(live.panel_led_set[layer] & (1U << at))) return false;
    *h = live.panel_leds[layer][at][0];
    *s = live.panel_leds[layer][at][1];
    return true;
}

bool layers_overlay_layer_colour(uint8_t layer, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return false;
    if (!(live.layer_colour_set & (1U << layer))) return false;
    *h = live.layer_colour[layer][0];
    *s = live.layer_colour[layer][1];
    return true;
}

bool layers_overlay_trackball(uint8_t layer, uint8_t field, uint16_t *value) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || field >= TB_FIELDS || !live_has_cells()) return false;
    if (!(live.trackball_set[layer] & (1U << field))) return false;
    *value = live.trackball[layer][field];
    return true;
}

bool layers_overlay_layer_haptic(uint8_t layer, uint8_t field, uint8_t *value) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || field >= HAPTIC_LAYER_FIELDS || !live_has_cells()) return false;
    if (!(live.layer_haptic_set[layer] & (1U << field))) return false;
    *value = live.layer_haptic[layer][field];
    return true;
}

bool layers_overlay_key_haptic(uint8_t layer, keypos_t key, uint8_t field, uint8_t *value) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || field >= HAPTIC_CELL_FIELDS || !live_has_cells()) return false;
    if (key.row < MATRIX_ROWS && key.col < MATRIX_COLS) {
        const uint16_t slot = key.row * MATRIX_COLS + key.col;
        if (!bit(live.key_haptic_set[layer], slot * HAPTIC_CELL_FIELDS + field)) return false;
        *value = live.key_haptic[layer][slot][field];
        return true;
    }
    return false;
}

bool layers_overlay_encoder_haptic(uint8_t layer, uint8_t encoder, uint8_t direction, uint8_t *value) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || encoder >= NUM_ENCODERS || direction >= NUM_DIRECTIONS || !live_has_cells()) return false;
    if (!(live.encoder_haptic_set[layer] & (1UL << (encoder * NUM_DIRECTIONS + direction)))) return false;
    *value = live.encoder_haptic[layer][encoder][direction];
    return true;
}

const char *layers_overlay_layer_label(uint8_t layer) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_has_cells()) return NULL;
    if (!(live.label_set & (1U << layer)) || live.label[layer][0] == '\0') return NULL;
    return live.label[layer];
}

const uint8_t *layers_overlay_keycodes(keycode_section_t *section) {
    if (!live_in_use || !live.has_keycodes) return NULL;
    *section = live.keycodes_info;
    return live.keycodes;
}

uint16_t layers_overlay_generation(void) {
    return live_generation;
}

// ---- the host's requests

void layers_overlay_receive(const uint8_t *data) {
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _LAYERS;
    out[3]          = data[3];
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    switch (data[3]) {
        case LAYERS_INFO:
            out[6]  = FORMAT_VERSION;
            out[7]  = pending_ready && pending_status == LAYERS_OVERLAY_APPLIED && !safe_start ? LAYERS_OVERLAY_PENDING : live_status;
            out[8]  = layout_id >> 24;
            out[9]  = layout_id >> 16;
            out[10] = layout_id >> 8;
            out[11] = layout_id;
            out[12] = keymap_layer_count();
            out[13] = live.entries >> 8;
            out[14] = live.entries;
            out[15] = batch_count; // live edits held (5.21.0)
            out[16] = batch_count ? batches[batch_count - 1].number : 0;
            {
                const uint32_t crc = live_in_use ? live.from_crc : 0; // the layers.json the file in use was built from
                out[17]            = crc >> 24;
                out[18]            = crc >> 16;
                out[19]            = crc >> 8;
                out[20]            = crc;
            }
            break;
        case LAYERS_LIVE_BEGIN:
            out[6] = live_begin(data);
            out[7] = data[6];
            break;
        case LAYERS_LIVE_ENTRIES:
            live_entries_in(data);
            return; // no reply
        case LAYERS_LIVE_COMMIT:
            out[6] = live_commit_in(data);
            out[7] = data[6];
            break;
        case LAYERS_NAME: {
            const uint8_t index = data[6];
            out[6]              = index;
            out[7]              = keymap_layer_count();
            if (index < keymap_layer_count()) {
                out[8] = index == _APP; // a host layer: the overlay can't set it
                memcpy(&out[NAME_OFFSET], layer_name(index), MIN(strlen(layer_name(index)), sizeof(out) - NAME_OFFSET));
            }
            break;
        }
        default:
            return;
    }
    raw_hid_send(out, sizeof(out));
}
