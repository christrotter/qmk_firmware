// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// app profiles on the pedals. qmk-hid-host broadcasts each profile push (begin, entries, commit) to every device, so
// the pedals read the same packets as the mk22 and keep only the pedal slots (PEDAL_SLOT_FIRST on; the mk22 ignores
// them). the pedals ack each commit as the mk22 does (since 1.2.0), but only to a host that has asked _IDENT
// (ident.c): an older host waits for one ack per push and takes any for the mk22's, so a pedal ack could hide a push
// the mk22 missed. custom keycode requests are the mk22's to answer: pedal slots take qmk keycodes only. the master
// stages the profile and swaps it in once every pedal is up, as the mk22 does. the slave only needs what it shows
// (colour, pedal leds), which the master syncs over an rpc. formats: the mk22's app-profiles.md, "Formats (phase 0)"

#include QMK_KEYBOARD_H
#include <string.h>
#include "transactions.h"
#include "keymap_introspection.h"
#include "keymap.h"
#include "app_profile.h"
#if defined(PEDAL_LAYERS_ENABLE)
#    include "layer_block.h"
#endif
#include "raw_hid.h"
#include "hid_functionality.h"
#include "ident.h"
#include "led_anims.h"

#ifndef APP_PROFILE_SYNC_MS
#    define APP_PROFILE_SYNC_MS 1000 // master resends the profile's colours to the slave this often, even if unchanged
#endif
#ifndef APP_PROFILE_SYNC_RETRY_MS
#    define APP_PROFILE_SYNC_RETRY_MS 100 // after a failed send; each one can block a scan for the 20ms rpc timeout
#endif

// the sync is looked at once per this many housekeeping passes, so it costs no timer read per scan
#define SYNC_CHECK_PASSES 64

// wire format (the mk22's app-profiles.md, "Raw HID packets")
#define PROTOCOL_VERSION 1
enum { PROFILE_BEGIN = 0x01, PROFILE_ENTRIES = 0x02, PROFILE_COMMIT = 0x03, PROFILE_ACK = 0x04 };
enum { ACK_APPLIED = 0, ACK_STAGED = 1, ACK_INCOMPLETE = 2, ACK_UNSUPPORTED = 3 }; // the mk22's
enum { ENTRY_KEYCODE = 1, ENTRY_ANIM = 2, ENTRY_ANIM_COLOURS = 3, ENTRY_ANIM_USE = 4 };
// led animations (1.6.0, the mk22's led-animations.md R6, its app-profiles.md): the profile's table, an entry's effect,
// depth, flags and period (ENTRY_ANIM) and its colours (ENTRY_ANIM_COLOURS) on SLOT_ANIM_TABLE with the entry in byte
// 2; a pedal slot's animation (ENTRY_ANIM_USE, the entry in byte 2), or the profile's own on SLOT_PROFILE_ANIM (its
// targets in byte 3). the same entries the mk22 reads: the table is shared
#define SLOT_ANIM_TABLE 0xFA
#define SLOT_PROFILE_ANIM 0xFB
#define APP_ANIMS_MAX 8
#define ENTRY_SIZE 8
#define ENTRIES_PER_PACKET 3
#define NO_COLOUR 255 // h and s both 255: no override

// pedal slot ids: PEDAL_SLOT_FIRST + row * MATRIX_COLS + col, row 0 the left foot and 1 the right, columns left, toe,
// ball, right. 0xe0-0xef is the pedals' range in the shared slot table
#define PEDAL_SLOT_FIRST 0xE0
#define PEDAL_SLOTS (MATRIX_ROWS * MATRIX_COLS)
_Static_assert(PEDAL_SLOTS <= 16, "pedal slots overflow their range");

// each pedal's led (keyboard.json's rgb_matrix layout): the left foot's four come first, the right's start at 8
#define RIGHT_KEY_LED_FIRST 8

// what both halves show; the master syncs it to the slave
typedef struct PACKED {
    uint16_t generation; // counts swaps on the master, so the slave can tell a new profile from the old one
    bool     active;     // _APP is on
    uint8_t  colour[2];  // h, s
    uint8_t  keys[PEDAL_SLOTS][2]; // h, s per pedal led, in slot order
} app_view_t;
_Static_assert(sizeof(app_view_t) <= RPC_M2S_BUFFER_SIZE, "app_view_t doesn't fit the split rpc buffer");

