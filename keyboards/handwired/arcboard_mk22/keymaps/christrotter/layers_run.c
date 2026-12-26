// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layers in use (layer-files.md). `live` is what every lookup reads, from the main loop only, so they take no lock.
// two things change it, each only once every key is up, so a held key can't come back up as a different keycode:
// - the files: the file thread reads them all into `next` when setup changes, and the main loop swaps them in
// - the computer: a layer sent with LAYERS_SET is put together in a slot
// the half without usb takes what shows from the other half (layers_split.c), and reads no layer files

#include QMK_KEYBOARD_H
#include <string.h>
#include <ch.h>
#include "arcboard_mk22.h"
#include "keymap.h"
#include "raw_hid.h"
#include "transactions.h"
#include "keymap_introspection.h"
#include "hid_functionality.h"
#include "littlefs/lfs.h"
#include "storage_files.h"
#include "layers_run.h"
#include "layers_split.h"
#include "rgb_ledmaps.h"
#include "encoder_leds.h"
#include "led_anims.h"
#include "pointing_layers.h"
#include "haptic_layers.h"
#include "custom_keycodes.h"
#include "layer_files.inc"

#define SETUP_FILE "setup"
#define KEYCODES_FILE "keycodes"
#define RESET_FILE "reset"
#define FACTORY_FILE "layers-factory.json"
#define NAMES_FILE "layer-names.json"

#define LAYERS_FORMAT 2 // what LAYERS_INFO says: 1 was the layers overlay's (before 6.0.0)
#ifndef LAYERS_SETUP_FILES
#    define LAYERS_SETUP_FILES 64 // files that setup can have
#endif
#ifndef LAYERS_SLOTS
#    define LAYERS_SLOTS 3 // layers the computer can have on their way at once
#endif
#ifndef LAYERS_SPLIT_CHECK_PASSES
#    define LAYERS_SPLIT_CHECK_PASSES 4 // main loop passes (~1 ms) between looks at the clock for the other half's messages
#endif
#define KEYCODES_MAX                                                                                                                  \
    (KEYCODE_SECTION_HEADER + CUSTOM_KEYCODES_MAX_BEHAVIOURS * KEYCODE_SECTION_ENTRY + CUSTOM_KEYCODES_MAX_OVERRIDES * KEYCODE_SECTION_OVERRIDE + 2 + \
     CUSTOM_KEYCODES_MAX_POOL)

// requests (data[3]) of the _LAYERS packets, and a SET's or DONE's results
enum { LAYERS_INFO = 0x01, LAYERS_NAME = 0x02, LAYERS_KEYCODE = 0x06, LAYERS_STATE = 0x07, LAYERS_SET = 0x08, LAYERS_CELLS = 0x09, LAYERS_DONE = 0x0A };
enum { SET_IN_USE, SET_WAITING, SET_INCOMPLETE, SET_UNKNOWN_CELL, SET_REFUSED, SET_OTHER_FIRMWARE, SET_BUSY };
enum { FROM_TEMPLATE, FROM_FILE, FROM_COMPUTER };
#define CELLS_PER_PACKET 4
#define NAME_OFFSET 10

// layer_store.h's numbers are this board's and qmk's
_Static_assert(LAYER_KEY_LEDS == RGB_LEDMAP_PER_HALF * 2 && LAYER_DPAD_LEDS == RGB_DPAD_COUNT * 2, "layer_store.h's leds");
_Static_assert(LAYER_ENCODERS == NUM_ENCODERS && NUM_DIRECTIONS == 2 && LAYER_PANEL_LEDS == 2 * PANEL_PARTS, "layer_store.h's encoders and panel");
_Static_assert(LAYER_KEY_UNSET == KC_TRNS, "layer_store.h's unset key");
_Static_assert(LAYER_HAPTIC_FIELDS == HAPTIC_LAYER_FIELDS && LAYER_HAPTIC_WHEN == HAPTIC_LAYER_WHEN && LAYER_HAPTIC_EFFECTS == DRV2605L_EFFECT_COUNT, "layer_store.h's haptics");
_Static_assert(_MGMT < LAYERS_SPLIT_MAX, "more layers than LAYERS_SPLIT_MAX");
_Static_assert(sizeof(layers_split_message_t) <= RPC_M2S_BUFFER_SIZE && sizeof(layers_split_reply_t) <= RPC_S2M_BUFFER_SIZE, "a layer's message doesn't fit the split rpc buffers");

