// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layers in use on the pedals (layers-on-pedals.md). `live` starts with what each layer has in the template that's
// compiled in (layers.c), then takes the ones kept in eeprom, then what the computer sends (LAYERS_SET), whole layers at
// a time and only while no pedal is down, so a held pedal can't come back up as another keycode. _APP is the app in
// front's: it's on while it has anything in it, and isn't kept.
//
// the foot with usb gives the other one every layer (the keyboard's layers_split.c), and each keeps them in its eeprom,
// so either can have the cable. what's kept (qmk's user datablock), big-endian:
//   0-1   'P' 'L'
//   2     KEPT_FORMAT
//   3     layers in this firmware
//   4-7   the layout id: cells for other numbering aren't used
//   8-11  crc-32 (zlib's) of the cells
//   12-13 the cells' size
//   14-15 0
//   16-   the cells of every layer but _APP, in order (layer_store.h)

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "transactions.h"
#include "eeconfig.h"
#include "keymap_introspection.h"
#include "hid_functionality.h"
#include "ident.h"
#include "keymap.h"
#include "pedal_layers.h"
// the keyboard's, built with pedal_parts.h (rules.mk)
#include "../../../arcboard_mk22/keymaps/christrotter/layers_slots.h"
#include "../../../arcboard_mk22/keymaps/christrotter/layers_split.h"

#define KEPT_FORMAT 3 // 1 and 2 were the layer block's (1.5.0 to 1.8.0)
#define KEPT_HEADER 16
#define KEPT_MAX EECONFIG_USER_DATA_SIZE
#define KEEP_PIECE 8 // bytes written per main loop pass; a flash write holds up everything
#ifndef PEDAL_LAYERS_KEEP_MS
#    define PEDAL_LAYERS_KEEP_MS 1000 // the layers are kept this long after the last change to them
#endif
#ifndef PEDAL_LAYERS_SPLIT_PASSES
#    define PEDAL_LAYERS_SPLIT_PASSES 8 // main loop passes between looks at the clock for the other foot's messages
#endif
#define SAFE_START_COL 3 // safe start: the right pedal of the foot with usb, held while plugging in
#define NAME_OFFSET 10   // in the replies with a name

_Static_assert(LAYER_KEYS == MATRIX_ROWS * MATRIX_COLS && LAYER_KEY_LEDS == LAYER_KEYS, "pedal_parts.h's pedals");
_Static_assert(LAYER_KEY_UNSET == KC_TRNS, "layer_store.h's unset key");
_Static_assert(PEDAL_LAYER_COUNT <= LAYERS_SPLIT_MAX, "more layers than LAYERS_SPLIT_MAX");
_Static_assert(sizeof(layers_split_message_t) <= RPC_M2S_BUFFER_SIZE && sizeof(layers_split_reply_t) <= RPC_S2M_BUFFER_SIZE, "a layer's message doesn't fit the split rpc buffers");

// the mk22's layers_status_t, where they mean the same
enum { ST_NONE = 0, ST_IN_USE = 1, ST_WAITING = 2, ST_OTHER_FIRMWARE = 3, ST_DAMAGED = 4, ST_SAFE_START = 6 };

// layers.c (generated from the template)
extern const char *const layer_names[];
extern const uint8_t     pedal_leds[][LAYER_KEYS][2];
extern const uint8_t     layer_colours[][2];

static layer_t  live[PEDAL_LAYER_COUNT]; // main loop
static uint8_t  live_from[PEDAL_LAYER_COUNT];
static uint32_t layout_id;
static bool     safe_start; // master
static uint8_t  status;     // ST_*, of what's kept

static struct {
    bool     due;  // the layers changed at `at`
    uint32_t at;
    uint16_t size; // what's being written, 0 for nothing
    uint16_t next;
    uint8_t  bytes[KEPT_MAX];
} keep;

#define CUSTOM_KEYCODE_NAME(name) #name,
static const char *const custom_names[] = {PEDAL_CUSTOM_KEYCODES(CUSTOM_KEYCODE_NAME)};
#undef CUSTOM_KEYCODE_NAME