// the profile's animations, both feet: the master sends the other foot them in parts (ANIMS_RPC_PROFILE)
typedef struct { // not packed: its entries are pointed at
    led_anim_t table[APP_ANIMS_MAX]; // effect 0 unused
    uint8_t    keys[PEDAL_SLOTS];    // an entry + 1, 0 none, in slot order
    uint8_t    own[2];               // the profile's own: an entry + 1 (0 none), its targets
} app_anims_t;
#define ANIM_SYNC_BYTES 27
#define ANIM_SYNCS ((sizeof(app_anims_t) + ANIM_SYNC_BYTES - 1) / ANIM_SYNC_BYTES)
typedef struct PACKED {
    uint8_t  op; // ANIMS_RPC_PROFILE
    uint16_t generation;
    uint8_t  part;
    uint8_t  data[ANIM_SYNC_BYTES];
} app_anim_sync_t;
_Static_assert(sizeof(app_anim_sync_t) <= RPC_M2S_BUFFER_SIZE, "app_anim_sync_t doesn't fit the split rpc buffer");

typedef struct {
    uint16_t    keys[PEDAL_SLOTS];
    app_view_t  view;
    app_anims_t anims;
} app_profile_t;

static app_profile_t live;   // both halves; the slave only fills in view
static app_profile_t staged; // master: the one being received, then waiting for every pedal to be up

static struct {
    uint16_t generation; // the host's
    uint8_t  count;
    bool     begun; // a begin arrived and its commit hasn't
    bool     ready; // committed and complete, waiting for every pedal to be up
    uint8_t  received[256 / 8];
} stage;

static app_view_t    incoming; // slave: the master's latest, copied in on the serial thread
static volatile bool incoming_ready;
static app_anim_sync_t incoming_anims[ANIM_SYNCS];
static volatile bool   incoming_anims_ready[ANIM_SYNCS];

static void clear_profile(app_profile_t *p) {
    for (uint8_t i = 0; i < PEDAL_SLOTS; i++) {
        p->keys[i] = KC_TRNS;
    }
    memset(&p->view, 0, sizeof(p->view));
    memset(p->view.colour, NO_COLOUR, sizeof(p->view.colour));
    memset(p->view.keys, NO_COLOUR, sizeof(p->view.keys));
    memset(&p->anims, 0, sizeof(p->anims));
}

// master: the matrix holds both feet
static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) {
            return true;
        }
    }
    return false;
}

// an animation entry into the staged profile: the table's, the profile's own, a pedal slot's; the rest are the mk22's
static void stage_anim(const uint8_t *e) {
    const uint8_t slot = e[0], entry = e[2];
    if (entry >= APP_ANIMS_MAX) {
        return;
    }
    if (e[1] == ENTRY_ANIM || e[1] == ENTRY_ANIM_COLOURS) {
        if (slot != SLOT_ANIM_TABLE) {
            return;
        }
        led_anim_t *a = &staged.anims.table[entry];
        if (e[1] == ENTRY_ANIM_COLOURS) {
            a->h = e[3], a->s = e[4], a->h2 = e[5], a->s2 = e[6];
            return;
        }
        const uint16_t period = (uint16_t)e[6] << 8 | e[7];
        if (e[3] < LED_ANIM_BREATHE || e[3] >= LED_ANIM_EFFECTS || e[4] > 100 || period == 0) {
            return;
        }
        a->effect = e[3], a->depth = e[4], a->flags = e[5], a->period = period;
        return;
    }
    if (slot == SLOT_PROFILE_ANIM) {
        if (e[3] != 0 && e[3] <= LED_ANIM_TARGETS) {
            staged.anims.own[0] = entry + 1;
            staged.anims.own[1] = e[3];
        }
        return;
    }
    if (slot >= PEDAL_SLOT_FIRST && slot < PEDAL_SLOT_FIRST + PEDAL_SLOTS) {
        staged.anims.keys[slot - PEDAL_SLOT_FIRST] = entry + 1;
    }
}

// one 8-byte entry into the staged profile. anything that isn't a pedal slot is the mk22's, and skipped
static void stage_entry(const uint8_t *e) {
    if (e[1] == ENTRY_ANIM || e[1] == ENTRY_ANIM_COLOURS || e[1] == ENTRY_ANIM_USE) {
        stage_anim(e);
        return;
    }
    if (e[1] != ENTRY_KEYCODE || e[0] < PEDAL_SLOT_FIRST || e[0] >= PEDAL_SLOT_FIRST + PEDAL_SLOTS) {
        return;
    }
    const uint8_t slot    = e[0] - PEDAL_SLOT_FIRST;
    staged.keys[slot]     = (uint16_t)e[2] << 8 | e[3];
    staged.view.keys[slot][0] = e[6];
    staged.view.keys[slot][1] = e[7];
}