// each matrix position's place in LAYOUT (+ 1; 0 is no key), and each chain led's in LEDMAP
static const uint8_t layout_arg[MATRIX_ROWS][MATRIX_COLS] = LAYOUT(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74);
static const uint8_t ledmap_arg[LAYER_KEY_LEDS] = LEDMAP(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57);

// layers.c (generated from the template), read once, by from_template
extern const char *const     layer_enum_names[];
extern const char *const     layer_labels[];
extern const hsv_t           layer_colours[];
extern const uint8_t         layer_label_count;
extern const led_anim_t      led_anim_table[LED_ANIMS_MAX];
extern const uint8_t         led_anim_count;
extern const key_animmap     key_animmaps[];
extern const dpad_animmap    dpad_animmaps[];
extern const encoder_animmap encoder_animmaps[];
extern const layer_anim_t    layer_anims[];

static layer_t         live[LAYERS_SPLIT_MAX]; // main loop
static uint8_t         live_from[LAYERS_SPLIT_MAX];
static layers_status_t live_status;
static uint32_t        live_setup; // the crc-32 of the setup in use, 0 for none
static uint16_t        generation;
static uint32_t        layout_id; // set at post_init, only read after
static bool            master, safe_start;

typedef struct {
    bool              has;
    keycode_section_t info;
    uint8_t           data[KEYCODES_MAX];
} keycodes_t;
static keycodes_t live_keycodes;

// the files as the file thread last read them, under `lock`
static layer_t         next[LAYERS_SPLIT_MAX];
static uint8_t         next_from[LAYERS_SPLIT_MAX];
static keycodes_t      next_keycodes;
static layers_status_t next_status;
static uint32_t        next_setup;
static volatile bool   next_ready;
static MUTEX_DECL(lock);

typedef struct {
    enum { SLOT_FREE, SLOT_FILLING, SLOT_WAITING } state;
    uint8_t  number, layer;
    bool     unknown; // a cell that this firmware hasn't got
    uint32_t sum;
    uint32_t at; // when it was last heard of, so one that was given up goes first
    layer_t  cells;
} slot_t;
static slot_t slots[LAYERS_SLOTS];

static uint8_t layer_count(void) {
    return MIN(keymap_layer_count(), LAYERS_SPLIT_MAX);
}

static const char *layer_name(uint8_t layer) {
    return layer_enum_names[layer] ? layer_enum_names[layer] : "";
}

uint8_t layer_key_place(keypos_t key) {
    return key.row < MATRIX_ROWS && key.col < MATRIX_COLS ? layout_arg[key.row][key.col] - 1 : 255; // 0 - 1 is 255
}

uint8_t layer_led_place(uint16_t chain) {
    return ledmap_arg[chain];
}

// ---- the template

// an animation of the template's table, which its layers share, as an entry of the layer's own
static uint8_t template_anim(layer_t *layer, uint8_t entry) {
    if (entry >= led_anim_count || !led_anim_valid(&led_anim_table[entry])) return LED_ANIM_NONE;
    layer->anims[entry] = led_anim_table[entry];
    return entry;
}

