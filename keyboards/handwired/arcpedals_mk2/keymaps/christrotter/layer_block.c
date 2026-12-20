// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layer block (layers-on-pedals.md, phase 3). qmk-hid-host builds it from the pedal parts of the mk22's
// layers.json and writes it over _PEDAL_LAYERS (0x13); each foot keeps it in eeprom (qmk's user datablock) and asks it
// before the compiled layers (layers.c) for the pedals' keycodes and leds. the master takes the write, then copies it
// to the slave over RPC_ID_USER_LAYERS, which the slave needs for its own leds.
//
// the block, big-endian:
//   0-1   'P' 'L'
//   2     format, BLOCK_FORMAT
//   3     layer count: the keyboard's, so a layer's index is its number there
//   4-7   the keyboard's layout id it was built for (the host's to check; kept and reported)
//   8-11  the pedals' layout id (layout_id below): a block built for other numbering isn't used
//   12-15 crc-32 (zlib's) of bytes 16 on
//   16    format 2 (1.6.0, the mk22's led-animations.md R6): the block's animation table, a count (BLOCK_ANIMS_MAX at
//         most), then each entry's LED_ANIM_BYTES (led_anims.h)
//   then  per layer: a flag byte, 1 the layer has pedal cells, 2 it has animations; with 1 the 8 pedals' keycodes (2
//         bytes each, the left foot's left, toe, ball, right, then the right foot's) and their 8 leds (h, s: 255 255
//         transparent, 255 0 off); then with 2 each pedal led's table entry (8, LED_ANIM_NONE for none) and the
//         layer's own animation, an entry and its LED_ANIM_TARGET_*s

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "transactions.h"
#include "eeconfig.h"
#include "hid_functionality.h"
#include "ident.h"
#include "keymap.h"
#include "layer_block.h"
#include "led_anims.h"

#define BLOCK_MAX EECONFIG_USER_DATA_SIZE
#define BLOCK_FORMAT 2
#define HEADER 16
#define CELLS (MATRIX_ROWS * MATRIX_COLS)
#define CELL_BYTES (CELLS * 2 + CELLS * 2)
#define ANIM_BYTES (CELLS + 2)
#define LAYER_BYTES (1 + CELL_BYTES + ANIM_BYTES)
#define BLOCK_ANIMS_MAX 8
#define TABLE_BYTES (1 + BLOCK_ANIMS_MAX * LED_ANIM_BYTES)
#define MAX_LAYERS 32 // a layer state's bits
#define CHUNK_MAX 20      // bytes of block in one write chunk from the host
#define SLAVE_CHUNK 24    // and in one rpc to the slave (RPC_M2S_BUFFER_SIZE 32, less 4 bytes of header)
#define SLAVE_CHECK_MS 3000
#define SAFE_START_COL 3  // safe start: the right pedal of the foot with usb, held while plugging in

_Static_assert(HEADER + TABLE_BYTES + PEDAL_LAYER_COUNT * LAYER_BYTES <= BLOCK_MAX, "layer block: the keyboard's layers don't fit");
_Static_assert(4 + SLAVE_CHUNK <= RPC_M2S_BUFFER_SIZE, "layer block: a slave chunk doesn't fit an rpc");

// _PEDAL_LAYERS subtypes; host to pedals [BA CE][0x13][sub][id 2][args], the reply echoing type, sub and id
enum { SUB_INFO = 0x01, SUB_KEYCODE_NAME = 0x02, SUB_BEGIN = 0x03, SUB_CHUNK = 0x04, SUB_COMMIT = 0x05, SUB_RESET = 0x06 };
// the block's status, the mk22's layers_overlay_status_t where they mean the same
enum { ST_NONE = 0, ST_APPLIED = 1, ST_PENDING = 2, ST_OTHER_FIRMWARE = 3, ST_DAMAGED = 4, ST_SAFE_START = 6 };
// a request's result
enum { R_OK = 0, R_BUSY = 1, R_TOO_BIG = 2, R_OFFSET = 3, R_NOT_BEGUN = 4, R_DAMAGED = 5, R_OTHER_FIRMWARE = 6, R_INCOMPLETE = 7 };
// the slave rpc's operations
enum { RPC_QUERY = 0, RPC_CHUNK = 1, RPC_COMMIT = 2, RPC_CLEAR = 3 };

