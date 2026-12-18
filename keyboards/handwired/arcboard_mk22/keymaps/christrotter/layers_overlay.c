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
#include "keymap_introspection.h"
#include "hid_functionality.h"
#include "rgb_ledmaps.h"
#include "littlefs/lfs.h"
#include "littlefs/lfs_util.h"
#include "storage_files.h"
#include "layers_overlay.h"
#include "encoder_leds.h"
#include "layers_seed.h"

#define OVERLAY_PATH "/host/layers.bin"
#define FORMAT_VERSION 1 // the format the layout id and LAYERS_INFO name; files of FORMAT_FROM_LAYERS are read too
#define HEADER_SIZE 16
// format 2 (5.18.0, layers-on-keyboard.md): format 1's header, then the crc-32 of the /host/layers.json the file was
// built from. used only while layers.json is still that file, so a layers.bin can't outlive the layers it was made from
#define FORMAT_FROM_LAYERS 2
#define FROM_LAYERS_HEADER_SIZE 20
#define ENTRY_SIZE 6
static const uint8_t magic[4] = {'A', 'L', 'A', 'Y'};
// 5: 5.17.0. 6, 7 (5.20.0): a layer's colour (index 0, then h and s) and its label (index n: characters 2n and 2n + 1,
// 0 past the end), which _APP takes too: the app profile's own label and colour still come first
enum { KIND_KEY = 1, KIND_LED = 2, KIND_DPAD = 3, KIND_ENCODER = 4, KIND_ENCODER_LED = 5, KIND_LAYER_COLOUR = 6, KIND_LAYER_LABEL = 7 };
#define LABEL_LEN 8 // the screens' layer cell, as an app profile's label

// requests (data[3]) of the host's _LAYERS packets
enum { LAYERS_INFO = 0x01, LAYERS_NAME = 0x02 };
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
    uint8_t  layer_colour[LAYERS_OVERLAY_MAX_LAYERS][2]; // h, s
    char     label[LAYERS_OVERLAY_MAX_LAYERS][LABEL_LEN + 1];
    uint8_t  layer_colour_set; // a bit per layer
    uint8_t  label_set;
    uint16_t entries;
} overlay_t;
_Static_assert(LAYERS_OVERLAY_MAX_LAYERS <= 8, "layer_colour_set and label_set are a byte each");
_Static_assert(NUM_ENCODERS * NUM_DIRECTIONS <= 32, "encoder_set is one word per layer");
_Static_assert(NUM_ENCODERS * ENCODER_LEDS <= 32, "encoder_led_set is one word per layer");

static overlay_t live;                      // main loop
static layers_overlay_status_t live_status; // main loop
// main loop: lookups read `live`. true once a file is applied; kept while the file goes stale (STALE): the copy to the
// other half, and the host's own writes, bring layers.json and layers.bin one after the other, and between the two the
// old file is closer to both than the compiled layers are (issue 42). anything else (no file, damaged, other firmware,
// refused, safe start) drops back to the compiled layers
static bool      live_in_use;
static uint16_t  live_generation;           // main loop: counts the swaps, so the screens redraw a new label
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
    return fnv(h, anchors, sizeof(anchors));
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