static uint16_t get16(const uint8_t *p) {
    return (uint16_t)p[0] << 8 | p[1];
}
static uint32_t get32(const uint8_t *p) {
    return (uint32_t)get16(p) << 16 | get16(&p[2]);
}
static void put16(uint8_t *p, uint16_t v) {
    p[0] = v >> 8, p[1] = v;
}
static void put32(uint8_t *p, uint32_t v) {
    put16(p, v >> 16), put16(&p[2], v);
}

static uint32_t fnv(uint32_t h, const void *data, size_t len) {
    const uint8_t *p = data;
    for (size_t i = 0; i < len; i++) h = (h ^ p[i]) * 16777619UL;
    return h;
}
static uint32_t fnv16(uint32_t h, uint16_t v) {
    return fnv(h, &v, sizeof(v));
}

// changes when anything that a layer's numbers depend on does: the pedals, the layers and their order, the pedals' own
// keycodes or qmk's keycode ranges. as the mk22's layers_run.c
static uint32_t compute_layout_id(void) {
    uint32_t h = 2166136261UL;
    h          = fnv16(h, KEPT_FORMAT);
    h          = fnv16(h, LAYER_KEYS);
    h          = fnv16(h, PEDAL_LAYER_COUNT);
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) h = fnv(h, layer_names[l], strlen(layer_names[l]) + 1);
    h = fnv16(h, QK_USER);
    for (uint8_t i = 0; i < ARRAY_SIZE(custom_names); i++) h = fnv(h, custom_names[i], strlen(custom_names[i]) + 1);
    static const uint16_t anchors[] = {KC_A, KC_ENTER, QK_MODS, QK_MOD_TAP, QK_LAYER_TAP, QK_MOMENTARY, QK_TO, QK_TOGGLE_LAYER, QK_ONE_SHOT_LAYER, QK_LAYER_TAP_TOGGLE, QK_LAYER_MOD, QK_BOOT, QK_KB_0, QK_USER_0};
    return fnv(h, anchors, sizeof(anchors));
}

// ---- the template, and what's kept

static void from_template(uint8_t n, layer_t *l) {
    layer_empty(l);
    if (n == _APP) return; // no app is in front
    for (uint8_t i = 0; i < LAYER_KEYS; i++) {
        l->keys[i] = keycode_at_keymap_location(n, i / MATRIX_COLS, i % MATRIX_COLS);
        memcpy(l->leds[i], pedal_leds[n][i], 2);
    }
    memcpy(l->colour, layer_colours[n], 2);
}

// the layers kept in eeprom, if they're for this firmware and whole. uses keep.bytes, which nothing else does yet
static uint8_t take_kept(void) {
    uint8_t *b = keep.bytes;
    if (!eeconfig_is_user_datablock_valid()) return ST_NONE;
    eeconfig_read_user_datablock(b, 0, KEPT_MAX);
    if (b[0] != 'P' || b[1] != 'L') return ST_NONE;
    if (b[2] != KEPT_FORMAT || b[3] != PEDAL_LAYER_COUNT || get32(&b[4]) != layout_id) return ST_OTHER_FIRMWARE;
    const uint16_t size = get16(&b[12]);
    if (size > KEPT_MAX - KEPT_HEADER || size % LAYER_CELL || layer_crc(0, &b[KEPT_HEADER], size) != get32(&b[8])) return ST_DAMAGED;
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
        layer_empty(&live[l]);
        live_from[l] = FROM_FILE;
    }
    for (uint16_t at = KEPT_HEADER; at < KEPT_HEADER + size; at += LAYER_CELL) {
        if (b[at] < PEDAL_LAYER_COUNT) layer_take(&live[b[at]], &b[at]);
    }
    return ST_IN_USE;
}

static void keep_cell(void *context, const uint8_t *cell) {
    if (keep.size + LAYER_CELL <= KEPT_MAX) memcpy(&keep.bytes[keep.size], cell, LAYER_CELL);
    keep.size += LAYER_CELL;
}