static uint8_t  block[BLOCK_MAX];    // the block in use (or, in safe start, kept but not used)
static uint16_t block_len;           // 0: none
static uint16_t offsets[MAX_LAYERS]; // where each layer's cells start in block; 0: the layer has none
static uint16_t anim_offsets[MAX_LAYERS]; // and its animations; 0: none
static led_anim_t anims[BLOCK_ANIMS_MAX]; // the block's animation table, read out
static uint8_t    anim_count;
static uint8_t  layer_count;
static bool     live;     // block parsed and is to be used
static bool     safe;     // safe start (master), or the master said not to use it (slave)
static uint8_t  status;   // ST_*

static uint8_t  staging[BLOCK_MAX]; // a block being written, by the host (master) or the master (slave)
static uint16_t staging_len, staging_got;
static uint32_t staging_crc;
static bool     begun, pending; // master: a write under way; a committed block waiting for no pedal to be down

static uint32_t layout_id;
static bool     slave_dirty = true;
static uint8_t  slave_state; // 0 unknown, 1 the same block, 2 different
static uint32_t slave_crc;
static volatile bool slave_commit, slave_clear; // slave: from the rpc handler, for the task

#define CUSTOM_KEYCODE_NAME(name) #name,
static const char *const custom_names[] = {PEDAL_CUSTOM_KEYCODES(CUSTOM_KEYCODE_NAME)};
#undef CUSTOM_KEYCODE_NAME

static uint16_t get16(const uint8_t *p) {
    return (uint16_t)p[0] << 8 | p[1];
}
static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static void put16(uint8_t *p, uint16_t v) {
    p[0] = v >> 8, p[1] = v;
}
static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24, p[1] = v >> 16, p[2] = v >> 8, p[3] = v;
}