static void from_template(uint8_t n, layer_t *l) {
    layer_empty(l);
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            const uint8_t place = layer_key_place((keypos_t){.row = row, .col = col});
            if (place == 255) continue;
            l->keys[place] = keycode_at_keymap_location(n, row, col);
            for (uint8_t f = 0; f < HAPTIC_CELL_FIELDS; f++) l->key_haptics[place][f] = key_haptics[n][f][row][col] - 1; // 0, unset, to 255
        }
    }
    for (uint8_t i = 0; i < LAYER_KEY_LEDS; i++) {
        memcpy(l->leds[ledmap_arg[i]], ledmaps[n][i], 2);
        l->led_anims[ledmap_arg[i]] = template_anim(l, key_animmaps[n][i]);
    }
    for (uint8_t i = 0; i < LAYER_DPAD_LEDS; i++) {
        memcpy(l->dpad_leds[i], dpadmaps[n][i], 2);
        l->dpad_anims[i] = template_anim(l, dpad_animmaps[n][i]);
    }
    for (uint8_t i = 0; i < LAYER_ENCODERS; i++) {
        for (uint8_t turn = 0; turn < 2; turn++) {
            l->encoders[i][turn]        = keycode_at_encodermap_location(n, i, turn == 1);
            l->encoder_haptics[i][turn] = encoder_haptics[n][i][turn] - 1;
        }
        for (uint8_t which = 0; which < ENCODER_LEDS; which++) memcpy(l->encoder_leds[i][which], encoder_ledmaps[n][i][which], 2);
        l->encoder_anims[i] = template_anim(l, encoder_animmaps[n].anims[i]);
        l->encoder_turns[i] = encoder_animmaps[n].turns[i];
    }
    for (uint8_t i = 0; i < LAYER_PANEL_LEDS; i++) memcpy(l->panel_leds[i], panelmaps[n][i / PANEL_PARTS][i % PANEL_PARTS], 2);
    l->layer_anim = template_anim(l, layer_anims[n].entry);
    if (l->layer_anim != LED_ANIM_NONE) l->layer_anim_targets = layer_anims[n].targets;
    memcpy(l->trackball, layer_trackballs[n].field, sizeof(l->trackball));
    for (uint8_t i = 0; i < LAYER_HAPTIC_FIELDS; i++) l->haptics[i] = layer_haptics[n][i] - 1;
    if (n == _APP) return; // no app is in front: its label and colour are layer_label's and layer_colour's
    l->colour[0] = layer_colours[n].h;
    l->colour[1] = layer_colours[n].s;
    strncpy(l->label, layer_labels[n], LAYER_LABEL_LEN);
}

// ---- the firmware's numbering, which a file must have been made for

static uint32_t fnv(uint32_t h, const void *data, size_t len) {
    const uint8_t *p = data;
    for (size_t i = 0; i < len; i++) h = (h ^ p[i]) * 16777619UL;
    return h;
}
static uint32_t fnv16(uint32_t h, uint16_t v) {
    return fnv(h, &v, sizeof(v));
}

// the keymap's custom keycodes by name, in enum order from SAFE_RANGE (keymap.h's CUSTOM_KEYCODE_LIST)
#define CUSTOM_KEYCODE_NAME(name) #name,
static const char *const custom_names[] = {CUSTOM_KEYCODE_LIST(CUSTOM_KEYCODE_NAME)};
#undef CUSTOM_KEYCODE_NAME
_Static_assert(ARRAY_SIZE(custom_names) == CUSTOM_KEYCODE_END - SAFE_RANGE, "custom keycode names don't match the enum");

// the keyboard's own (arcboard_mk22.h), told to the computer after the keymap's
typedef struct {
    uint16_t    keycode;
    const char *name;
} board_keycode_t;
static const board_keycode_t board_keycodes[] = {
#ifdef POINTING_DEVICE_ENABLE
    {DRG_TOG, "DRG_TOG"},
#endif
};
#define KEYCODE_NAMES (ARRAY_SIZE(custom_names) + ARRAY_SIZE(board_keycodes))