// writes the layers to eeprom a piece at a time, once they've stayed the same for a while. a half-written one has a
// wrong crc: this foot then starts with the template's layers, until the computer or the other foot gives it these
static void keep_task(void) {
    if (keep.due) {
        if (timer_elapsed32(keep.at) < PEDAL_LAYERS_KEEP_MS) return;
        keep.due  = false;
        keep.size = KEPT_HEADER;
        for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
            if (l != _APP) layer_each(&live[l], l, false, keep_cell, NULL);
        }
        if (keep.size > KEPT_MAX) { // they're in use, but the computer has to send them after each power-up
            dprintf("pedals: %u bytes of layers, room for %u\n", keep.size, KEPT_MAX);
            keep.size = 0;
            return;
        }
        uint8_t       *b    = keep.bytes;
        const uint16_t size = keep.size - KEPT_HEADER;
        memset(b, 0, KEPT_HEADER);
        b[0] = 'P', b[1] = 'L', b[2] = KEPT_FORMAT, b[3] = PEDAL_LAYER_COUNT;
        put32(&b[4], layout_id);
        put32(&b[8], layer_crc(0, &b[KEPT_HEADER], size));
        put16(&b[12], size);
        keep.next = 0;
    }
    if (!keep.size) return;
    // qmk leaves out a piece that's there already
    eeconfig_update_user_datablock(&keep.bytes[keep.next], keep.next, MIN(KEEP_PIECE, keep.size - keep.next));
    keep.next += KEEP_PIECE;
    if (keep.next < keep.size) return;
    keep.size = 0;
    status    = ST_IN_USE;
}

static void keep_soon(void) {
    keep.due  = true;
    keep.at   = timer_read32();
    keep.size = 0; // the one being written is old already
}

// ---- putting layers in use (master, main loop)

static bool any_pedal_down(void) { // the master's matrix holds both feet
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) return true;
    }
    return false;
}

static void take_task(void) {
    if (!layers_slots_waiting() || any_pedal_down()) return;
    const layer_t *cells;
    uint8_t        layer;
    while ((cells = layers_slots_take(&layer))) {
        live_from[layer] = FROM_COMPUTER;
        if (memcmp(&live[layer], cells, sizeof(*cells)) == 0) continue;
        memcpy(&live[layer], cells, sizeof(*cells));
        layers_split_changed(layer);
        if (layer != _APP) keep_soon();
    }
    // _APP is on while it has anything in it, as on the keyboard
    const layer_state_t app_bit = (layer_state_t)1 << _APP;
    const bool          app     = layer_sum(&live[_APP], _APP, false) != 0;
    if (app != layer_state_is(_APP)) layer_state_set(app ? layer_state | app_bit : layer_state & ~app_bit);
}

// ---- the other foot

static bool split_send(const layers_split_message_t *message, layers_split_reply_t *reply) {
    return transaction_rpc_exec(RPC_ID_USER_LAYERS, sizeof(*message), message, sizeof(*reply), reply);
}

// slave, on the serial thread mid-transaction: only copies
static void split_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(layers_split_message_t) && out_len == sizeof(layers_split_reply_t)) layers_split_receive(in_data, out_data);
}

// ---- main loop

void pedal_layers_post_init(void) {
    layout_id = compute_layout_id();
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) from_template(l, &live[l]);
    // bootmagic's scan has just read the matrix. the other foot gets the template's layers then, and keeps them: this
    // foot still has the others, and gives them back when it's next plugged in without
    safe_start = is_keyboard_master() && matrix_is_on(is_keyboard_left() ? 0 : 1, SAFE_START_COL);
    status     = safe_start ? ST_SAFE_START : take_kept();
    layers_split_init(live, PEDAL_LAYER_COUNT);
    transaction_register_rpc(RPC_ID_USER_LAYERS, split_handler);
}

void pedal_layers_task(void) {
    if (is_keyboard_master()) {
        take_task();
        static uint8_t passes;
        if (++passes % PEDAL_LAYERS_SPLIT_PASSES == 0) layers_split_task(timer_read32(), split_send);
    } else {
        const int8_t taken = layers_split_take(live);
        if (taken >= 0 && taken != _APP) keep_soon();
    }
    keep_task();
}

// ---- lookups