// zlib's crc-32
static uint32_t crc32(const uint8_t *p, uint16_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    while (n--) {
        crc ^= *p++;
        for (uint8_t k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static uint32_t fnv(uint32_t h, const void *data, size_t len) {
    const uint8_t *p = data;
    for (size_t i = 0; i < len; i++) h = (h ^ p[i]) * 16777619UL;
    return h;
}
static uint32_t fnv16(uint32_t h, uint16_t v) {
    return fnv(h, &v, sizeof(v));
}

// changes when anything a block's numbers depend on does: its format, the pedals' matrix, their custom keycodes or
// qmk's keycode ranges. as the mk22's layers_overlay.c, without the layers (a block is numbered by the keyboard's)
static uint32_t compute_layout_id(void) {
    uint32_t h = 2166136261UL;
    h          = fnv16(h, BLOCK_FORMAT);
    h          = fnv16(h, MATRIX_ROWS);
    h          = fnv16(h, MATRIX_COLS);
    h          = fnv16(h, QK_USER);
    for (uint8_t i = 0; i < ARRAY_SIZE(custom_names); i++) {
        h = fnv(h, custom_names[i], strlen(custom_names[i]) + 1);
    }
    static const uint16_t anchors[] = {KC_A, KC_ENTER, QK_MODS, QK_MOD_TAP, QK_LAYER_TAP, QK_MOMENTARY, QK_TO, QK_TOGGLE_LAYER, QK_ONE_SHOT_LAYER, QK_LAYER_TAP_TOGGLE, QK_LAYER_MOD, QK_BOOT, QK_KB_0, QK_USER_0};
    return fnv(h, anchors, sizeof(anchors));
}

// checks a block and finds its layers; ST_APPLIED when it can be used. n is how many bytes there may be: a block
// that ends before n is fine (the eeprom holds BLOCK_MAX), one that runs past it isn't
static uint8_t parse(const uint8_t *b, uint16_t n, uint16_t *len, uint16_t offs[MAX_LAYERS], uint16_t anim_offs[MAX_LAYERS], uint8_t *count) {
    if (n < HEADER || b[0] != 'P' || b[1] != 'L') {
        return ST_NONE;
    }
    if (b[2] != BLOCK_FORMAT || get32(&b[8]) != layout_id) {
        return ST_OTHER_FIRMWARE;
    }
    if (b[3] > MAX_LAYERS) {
        return ST_DAMAGED;
    }
    if (HEADER >= n || b[HEADER] > BLOCK_ANIMS_MAX) {
        return ST_DAMAGED;
    }
    uint16_t pos = HEADER + 1 + b[HEADER] * LED_ANIM_BYTES;
    for (uint8_t l = 0; l < b[3]; l++) {
        if (pos >= n) {
            return ST_DAMAGED;
        }
        const uint8_t flag = b[pos++];
        offs[l]            = 0;
        anim_offs[l]       = 0;
        if (flag & 1) {
            if (pos + CELL_BYTES > n) {
                return ST_DAMAGED;
            }
            offs[l] = pos;
            pos += CELL_BYTES;
        }
        if (flag & 2) {
            if (pos + ANIM_BYTES > n) {
                return ST_DAMAGED;
            }
            anim_offs[l] = pos;
            pos += ANIM_BYTES;
        }
    }
    if (crc32(&b[HEADER], pos - HEADER) != get32(&b[12])) {
        return ST_DAMAGED;
    }
    *len   = pos;
    *count = b[3];
    return ST_APPLIED;
}

// takes what's in block: its status, whether it's used
static void take_block(void) {
    uint16_t len   = 0;
    uint8_t  count = 0;
    status         = parse(block, BLOCK_MAX, &len, offsets, anim_offsets, &count);
    live           = status == ST_APPLIED;
    block_len      = live ? len : 0;
    layer_count    = live ? count : 0;
    anim_count     = live ? block[HEADER] : 0;
    for (uint8_t i = 0; i < BLOCK_ANIMS_MAX; i++) {
        if (i < anim_count) {
            led_anim_read(&block[HEADER + 1 + i * LED_ANIM_BYTES], &anims[i]);
        } else {
            memset(&anims[i], 0, sizeof(anims[i]));
        }
    }
    if (live && safe && is_keyboard_master()) {
        status = ST_SAFE_START;
    }
}

static uint32_t block_crc(void) {
    return block_len ? get32(&block[12]) : 0;
}

static bool using_block(void) {
    return live && !safe;
}

bool layer_block_keycode(uint8_t layer, uint8_t row, uint8_t col, uint16_t *keycode) {
    if (!using_block() || layer >= layer_count || row >= MATRIX_ROWS || col >= MATRIX_COLS) {
        return false;
    }
    if (!offsets[layer]) {
        // a layer without pedal cells is transparent; the bottom layer falls to the compiled one
        *keycode = KC_TRNS;
        return layer != 0;
    }
    *keycode = get16(&block[offsets[layer] + (row * MATRIX_COLS + col) * 2]);
    return *keycode != KC_TRNS || layer != 0;
}

bool layer_block_led(uint8_t layer, uint8_t cell, uint8_t *h, uint8_t *s, uint8_t *how) {
    if (!using_block() || layer >= layer_count || cell >= CELLS) {
        return false;
    }
    if (!offsets[layer]) {
        *how = PEDAL_LED_TRANSPARENT;
        return layer != 0;
    }
    const uint8_t *led = &block[offsets[layer] + CELLS * 2 + cell * 2];
    if (led[0] == 255 && led[1] == 255) {
        *how = PEDAL_LED_TRANSPARENT;
        return layer != 0;
    }
    if (led[0] == 255 && led[1] == 0) {
        *how = PEDAL_LED_OFF;
        return true;
    }
    *h = led[0], *s = led[1], *how = PEDAL_LED_COLOUR;
    return true;
}

static const led_anim_t *table_entry(uint8_t entry) {
    return entry < anim_count && led_anim_valid(&anims[entry]) ? &anims[entry] : NULL;
}

const led_anim_t *layer_block_led_anim(uint8_t layer, uint8_t cell) {
    if (!using_block() || layer >= layer_count || cell >= CELLS || !anim_offsets[layer]) {
        return NULL;
    }
    return table_entry(block[anim_offsets[layer] + cell]);
}

const led_anim_t *layer_block_layer_anim(uint8_t layer, uint8_t target) {
    if (!using_block() || layer >= layer_count || !anim_offsets[layer]) {
        return NULL;
    }
    const uint8_t *own = &block[anim_offsets[layer] + CELLS];
    return own[1] & target ? table_entry(own[0]) : NULL;
}

// ---- the slave's copy

// slave, on the serial thread mid-transaction: only copies; layer_block_task takes it
static void layers_rpc_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    const uint8_t *in = in_data;
    if (in_len < 1) {
        return;
    }
    switch (in[0]) {
        case RPC_QUERY:
            if (in_len >= 2) {
                safe = !in[1];
            }
            if (out_len >= 4) {
                put32(out_data, block_crc());
            }
            break;
        case RPC_CHUNK: {
            const uint16_t off = in_len >= 4 ? get16(&in[1]) : BLOCK_MAX;
            const uint8_t  n   = in_len >= 4 ? in[3] : 0;
            if (n <= SLAVE_CHUNK && in_len >= 4 + n && off + n <= BLOCK_MAX) {
                memcpy(&staging[off], &in[4], n);
            }
            break;
        }
        case RPC_COMMIT:
            if (in_len >= 7) {
                staging_len  = get16(&in[1]);
                staging_crc  = get32(&in[3]);
                slave_commit = true;
            }
            break;
        case RPC_CLEAR:
            slave_clear = true;
            break;
    }
}

static void store(const uint8_t *b, uint16_t len) {
    eeconfig_update_user_datablock(b, 0, len);
}

static void clear_store(void) {
    static const uint8_t none[HEADER] = {0};
    store(none, sizeof(none));
    memset(block, 0, sizeof(block));
    take_block();
}

static bool slave_rpc(const uint8_t *in, uint8_t len) {
    return transaction_rpc_send(RPC_ID_USER_LAYERS, len, in);
}

// master: the slave's block against this one's, every SLAVE_CHECK_MS or after a change; sends this one when they differ
static void slave_task(void) {
    static uint32_t last;
    if (!slave_dirty && timer_elapsed32(last) < SLAVE_CHECK_MS) {
        return;
    }
    last              = timer_read32();
    const uint8_t q[] = {RPC_QUERY, !safe};
    uint8_t       r[4];
    if (!transaction_rpc_exec(RPC_ID_USER_LAYERS, sizeof(q), q, sizeof(r), r)) {
        slave_state = 0;
        return;
    }
    slave_crc   = get32(r);
    slave_dirty = false;
    if (slave_crc == block_crc()) {
        slave_state = 1;
        return;
    }
    slave_state = 2;
    if (!block_len) {
        const uint8_t c[] = {RPC_CLEAR};
        slave_rpc(c, sizeof(c));
        return;
    }
    uint8_t m[4 + SLAVE_CHUNK];
    for (uint16_t off = 0; off < block_len; off += SLAVE_CHUNK) {
        const uint8_t n = MIN(SLAVE_CHUNK, block_len - off);
        m[0]            = RPC_CHUNK;
        put16(&m[1], off);
        m[3] = n;
        memcpy(&m[4], &block[off], n);
        if (!slave_rpc(m, 4 + n)) {
            return;
        }
    }
    m[0] = RPC_COMMIT;
    put16(&m[1], block_len);
    put32(&m[3], crc32(block, block_len));
    slave_rpc(m, 7);
}

static bool no_pedal_down(void) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        if (matrix_get_row(r)) {
            return false;
        }
    }
    return true;
}