// changes when anything that a file's numbers depend on does: the layout's shape, the layers and their order, the
// keymap's custom keycodes, or qmk's keycode ranges. not on every build, so a reflash that changes none of them keeps
// the files without the computer
static uint32_t compute_layout_id(void) {
    uint32_t h = 2166136261UL;
    h          = fnv16(h, LAYERS_FORMAT);
    h          = fnv16(h, LAYER_KEYS);
    h          = fnv16(h, NUM_ENCODERS);
    h          = fnv16(h, LAYER_KEY_LEDS);
    h          = fnv16(h, LAYER_DPAD_LEDS);
    h          = fnv16(h, keymap_layer_count());
    for (uint8_t l = 0; l < keymap_layer_count(); l++) h = fnv(h, layer_name(l), strlen(layer_name(l)) + 1);
    h = fnv16(h, SAFE_RANGE);
    for (uint8_t i = 0; i < ARRAY_SIZE(custom_names); i++) h = fnv(h, custom_names[i], strlen(custom_names[i]) + 1);
    static const uint16_t anchors[] = {KC_A, KC_ENTER, QK_MODS, QK_MOD_TAP, QK_LAYER_TAP, QK_MOMENTARY, QK_TO, QK_TOGGLE_LAYER, QK_ONE_SHOT_LAYER, QK_LAYER_TAP_TOGGLE, QK_LAYER_MOD, QK_BOOT, QK_KB_0, QK_USER_0};
    h = fnv(h, anchors, sizeof(anchors));
    // the keycode section's limits: firmware with smaller ones takes a bigger file for other firmware's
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

static bool has_way_out(const layer_t *layer) {
    for (uint8_t i = 0; i < LAYER_KEYS; i++) {
        if (reaches_mgmt(layer->keys[i])) return true;
    }
    return false;
}

// some key is QK_BOOT or a way to _MGMT with this layer as it would be and the others as they are. _APP doesn't count:
// the computer fills it, and may not be running
static bool leaves_way_out(uint8_t changed, const layer_t *layer) {
    if (changed == _APP) return true;
    for (uint8_t l = 0; l < layer_count(); l++) {
        if (l != _APP && has_way_out(l == changed ? layer : &live[l])) return true;
    }
    return false;
}

// ---- the files (file thread)

static uint8_t                file_buffer[STORAGE_FS_CACHE_SIZE];
static struct lfs_file_config file_config = {.buffer = file_buffer};
typedef struct {
    lfs_t     *fs;
    lfs_file_t file;
} reading_t;
static reading_t reading;

static bool read_on(void *context, void *into, uint16_t size) {
    reading_t *r = context;
    return lfs_file_read(r->fs, &r->file, into, size) == size;
}

// opens the version of a file that setup has (crc), or the newest (crc NULL), and reads its header
static bool open_file(lfs_t *fs, const char *name, const uint32_t *crc, uint8_t kind, layer_file_t *head) {
    char    path[STORAGE_FILES_PATH_MAX];
    uint8_t header[LAYER_FILE_HEADER];
    if (!storage_files_find(fs, name, crc, path)) return false;
    reading.fs = fs;
    if (lfs_file_opencfg(fs, &reading.file, path, LFS_O_RDONLY, &file_config) != LFS_ERR_OK) return false;
    if (read_on(&reading, header, sizeof(header)) && layer_file_header(header, kind, head)) return true;
    lfs_file_close(fs, &reading.file);
    return false;
}

static bool read_keycodes(lfs_t *fs, uint32_t crc, bool *other_firmware) {
    layer_file_t head;
    if (!open_file(fs, KEYCODES_FILE, &crc, LAYER_FILE_KEYCODES, &head)) return false;
    *other_firmware = head.layout != layout_id;
    next_keycodes.has = !*other_firmware && head.size <= KEYCODES_MAX && read_on(&reading, next_keycodes.data, head.size) &&
                        layer_crc(0, next_keycodes.data, head.size) == head.crc &&
                        keycode_section_check(next_keycodes.data, head.size, CUSTOM_KEYCODES_MAX_BEHAVIOURS, CUSTOM_KEYCODES_MAX_OVERRIDES,
                                              CUSTOM_KEYCODES_MAX_POOL, custom_keycodes_factory(), &next_keycodes.info);
    lfs_file_close(fs, &reading.file);
    return next_keycodes.has;
}

static bool read_layer(lfs_t *fs, uint8_t layer, const char *name, uint32_t crc, bool *other_firmware) {
    layer_file_t head;
    if (!open_file(fs, name, &crc, LAYER_FILE_LAYER, &head)) return false;
    *other_firmware = head.layout != layout_id;
    const bool good = !*other_firmware && layer_file_cells(&head, layer, read_on, &reading, &next[layer]);
    lfs_file_close(fs, &reading.file);
    return good;
}

// a template layer beside a keycodes file: its text, macros and tap / holds have other numbers there, so they do nothing
static void no_custom_keycodes(layer_t *layer) {
    for (uint8_t i = 0; i < LAYER_KEYS; i++) {
        if (layer->keys[i] >= CUSTOM_BASE && layer->keys[i] < CUSTOM_BASE + CUSTOM_KEYCODES_MAX_BEHAVIOURS) layer->keys[i] = KC_NO;
    }
    for (uint8_t i = 0; i < LAYER_ENCODERS * 2; i++) {
        uint16_t *turn = &layer->encoders[i / 2][i % 2];
        if (*turn >= CUSTOM_BASE && *turn < CUSTOM_BASE + CUSTOM_KEYCODES_MAX_BEHAVIOURS) *turn = KC_NO;
    }
}

// every layer of the keyboard's own into `next`, the template's where setup has none. _APP is the computer's to fill
static layers_status_t read_files(lfs_t *fs) {
    static uint8_t setup[LAYERS_SETUP_FILES * LAYER_SETUP_ENTRY];
    layer_file_t   head;
    uint32_t       crc;
    next_keycodes.has = false;
    next_setup        = 0;
    for (uint8_t l = 0; l < layer_count(); l++) {
        from_template(l, &next[l]);
        next_from[l] = FROM_TEMPLATE;
    }
    if (!storage_files_crc(fs, SETUP_FILE, &next_setup)) return LAYERS_NO_FILES;
    if (!open_file(fs, SETUP_FILE, NULL, LAYER_FILE_SETUP, &head)) return LAYERS_DAMAGED;
    const bool good = head.size <= sizeof(setup) && read_on(&reading, setup, head.size) && layer_crc(0, setup, head.size) == head.crc;
    lfs_file_close(fs, &reading.file);
    if (!good) return LAYERS_DAMAGED;

    layers_status_t status = LAYERS_IN_USE;
    bool            other  = false;
    // before the keycodes, as the template's keys go by the factory's numbers for them
    if (storage_files_crc(fs, RESET_FILE, &crc)) return LAYERS_WERE_RESET;
    // the layers' custom keycodes are numbers in this file: without it they'd be other ones
    if (layer_setup_find(setup, head.size, KEYCODES_FILE, &crc) && !read_keycodes(fs, crc, &other)) return other ? LAYERS_OTHER_FIRMWARE : LAYERS_DAMAGED;
    for (uint8_t l = 0; l < layer_count(); l++) {
        char name[LAYER_FILE_NAME];
        layer_file_name(layer_name(l), name);
        if (l == _APP || !layer_setup_find(setup, head.size, name, &crc)) continue;
        if (read_layer(fs, l, name, crc, &other)) {
            next_from[l] = FROM_FILE;
        } else {
            from_template(l, &next[l]);
            if (next_keycodes.has) no_custom_keycodes(&next[l]);
            status = other ? LAYERS_OTHER_FIRMWARE : LAYERS_DAMAGED;
        }
    }
    return status;
}

static void put_if_differs(lfs_t *fs, const char *name, const char *data, uint32_t len) {
    uint32_t have;
    if (storage_files_crc(fs, name, &have) && have == layer_crc(0, data, len)) return;
    storage_files_put(fs, name, data, len);
}

// storage_replicate.c: files about this half's firmware, which always go from the half with usb
bool storage_file_from_usb_half_user(const char *name) {
    return strcmp(name, FACTORY_FILE) == 0 || strcmp(name, NAMES_FILE) == 0;
}

// storage_replicate.c: the last file to copy, as it's what puts the others in use
bool storage_file_last_user(const char *name) {
    return strcmp(name, SETUP_FILE) == 0;
}

// storage_files.c, on the file thread: a host file changed, or (name NULL) the file system was just mounted
void storage_file_changed_user(lfs_t *fs, const char *name) {
    if (!master) return;
    if (!name) {
        put_if_differs(fs, FACTORY_FILE, layers_factory_json, LAYERS_FACTORY_JSON_LEN);
        put_if_differs(fs, NAMES_FILE, layer_names_json, LAYER_NAMES_JSON_LEN);
    } else if (strcmp(name, SETUP_FILE) != 0 && strcmp(name, RESET_FILE) != 0) {
        // the others count once setup has them, unless it's one that setup had and that was missing
        if (next_status != LAYERS_DAMAGED || (strncmp(name, "l-", 2) != 0 && strcmp(name, KEYCODES_FILE) != 0)) return;
    }
    chMtxLock(&lock);
    next_status = read_files(fs);
    next_ready  = true;
    chMtxUnlock(&lock);
}

static volatile bool reset_due;

// storage_files.c, each time the file thread wakes
void storage_files_idle_user(lfs_t *fs) {
    if (!reset_due) return;
    reset_due = false;
    storage_files_put(fs, RESET_FILE, "", 0);
}

void layers_run_reset(void) {
    reset_due = true;
}

// ---- putting layers in use (main loop)

static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) return true;
    }
    return false;
}