// the mk22's ack (its app_profile.c, send_ack): generation, status, protocol version, entries it couldn't use (none
// here: one that isn't a pedal slot is the mk22's, not refused)
static void send_ack(uint16_t generation, uint8_t status) {
    if (!ident_host_asked()) {
        return;
    }
    uint8_t data[32] = {0};
    data[0]          = (uint8_t)(PRODUCT_ID >> 8);
    data[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    data[2]          = _PROFILE;
    data[3]          = PROFILE_ACK;
    data[4]          = generation >> 8;
    data[5]          = generation & 0xFF;
    data[6]          = status;
    data[7]          = PROTOCOL_VERSION;
    raw_hid_send(data, sizeof(data));
}

// master: the staged profile goes live, if every pedal is up. _APP is on while the profile has a label or any entry,
// the mk22's rule, so the ring shows the app's colour even when its profile has nothing for the pedals
static bool try_apply(void) {
    if (!stage.ready || any_key_down()) {
        return false;
    }
    stage.ready               = false;
    const uint16_t generation = live.view.generation + 1;
    memcpy(&live, &staged, sizeof(live));
    live.view.generation = generation;

    if (live.view.active != layer_state_is(_APP)) {
        const layer_state_t app_bit = (layer_state_t)1 << _APP;
        layer_state_set(live.view.active ? layer_state | app_bit : layer_state & ~app_bit);
    }
    return true;
}

static void receive_begin(const uint8_t *data, uint16_t generation) {
    stage.begun = false;
    if (data[6] != PROTOCOL_VERSION) {
        send_ack(generation, ACK_UNSUPPORTED); // and keep what they have
        return;
    }
    clear_profile(&staged);
    memset(&stage, 0, sizeof(stage));
    stage.generation      = generation;
    stage.count           = data[7];
    stage.begun           = true;
    staged.view.colour[0] = data[8];
    staged.view.colour[1] = data[9];
    staged.view.active    = stage.count > 0 || data[12] != '\0'; // data[12..19] is the label
}

static void receive_entries(const uint8_t *data, uint16_t generation) {
    if (!stage.begun || generation != stage.generation) {
        return;
    }
    const uint8_t first = data[6];
    const uint8_t n     = MIN(data[7], ENTRIES_PER_PACKET);
    for (uint8_t i = 0; i < n; i++) {
        const uint16_t index = first + i;
        if (index >= stage.count) {
            break;
        }
        const uint8_t bit = 1 << (index % 8);
        if (stage.received[index / 8] & bit) {
            continue; // a resent packet
        }
        stage.received[index / 8] |= bit;
        stage_entry(&data[8 + i * ENTRY_SIZE]);
    }
}

// an incomplete push is dropped and acked as incomplete, so the host sends it again
static void receive_commit(const uint8_t *data, uint16_t generation) {
    bool complete = stage.begun && generation == stage.generation && data[6] == stage.count;
    for (uint16_t i = 0; complete && i < stage.count; i++) {
        complete = stage.received[i / 8] & (1 << (i % 8));
    }
    stage.begun = false;
    if (!complete) {
        send_ack(generation, ACK_INCOMPLETE);
        return;
    }
    stage.ready = true;
    send_ack(generation, try_apply() ? ACK_APPLIED : ACK_STAGED);
}

void app_profile_receive(const uint8_t *data) {
    const uint16_t generation = (uint16_t)data[4] << 8 | data[5];
    switch (data[3]) {
        case PROFILE_BEGIN:
            receive_begin(data, generation);
            break;
        case PROFILE_ENTRIES:
            receive_entries(data, generation);
            break;
        case PROFILE_COMMIT:
            receive_commit(data, generation);
            break;
        default:
            break; // keycode requests are the mk22's
    }
}

// slave, on the serial thread mid-transaction: only copies; app_profile_task takes it
static void app_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(incoming)) {
        memcpy(&incoming, in_data, sizeof(incoming));
        incoming_ready = true;
    }
}

void app_profile_anims_rpc(const uint8_t *in, uint8_t len) {
    if (len != sizeof(app_anim_sync_t)) {
        return;
    }
    const uint8_t part = ((const app_anim_sync_t *)in)->part;
    if (part < ANIM_SYNCS) {
        memcpy(&incoming_anims[part], in, sizeof(app_anim_sync_t));
        incoming_anims_ready[part] = true;
    }
}

static bool has_anims(void) {
    for (uint8_t i = 0; i < APP_ANIMS_MAX; i++) {
        if (live.anims.table[i].effect) {
            return true;
        }
    }
    return false;
}

// master: the view, then (when the profile has any, or it just changed) its animations; false if any didn't go
static bool send_sync(bool changed) {
    if (!transaction_rpc_send(RPC_ID_USER_APP_SYNC, sizeof(live.view), &live.view)) {
        return false;
    }
    if (!changed && !has_anims()) {
        return true;
    }
    for (uint8_t part = 0; part < ANIM_SYNCS; part++) {
        app_anim_sync_t msg = {.op = ANIMS_RPC_PROFILE, .generation = live.view.generation, .part = part};
        const uint16_t  at  = part * ANIM_SYNC_BYTES;
        memcpy(msg.data, (const uint8_t *)&live.anims + at, MIN(ANIM_SYNC_BYTES, sizeof(live.anims) - at));
        if (!transaction_rpc_send(RPC_ID_USER_ANIMS, sizeof(msg), &msg)) {
            return false;
        }
    }
    return true;
}