void layer_block_post_init(void) {
    layout_id = compute_layout_id();
    transaction_register_rpc(RPC_ID_USER_LAYERS, layers_rpc_handler);
    // safe start: bootmagic's scan has just read the matrix
    if (is_keyboard_master() && matrix_is_on(is_keyboard_left() ? 0 : 1, SAFE_START_COL)) {
        safe = true;
    }
    if (eeconfig_is_user_datablock_valid()) {
        eeconfig_read_user_datablock(block, 0, BLOCK_MAX);
    }
    take_block();
}

void layer_block_task(void) {
    if (!is_keyboard_master()) {
        if (slave_clear) {
            slave_clear = false;
            clear_store();
        }
        if (slave_commit) {
            slave_commit = false;
            if (staging_len <= BLOCK_MAX && crc32(staging, staging_len) == staging_crc) {
                store(staging, staging_len);
                memcpy(block, staging, staging_len);
                take_block();
            }
        }
        return;
    }
    // a committed block goes in only while no pedal is down, so a held pedal can't come up as another keycode
    if (pending && !safe && no_pedal_down()) {
        pending = false;
        memset(block, 0, sizeof(block));
        memcpy(block, staging, staging_len);
        take_block();
        slave_dirty = true;
    }
    slave_task();
}

// ---- _PEDAL_LAYERS from the host