static bool put_in_use(uint8_t layer, const layer_t *from) {
    if (memcmp(&live[layer], from, sizeof(live[layer])) == 0) return false;
    memcpy(&live[layer], from, sizeof(live[layer]));
    layers_split_changed(layer);
    generation++;
    return true;
}

// after layers changed: what's worked out from them only when they do
static void changed(void) {
    // _APP is on while it has anything in it. wled follows a change of the layer state by itself
    const layer_state_t app_bit = (layer_state_t)1 << _APP;
    const bool          app     = layer_sum(&live[_APP], _APP, false) != 0;
    if (app != layer_state_is(_APP)) {
        layer_state_set(app ? layer_state | app_bit : layer_state & ~app_bit);
    } else {
        send_wled_layer(layer_state); // same layer, maybe a new colour
    }
#if defined(POINTING_DEVICE_ENABLE)
    pointing_layers_changed();
#endif
}

static bool take_files(void) {
    if (!next_ready || !chMtxTryLock(&lock)) return false; // the file thread is reading newer ones
    layers_status_t status = next_status;
    if (safe_start) {
        status = LAYERS_SAFE_START;
    } else {
        bool way_out = false;
        for (uint8_t l = 0; l < layer_count(); l++) way_out |= l != _APP && has_way_out(&next[l]);
        if (!way_out) status = LAYERS_REFUSED;
    }
    bool any = false;
    if (status != LAYERS_SAFE_START && status != LAYERS_REFUSED) {
        if (next_keycodes.has != live_keycodes.has ||
            (next_keycodes.has && (next_keycodes.info.size != live_keycodes.info.size || memcmp(next_keycodes.data, live_keycodes.data, next_keycodes.info.size)))) {
            memcpy(&live_keycodes, &next_keycodes, sizeof(live_keycodes));
            custom_keycodes_file_changed(); // a macro from the old file stops
        }
        for (uint8_t l = 0; l < layer_count(); l++) {
            if (l == _APP) continue;
            any |= put_in_use(l, &next[l]);
            live_from[l] = next_from[l];
        }
        live_setup = next_setup;
    }
    live_status = status;
    next_ready  = false;
    chMtxUnlock(&lock);
    return any;
}