// what the bottom layer leaves unset is the template's: there's nothing below it
const uint8_t *pedal_layer_led(uint8_t layer, uint8_t pedal) {
    const uint8_t *led = live[layer].leds[pedal];
    return layer == 0 && led[0] == 255 && led[1] == 255 ? pedal_leds[0][pedal] : led;
}

const uint8_t *pedal_layer_colour(uint8_t layer) {
    const uint8_t *colour = live[layer].colour;
    return colour[0] == 255 && colour[1] == 255 ? layer_colours[layer] : colour;
}

static const led_anim_t *anim_of(uint8_t layer, uint8_t entry) {
    if (entry >= LED_ANIMS_MAX) return NULL;
    const led_anim_t *anim = &live[layer].anims[entry];
    return led_anim_valid(anim) ? anim : NULL;
}

const led_anim_t *pedal_layer_led_anim(uint8_t layer, uint8_t pedal) {
    return anim_of(layer, live[layer].led_anims[pedal]);
}

const led_anim_t *pedal_layer_anim(uint8_t layer, uint8_t target) {
    return live[layer].layer_anim_targets & target ? anim_of(layer, live[layer].layer_anim) : NULL;
}

// every keycode qmk looks up
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) {
    if (key.row >= MATRIX_ROWS || key.col >= MATRIX_COLS || layer >= PEDAL_LAYER_COUNT) {
        return KC_NO; // the pedals have no encoders or dip switches
    }
    const uint16_t keycode = live[layer].keys[key.row * MATRIX_COLS + key.col];
    return layer == 0 && keycode == KC_TRNS ? keycode_at_keymap_location(0, key.row, key.col) : keycode;
}

// ---- the computer's requests

static bool may_be_used(uint8_t layer, const layer_t *cells) {
    return true; // each foot's boot button always reaches its bootloader, so no layer can lock anybody out
}

void pedal_layers_receive(const uint8_t *data) {
    // only the host's requests, and only once it has asked _IDENT (ident.md)
    if (!ident_from_host(data) || !ident_host_asked()) return;
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _LAYERS;
    out[3]          = data[3];
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    const uint8_t which = data[6]; // a layer, a keycode or a number, by the request
    switch (data[3]) {
        case LAYERS_INFO:
            out[6] = LAYERS_FORMAT;
            out[7] = layers_slots_waiting() ? ST_WAITING : status;
            put32(&out[8], layout_id);
            out[12] = PEDAL_LAYER_COUNT;
            break;
        case LAYERS_NAME: // a name that fills the field has no NUL, as a keycode's
            out[6] = which;
            out[7] = PEDAL_LAYER_COUNT;
            if (which < PEDAL_LAYER_COUNT) {
                out[8] = which == _APP;
                memcpy(&out[NAME_OFFSET], layer_names[which], MIN(strlen(layer_names[which]), sizeof(out) - NAME_OFFSET));
            }
            break;
        case LAYERS_KEYCODE:
            out[6] = which;
            out[7] = ARRAY_SIZE(custom_names);
            if (which < ARRAY_SIZE(custom_names)) {
                put16(&out[8], QK_USER + which);
                memcpy(&out[NAME_OFFSET], custom_names[which], MIN(strlen(custom_names[which]), sizeof(out) - NAME_OFFSET));
            }
            break;
        case LAYERS_STATE:
            out[6] = which;
            if (which >= PEDAL_LAYER_COUNT) break;
            out[7] = live_from[which];
            out[8] = layers_slots_layer_waits(which);
            put32(&out[9], layer_sum(&live[which], which, false));
            break;
        case LAYERS_SET:
            out[6] = safe_start ? SET_REFUSED : layers_slots_set(data, timer_read32(), layout_id, PEDAL_LAYER_COUNT);
            out[7] = which;
            break;
        case LAYERS_CELLS:
            layers_slots_cells(data, timer_read32());
            return; // no reply
        case LAYERS_DONE:
            out[6] = layers_slots_done(data, may_be_used);
            out[7] = which;
            if (out[6] == SET_WAITING) {
                take_task();
                if (!layers_slots_number_waits(which)) out[6] = SET_IN_USE;
            }
            break;
        default:
            return;
    }
    raw_hid_send(out, sizeof(out));
}