// master: sends the view on a change, and again every APP_PROFILE_SYNC_MS in case the slave missed it or restarted
static void sync_task(void) {
    static uint16_t sent_generation;
    static bool     sent, failed;
    static uint8_t  passes;
    static uint32_t last_try;

    if (++passes % SYNC_CHECK_PASSES) {
        return;
    }
    const bool     changed = !sent || live.view.generation != sent_generation;
    const uint32_t wait    = failed ? APP_PROFILE_SYNC_RETRY_MS : changed ? 0 : APP_PROFILE_SYNC_MS;
    if (wait && timer_elapsed32(last_try) < wait) {
        return;
    }
    last_try = timer_read32();
    failed   = !send_sync(changed);
    if (!failed) {
        sent_generation = live.view.generation;
        sent            = true;
    }
}

void app_profile_post_init(void) {
    clear_profile(&live);
    transaction_register_rpc(RPC_ID_USER_APP_SYNC, app_sync_handler);
}

void app_profile_task(void) {
    if (is_keyboard_master()) {
        try_apply();
        sync_task();
    } else {
        if (incoming_ready) {
            incoming_ready = false;
            memcpy(&live.view, &incoming, sizeof(live.view));
        }
        for (uint8_t part = 0; part < ANIM_SYNCS; part++) {
            if (!incoming_anims_ready[part]) {
                continue;
            }
            incoming_anims_ready[part] = false;
            const uint16_t at          = part * ANIM_SYNC_BYTES;
            memcpy((uint8_t *)&live.anims + at, incoming_anims[part].data, MIN(ANIM_SYNC_BYTES, sizeof(live.anims) - at));
        }
    }
}

bool app_profile_colour(uint8_t *h, uint8_t *s) {
    if (!live.view.active || (live.view.colour[0] == NO_COLOUR && live.view.colour[1] == NO_COLOUR)) {
        return false;
    }
    *h = live.view.colour[0];
    *s = live.view.colour[1];
    return true;
}

bool app_profile_key_colour(uint8_t led, uint8_t *h, uint8_t *s) {
    uint8_t slot;
    if (led < MATRIX_COLS) {
        slot = led;
    } else if (led >= RIGHT_KEY_LED_FIRST && led < RIGHT_KEY_LED_FIRST + MATRIX_COLS) {
        slot = MATRIX_COLS + led - RIGHT_KEY_LED_FIRST;
    } else {
        return false;
    }
    if (!live.view.active) {
        return false;
    }
    *h = live.view.keys[slot][0];
    *s = live.view.keys[slot][1];
    return !(*h == NO_COLOUR && *s == NO_COLOUR);
}

// a pedal led's slot (0-3 left, 8-11 right), or PEDAL_SLOTS for a led that isn't a pedal's
static uint8_t slot_of_led(uint8_t led) {
    if (led < MATRIX_COLS) {
        return led;
    }
    if (led >= RIGHT_KEY_LED_FIRST && led < RIGHT_KEY_LED_FIRST + MATRIX_COLS) {
        return MATRIX_COLS + led - RIGHT_KEY_LED_FIRST;
    }
    return PEDAL_SLOTS;
}

static const led_anim_t *anim_entry(uint8_t entry_plus_one) {
    if (!live.view.active || entry_plus_one == 0 || entry_plus_one > APP_ANIMS_MAX) {
        return NULL;
    }
    const led_anim_t *a = &live.anims.table[entry_plus_one - 1];
    return led_anim_valid(a) ? a : NULL;
}

const led_anim_t *app_profile_led_anim(uint8_t led) {
    const uint8_t slot = slot_of_led(led);
    return slot < PEDAL_SLOTS ? anim_entry(live.anims.keys[slot]) : NULL;
}

const led_anim_t *app_profile_anim(uint8_t target) {
    return live.anims.own[1] & target ? anim_entry(live.anims.own[0]) : NULL;
}

// _APP's keycodes come from the live profile; every other layer from the layer block if there is one, then as qmk core
// does (keymap_common.c)
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) {
    if (key.row >= MATRIX_ROWS || key.col >= MATRIX_COLS) {
        return KC_NO; // the pedals have no encoders or dip switches
    }
    if (layer == _APP) {
        return live.keys[key.row * MATRIX_COLS + key.col];
    }
#if defined(PEDAL_LAYERS_ENABLE)
    uint16_t keycode;
    if (layer_block_keycode(layer, key.row, key.col, &keycode)) {
        return keycode; // the host's layer block (layer_block.c)
    }
#endif
    return keycode_at_keymap_location(layer, key.row, key.col);
}