static bool take_slot(slot_t *slot) {
    slot->state             = SLOT_FREE;
    live_from[slot->layer] = FROM_COMPUTER;
    return put_in_use(slot->layer, &slot->cells);
}

static void take_task(void) {
    bool waiting = next_ready;
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) waiting |= slots[i].state == SLOT_WAITING;
    if (!waiting || any_key_down()) return;
    bool any = take_files(); // first: a layer that the computer sent is at least as new
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_WAITING) any |= take_slot(&slots[i]);
    }
    if (any) changed();
}

// ---- the other half

static bool split_send(const layers_split_message_t *message, layers_split_reply_t *reply) {
    return transaction_rpc_exec(RPC_ID_USER_LAYERS, sizeof(*message), message, sizeof(*reply), reply);
}

static void split_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(layers_split_message_t) && out_len == sizeof(layers_split_reply_t)) layers_split_receive(in_data, out_data);
}

// ---- main loop

void layers_run_post_init(void) {
    layout_id = compute_layout_id();
    master    = is_keyboard_master();
    for (uint8_t l = 0; l < LAYERS_SPLIT_MAX; l++) {
        if (l < layer_count()) {
            from_template(l, &live[l]);
        } else {
            layer_empty(&live[l]);
        }
    }
    if (master) {
        // the matrix still holds bootmagic's scan from power-up (quantum_init); the key is the second thumb key on the
        // half with usb, beside bootmagic's first
        safe_start = matrix_is_on(is_keyboard_left() ? LAYERS_SAFE_ROW_LEFT : LAYERS_SAFE_ROW_RIGHT, LAYERS_SAFE_COL);
    }
    layers_split_init(live, layer_count());
    transaction_register_rpc(RPC_ID_USER_LAYERS, split_handler);
}