// one entry into `pending`; false if this firmware has no such cell
static bool take_entry(const uint8_t *e) {
    const uint8_t layer = e[0], kind = e[1], index = e[2], sub = e[3];
    const uint16_t value = get16(&e[4]);
    if (layer >= layer_count()) return false;
    if (layer == _APP && kind != KIND_LAYER_COLOUR && kind != KIND_LAYER_LABEL) return false; // the host fills its keys
    switch (kind) {
        case KIND_KEY: {
            if (index >= LAYOUT_KEYS) return false;
            for (uint16_t slot = 0; slot < SLOTS; slot++) {
                if (layout_arg[slot / MATRIX_COLS][slot % MATRIX_COLS] == index + 1) {
                    pending.keys[layer][slot] = value;
                    set_bit(pending.key_set[layer], slot);
                    return true;
                }
            }
            return false;
        }
        case KIND_LED:
            if (index >= KEY_LEDS) return false;
            for (uint8_t chain = 0; chain < KEY_LEDS; chain++) {
                if (ledmap_arg[chain] == index) {
                    pending.leds[layer][chain][0] = e[4];
                    pending.leds[layer][chain][1] = e[5];
                    set_bit(pending.led_set[layer], chain);
                    return true;
                }
            }
            return false;
        case KIND_DPAD:
            if (index >= DPAD_LEDS) return false;
            pending.leds[layer][KEY_LEDS + index][0] = e[4];
            pending.leds[layer][KEY_LEDS + index][1] = e[5];
            set_bit(pending.led_set[layer], KEY_LEDS + index);
            return true;
        case KIND_ENCODER:
            if (index >= NUM_ENCODERS || sub >= NUM_DIRECTIONS) return false;
            pending.encoders[layer][index][sub] = value;
            pending.encoder_set[layer] |= 1UL << (index * NUM_DIRECTIONS + sub);
            return true;
        case KIND_ENCODER_LED:
            if (index >= NUM_ENCODERS || sub >= ENCODER_LEDS) return false;
            pending.encoder_leds[layer][index][sub][0] = e[4];
            pending.encoder_leds[layer][index][sub][1] = e[5];
            pending.encoder_led_set[layer] |= 1UL << (index * ENCODER_LEDS + sub);
            return true;
        case KIND_LAYER_COLOUR:
            if (index != 0 || sub != 0) return false;
            pending.layer_colour[layer][0] = e[4];
            pending.layer_colour[layer][1] = e[5];
            pending.layer_colour_set |= 1U << layer;
            return true;
        case KIND_LAYER_LABEL:
            if (index >= LABEL_LEN / 2 || sub != 0) return false;
            for (uint8_t i = 0; i < 2; i++) {
                const uint8_t c = e[4 + i];
                if (c != 0 && (c < 32 || c > 126)) return false; // the screens' font has printable ascii only
                pending.label[layer][index * 2 + i] = (char)c;
            }
            pending.label_set |= 1U << layer;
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
    uint8_t                 header[FROM_LAYERS_HEADER_SIZE];
    const lfs_soff_t        size = lfs_file_size(fs, &file);
    if (lfs_file_read(fs, &file, header, HEADER_SIZE) == HEADER_SIZE && memcmp(header, magic, sizeof(magic)) == 0 &&
        (header[4] == FORMAT_VERSION || header[4] == FORMAT_FROM_LAYERS)) {
        const uint16_t count       = get16(&header[6]);
        const bool     from_layers = header[4] == FORMAT_FROM_LAYERS;
        const uint8_t  header_size = from_layers ? FROM_LAYERS_HEADER_SIZE : HEADER_SIZE;
        uint32_t       layers_crc;
        if (from_layers && lfs_file_read(fs, &file, &header[HEADER_SIZE], FROM_LAYERS_HEADER_SIZE - HEADER_SIZE) != FROM_LAYERS_HEADER_SIZE - HEADER_SIZE) {
            status = LAYERS_OVERLAY_DAMAGED;
        } else if (get32(&header[8]) != layout_id) {
            status = LAYERS_OVERLAY_OTHER_FIRMWARE;
        } else if (from_layers && (!storage_files_crc(fs, LAYERS_SEED_LAYERS_FILE, &layers_crc) || layers_crc != get32(&header[HEADER_SIZE]))) {
            status = LAYERS_OVERLAY_STALE;
        } else if (size == header_size + (lfs_soff_t)count * ENTRY_SIZE) {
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
                for (uint16_t i = 0; good && i < n; i++) good = take_entry(&chunk[i * ENTRY_SIZE]);
                done += n;
            }
            if (good && (crc ^ 0xFFFFFFFF) == get32(&header[12])) {
                pending.entries = count;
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

static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) return true;
    }
    return false;
}

void layers_overlay_task(void) {
    if (!pending_ready) return;
    if (is_keyboard_master() && any_key_down()) return; // the old one stays in use meanwhile
    if (!chMtxTryLock(&lock)) return; // the file thread is loading a newer one
    layers_overlay_status_t status = pending_status;
    if (status == LAYERS_OVERLAY_APPLIED && safe_start) status = LAYERS_OVERLAY_SAFE_START;
    if (status == LAYERS_OVERLAY_APPLIED) {
        memcpy(&live, &pending, sizeof(live));
        live_in_use = true;
        live_generation++;
    } else if (status != LAYERS_OVERLAY_STALE || !live_in_use) {
        memset(&live, 0, sizeof(live));
        live_in_use = false;
        live_generation++;
    } // stale with a file in use: keep it until its matching layers.json or layers.bin arrives
    live_status   = status;
    pending_ready = false;
    chMtxUnlock(&lock);
    if (is_keyboard_master()) send_wled_layer(layer_state); // same layer, maybe a new colour
}

bool layers_overlay_keycode(uint8_t layer, keypos_t key, uint16_t *keycode) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_in_use) return false;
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
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_in_use) return false;
    if (dpad ? index >= DPAD_LEDS : index >= KEY_LEDS) return false;
    const uint16_t at = dpad ? KEY_LEDS + index : index;
    if (!bit(live.led_set[layer], at)) return false;
    *h = live.leds[layer][at][0];
    *s = live.leds[layer][at][1];
    return true;
}

bool layers_overlay_encoder_colour(uint8_t layer, uint8_t encoder, uint8_t which, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_in_use) return false;
    if (encoder >= NUM_ENCODERS || which >= ENCODER_LEDS) return false;
    if (!(live.encoder_led_set[layer] & (1UL << (encoder * ENCODER_LEDS + which)))) return false;
    *h = live.encoder_leds[layer][encoder][which][0];
    *s = live.encoder_leds[layer][encoder][which][1];
    return true;
}

bool layers_overlay_layer_colour(uint8_t layer, uint8_t *h, uint8_t *s) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_in_use) return false;
    if (!(live.layer_colour_set & (1U << layer))) return false;
    *h = live.layer_colour[layer][0];
    *s = live.layer_colour[layer][1];
    return true;
}

const char *layers_overlay_layer_label(uint8_t layer) {
    if (layer >= LAYERS_OVERLAY_MAX_LAYERS || !live_in_use) return NULL;
    if (!(live.label_set & (1U << layer)) || live.label[layer][0] == '\0') return NULL;
    return live.label[layer];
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