static uint8_t commit(void) {
    if (!begun || staging_got != staging_len) {
        return R_INCOMPLETE;
    }
    begun = false;
    if (crc32(staging, staging_len) != staging_crc) {
        return R_DAMAGED;
    }
    uint16_t len, offs[MAX_LAYERS], anim_offs[MAX_LAYERS];
    uint8_t  count;
    switch (parse(staging, staging_len, &len, offs, anim_offs, &count)) {
        case ST_APPLIED:
            break;
        case ST_OTHER_FIRMWARE:
            return R_OTHER_FIRMWARE;
        default:
            return R_DAMAGED;
    }
    if (len != staging_len) {
        return R_DAMAGED;
    }
    store(staging, staging_len);
    pending = true;
    if (!safe) {
        status = ST_PENDING;
    }
    return R_OK;
}

void layer_block_receive(const uint8_t *d) {
    // only the host's requests, and only once it has asked _IDENT (ident.md's rule for a reply the pedals newly send)
    if (!ident_from_host(d) || !ident_host_asked()) {
        return;
    }
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _PEDAL_LAYERS;
    out[3]          = d[3];
    out[4]          = d[4]; // the request's id, echoed
    out[5]          = d[5];
    switch (d[3]) {
        case SUB_INFO:
            out[6] = BLOCK_FORMAT;
            out[7] = status;
            put32(&out[8], layout_id);
            put32(&out[12], block_crc());
            put32(&out[16], block_len ? get32(&block[4]) : 0);
            out[20] = slave_state;
            put32(&out[21], slave_crc);
            out[25] = pending;
            break;
        case SUB_KEYCODE_NAME: {
            const uint8_t i = d[6];
            out[6]          = i;
            out[7]          = ARRAY_SIZE(custom_names);
            if (i < ARRAY_SIZE(custom_names)) {
                put16(&out[8], QK_USER + i);
                strncpy((char *)&out[10], custom_names[i], sizeof(out) - 11);
            }
            break;
        }
        case SUB_BEGIN: {
            const uint16_t len = get16(&d[6]);
            if (pending) {
                out[6] = R_BUSY;
            } else if (len < HEADER || len > BLOCK_MAX) {
                out[6] = R_TOO_BIG;
            } else {
                begun       = true;
                staging_len = len;
                staging_crc = get32(&d[8]);
                staging_got = 0;
                memset(staging, 0, sizeof(staging));
                out[6] = R_OK;
            }
            break;
        }
        case SUB_CHUNK: {
            const uint16_t off = get16(&d[6]);
            const uint8_t  n   = d[8];
            if (!begun) {
                out[6] = R_NOT_BEGUN;
            } else if (off != staging_got || n == 0 || n > CHUNK_MAX || off + n > staging_len) {
                out[6] = R_OFFSET;
            } else {
                memcpy(&staging[off], &d[9], n);
                staging_got += n;
                out[6] = R_OK;
            }
            put16(&out[7], staging_got);
            break;
        }
        case SUB_COMMIT:
            out[6] = commit();
            break;
        case SUB_RESET:
            begun = pending = false;
            clear_store();
            slave_dirty = true;
            out[6]      = R_OK;
            break;
        default:
            return;
    }
    raw_hid_send(out, sizeof(out));
}