void layers_run_task(void) {
    if (!master) {
        if (layers_split_take(live) >= 0) generation++;
        return;
    }
    take_task();
    static uint8_t passes;
    if (++passes % LAYERS_SPLIT_CHECK_PASSES == 0) layers_split_task(timer_read32(), split_send);
}

const layer_t *layer_at(uint8_t layer) {
    return &live[MIN(layer, LAYERS_SPLIT_MAX - 1)]; // the last is empty while there are fewer layers than that
}
_Static_assert(_MGMT < LAYERS_SPLIT_MAX - 1, "layer_at needs an empty layer at the end");

const uint8_t *layer_led(uint8_t layer, bool dpad, uint16_t index) {
    return dpad ? layer_at(layer)->dpad_leds[index] : layer_at(layer)->leds[ledmap_arg[index]];
}

const char *layer_label(uint8_t layer) {
    const char *label = layer_at(layer)->label;
    return label[0] ? label : layer < layer_label_count ? layer_labels[layer] : "?";
}

uint16_t layers_generation(void) {
    return generation;
}

const uint8_t *layers_keycodes(keycode_section_t *section) {
    if (!live_keycodes.has) return NULL;
    *section = live_keycodes.info;
    return live_keycodes.data;
}

// every keycode qmk looks up. a custom tap / hold, wherever it came from, is the tap dance qmk runs it as
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) {
    uint16_t      keycode = KC_NO;
    const uint8_t place   = layer_key_place(key);
    if (place != 255) {
        keycode = layer_at(layer)->keys[place];
    } else if ((key.row == KEYLOC_ENCODER_CW || key.row == KEYLOC_ENCODER_CCW) && key.col < NUM_ENCODERS) {
        keycode = layer_at(layer)->encoders[key.col][key.row == KEYLOC_ENCODER_CW ? 1 : 0];
    }
    return custom_keycodes_translate(keycode);
}

// ---- the computer's requests

static uint16_t get16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}
static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)get16(p) << 16) | get16(&p[2]);
}
static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static slot_t *slot_of(uint8_t number) {
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state != SLOT_FREE && slots[i].number == number) return &slots[i];
    }
    return NULL;
}

// the slot for a new layer: one that already has this layer, which is now older; a free one; or the one that was given
// up the longest ago. NULL when every one is waiting for keys
static slot_t *slot_for(uint8_t number, uint8_t layer) {
    slot_t *best = slot_of(number);
    for (uint8_t i = 0; !best && i < LAYERS_SLOTS; i++) {
        if (slots[i].state != SLOT_FREE && slots[i].layer == layer) best = &slots[i];
    }
    for (uint8_t i = 0; !best && i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_FREE) best = &slots[i];
    }
    if (best) return best;
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_FILLING && (!best || timer_elapsed32(slots[i].at) > timer_elapsed32(best->at))) best = &slots[i];
    }
    return best;
}

static uint8_t set_begin(const uint8_t *data) {
    const uint8_t number = data[6], layer = data[7];
    if (get32(&data[12]) != layout_id || layer >= layer_count()) return SET_OTHER_FIRMWARE;
    if (safe_start) return SET_REFUSED;
    slot_t *slot = slot_for(number, layer);
    if (!slot) return SET_BUSY;
    slot->state   = SLOT_FILLING;
    slot->number  = number;
    slot->layer   = layer;
    slot->unknown = false;
    slot->sum     = get32(&data[8]);
    slot->at      = timer_read32();
    layer_empty(&slot->cells);
    return SET_IN_USE;
}

static void set_cells(const uint8_t *data) {
    slot_t *slot = slot_of(data[6]);
    if (!slot || slot->state != SLOT_FILLING) return;
    slot->at = timer_read32();
    for (uint8_t i = 0; i < MIN(data[7], CELLS_PER_PACKET); i++) {
        const uint8_t *cell = &data[8 + i * LAYER_CELL];
        if (cell[0] != slot->layer || !layer_take(&slot->cells, cell)) slot->unknown = true;
    }
}

static uint8_t set_done(const uint8_t *data) {
    slot_t *slot = slot_of(data[6]);
    if (!slot) return SET_INCOMPLETE;
    if (slot->state == SLOT_WAITING) return SET_WAITING; // asked again
    if (slot->unknown) {
        slot->state = SLOT_FREE;
        return SET_UNKNOWN_CELL;
    }
    if (layer_sum(&slot->cells, slot->layer, false) != slot->sum) return SET_INCOMPLETE; // the slot stays open for the rest
    if (!leaves_way_out(slot->layer, &slot->cells)) {
        slot->state = SLOT_FREE;
        return SET_REFUSED;
    }
    slot->state = SLOT_WAITING;
    take_task();
    return slot->state == SLOT_WAITING ? SET_WAITING : SET_IN_USE;
}

void layers_run_receive(const uint8_t *data) {
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _LAYERS;
    out[3]          = data[3];
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    switch (data[3]) {
        case LAYERS_INFO:
            out[6] = LAYERS_FORMAT;
            out[7] = next_ready && !safe_start ? LAYERS_WAITING : live_status;
            put32(&out[8], layout_id);
            out[12] = layer_count();
            put32(&out[13], live_setup);
            break;
        case LAYERS_NAME: // a name that fills the field has no NUL, as a keycode's
            out[6] = data[6];
            out[7] = layer_count();
            if (data[6] < layer_count()) {
                out[8] = data[6] == _APP;
                memcpy(&out[NAME_OFFSET], layer_name(data[6]), MIN(strlen(layer_name(data[6])), sizeof(out) - NAME_OFFSET));
            }
            break;
        case LAYERS_KEYCODE: { // the keymap's, then the keyboard's own
            const uint8_t index = data[6];
            out[6]              = index;
            out[7]              = KEYCODE_NAMES;
            if (index < KEYCODE_NAMES) {
                const bool     board   = index >= ARRAY_SIZE(custom_names);
                const uint16_t keycode = board ? board_keycodes[index - ARRAY_SIZE(custom_names)].keycode : SAFE_RANGE + index;
                const char    *name    = board ? board_keycodes[index - ARRAY_SIZE(custom_names)].name : custom_names[index];
                out[8]                 = keycode >> 8;
                out[9]                 = keycode & 0xFF;
                memcpy(&out[NAME_OFFSET], name, MIN(strlen(name), sizeof(out) - NAME_OFFSET));
            }
            break;
        }
        case LAYERS_STATE: {
            const uint8_t layer = data[6];
            out[6]              = layer;
            if (layer >= layer_count()) break;
            out[7] = live_from[layer];
            for (uint8_t i = 0; i < LAYERS_SLOTS; i++) out[8] |= slots[i].state == SLOT_WAITING && slots[i].layer == layer;
            put32(&out[9], layer_sum(&live[layer], layer, false));
            break;
        }
        case LAYERS_SET:
            out[6] = set_begin(data);
            out[7] = data[6];
            break;
        case LAYERS_CELLS:
            set_cells(data);
            return; // no reply
        case LAYERS_DONE:
            out[6] = set_done(data);
            out[7] = data[6];
            break;
        default:
            return;
    }
    raw_hid_send(out, sizeof(out));
}
