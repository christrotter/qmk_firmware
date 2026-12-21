// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// app profiles: one _APP layer that takes on the focused app's controls. qmk-hid-host pushes a profile as raw hid
// packets (begin, entries, commit), the master stages it and swaps it in once every key is up, so a key held across
// the swap can't come back up as a different keycode and stick. _APP's keycodes come from the live profile through
// keymap_key_to_keycode; anything the profile doesn't set is KC_TRNS and falls through to the layers below. the slave
// only needs what it shows (label, colour, key, dpad and encoder leds), which the master syncs over rpcs. formats:
// app-profiles.md

#include QMK_KEYBOARD_H
#include <string.h>
#include "arcboard_mk22.h"
#include "keymap.h"
#include "raw_hid.h"
#include "transactions.h"
#include "keymap_introspection.h"
#include "hid_functionality.h"
#include "custom_keycodes.h"
#include "app_profile.h"
#include "rgb_ledmaps.h"
#include "led_anims.h"
#include "pointing_layers.h"
#include "haptic_layers.h"
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
#endif

#ifndef APP_PROFILE_SYNC_MS
#    define APP_PROFILE_SYNC_MS 1000 // master resends the profile's display state to the slave this often, even if unchanged
#endif
#ifndef APP_PROFILE_SYNC_RETRY_MS
#    define APP_PROFILE_SYNC_RETRY_MS 100 // after a failed send; each one can block a scan for the 20ms rpc timeout
#endif

// the sync is looked at once per this many housekeeping passes (~16ms at 4,000 scans/s), so it costs no timer read per scan
#define SYNC_CHECK_PASSES 64

// wire format (app-profiles.md, "Raw HID packets")
#define PROTOCOL_VERSION 1
enum { PROFILE_BEGIN = 0x01, PROFILE_ENTRIES = 0x02, PROFILE_COMMIT = 0x03, PROFILE_ACK = 0x04, PROFILE_KEYCODE = 0x06 };
enum { ACK_APPLIED = 0, ACK_STAGED = 1, ACK_INCOMPLETE = 2, ACK_UNSUPPORTED = 3 };
enum { ENTRY_KEYCODE = 1, ENTRY_ANIM = 2, ENTRY_ANIM_COLOURS = 3, ENTRY_ANIM_USE = 4, ENTRY_ENCODER_TURN = 5, ENTRY_TRACKBALL = 6, ENTRY_HAPTIC = 7 };
// the profile's trackball (5.37.0, trackball-and-haptics.md T3): ENTRY_TRACKBALL on SLOT_PROFILE_TRACKBALL, byte 2 the
// part (pointing_layers.h's TB_RIGHT, TB_LEFT, TB_AUTOMOUSE), 3 the field, 4-5 its value big-endian, as layers.bin's
// kind 13. a field it doesn't send falls through _APP to the layers below
// an encoder's still animation is ENTRY_ANIM_USE on its led slot (0xF0 + encoder), its turn style ENTRY_ENCODER_TURN
// there with LED_ANIM_TURN_* in byte 2 (5.33.0, R4)
// led animations (5.32.0, led-animations.md R3): the profile's own table, an entry's effect, depth, flags and period
// (ENTRY_ANIM) and its colours (ENTRY_ANIM_COLOURS) on slot SLOT_ANIM_TABLE with the entry in byte 2; a key or dpad
// slot's animation (ENTRY_ANIM_USE, the entry in byte 2), or the profile's own on SLOT_PROFILE_ANIM (its targets in
// byte 3). older firmware counts them as ignored
#define SLOT_ANIM_TABLE 0xFA
#define SLOT_PROFILE_ANIM 0xFB
#define SLOT_PROFILE_TRACKBALL 0xFC
// haptics (5.39.0, trackball-and-haptics.md T3's haptic part): ENTRY_HAPTIC on a key slot, byte 2 its effect and 3 its
// when; on an encoder direction slot, byte 2 that turn's effect; on SLOT_PROFILE_HAPTIC, byte 2 the field (enum
// haptic_device, or HAPTIC_LAYER_WHEN) and 3 its value, as a layer's. HAPTIC_NONE (0xff) for one it leaves alone. read
// at _APP's place in haptics.c's walk; the master's only
#define SLOT_PROFILE_HAPTIC 0xFD
#define APP_ANIMS_MAX 8
#define ENTRY_SIZE 8
#define ENTRIES_PER_PACKET 3
#define NO_COLOUR 255 // h and s both 255: no override, like ___t___
#define KEYCODE_NAME_OFFSET 10 // a PROFILE_KEYCODE reply's name starts here and runs to the end of the packet

// the keymap's custom keycodes by name, in enum order from SAFE_RANGE (keymap.h's CUSTOM_KEYCODE_LIST)
#define CUSTOM_KEYCODE_NAME(name) #name,
static const char *const custom_keycode_names[] = {CUSTOM_KEYCODE_LIST(CUSTOM_KEYCODE_NAME)};
#undef CUSTOM_KEYCODE_NAME
_Static_assert(ARRAY_SIZE(custom_keycode_names) == CUSTOM_KEYCODE_END - SAFE_RANGE, "custom keycode names don't match the enum");

// the keyboard's own keycodes (arcboard_mk22.h), reported after the keymap's so profiles can name them too
typedef struct {
    uint16_t    keycode;
    const char *name;
} board_keycode_t;
static const board_keycode_t board_keycodes[] = {
#ifdef POINTING_DEVICE_ENABLE
    {DRG_TOG, "DRG_TOG"},
#endif
};
#define KEYCODE_NAME_COUNT (ARRAY_SIZE(custom_keycode_names) + ARRAY_SIZE(board_keycodes))

// slot ids: key positions are row * MATRIX_COLS + col, encoder directions follow from SLOT_ENCODER_FIRST
#define SLOT_KEYS_END (MATRIX_ROWS * MATRIX_COLS)
#define SLOT_ENCODER_FIRST 0x90
#define SLOT_ENCODER_END (SLOT_ENCODER_FIRST + NUM_ENCODERS * NUM_DIRECTIONS)
_Static_assert(SLOT_KEYS_END <= SLOT_ENCODER_FIRST, "key slots overlap the encoder slots");
_Static_assert(SLOT_ENCODER_END <= 0xA0, "encoder slots overlap the reserved slots");
// an encoder's own leds (its still colour), 0xf0 + encoder; the turn colours ride on the direction slots' leds
#define SLOT_ENCODER_LED_FIRST 0xF0
#define SLOT_ENCODER_LED_END (SLOT_ENCODER_LED_FIRST + NUM_ENCODERS)
_Static_assert(SLOT_ENCODER_LED_END <= 0xFF, "encoder led slots overlap the padding slot");
// the wing panel's parts (5.29.0): 0xf6 + half * 2 + part, the left half's logo, its surround, then the right's. only
// a colour: the keycode means nothing
#define SLOT_PANEL_FIRST 0xF6
#define APP_PANEL_LEDS 4
#define SLOT_PANEL_END (SLOT_PANEL_FIRST + APP_PANEL_LEDS)
_Static_assert(SLOT_ENCODER_LED_END <= SLOT_PANEL_FIRST && SLOT_PANEL_END <= 0xFF, "panel slots overlap their neighbours");
#define ENCODERS_PER_HALF NUM_ENCODERS_LEFT
_Static_assert(NUM_ENCODERS_LEFT == NUM_ENCODERS_RIGHT, "the encoder led sync expects the same encoders on both halves");

// the dpads' matrix rows (keyboard.json), and each column's led in DPADMAP order, which runs counter-clockwise from
// 12 o'clock: up, left, down, right. the press (column 4) has no led
#define DPAD_ROW_LEFT 10
#define DPAD_ROW_RIGHT 21
#define DPAD_NO_LED 0xFF
static const uint8_t dpad_led_for_col[MATRIX_COLS] = {1, 0, 2, 3, DPAD_NO_LED, DPAD_NO_LED}; // left, up, down, right, press

// the key leds (keys and thumbs) a profile can colour, in ledmaps[]' chain order: the left half's, then the right's
#define KEY_LEDS (RGB_LEDMAP_PER_HALF * 2)
// a key's led, found as meeting.c finds one (keyboard.json gives its leds no matrix positions): LAYOUT gives each matrix
// position its LAYOUT argument (+1; 0 is no key), and LEDMAP, whose arguments are LAYOUT's first five rows (the keys and
// thumbs), puts those arguments in chain order
static const uint8_t layout_arg[MATRIX_ROWS][MATRIX_COLS] = LAYOUT(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74);
static const uint8_t ledmap_arg[KEY_LEDS] = LEDMAP(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57);
#define NO_KEY_LED 0xFF

// the slave half's key leds go over in two rpcs, as they don't fit one
#define KEY_LEDS_PER_SYNC 15
#define KEY_SYNCS ((RGB_LEDMAP_PER_HALF + KEY_LEDS_PER_SYNC - 1) / KEY_LEDS_PER_SYNC)
typedef struct PACKED {
    uint8_t first; // the half's led this part starts at, 0 for the half's first
    uint8_t leds[KEY_LEDS_PER_SYNC][2]; // h, s; past the half's last led, unused
} app_key_sync_t;
_Static_assert(sizeof(app_key_sync_t) <= RPC_M2S_BUFFER_SIZE, "app_key_sync_t doesn't fit the split rpc buffer");

// what both halves show; the master syncs it to the slave
typedef struct PACKED {
    uint16_t generation; // counts swaps on the master, so the display can tell a new profile from the old one
    bool     active;     // _APP is on
    uint8_t  colour[2];  // h, s
    char     label[APP_PROFILE_LABEL_LEN];
    uint8_t  dpad[RGB_DPAD_COUNT * 2][2]; // h, s per dpad led, left half's first
} app_view_t;
_Static_assert(sizeof(app_view_t) <= RPC_M2S_BUFFER_SIZE, "app_view_t doesn't fit the split rpc buffer");

// the slave half's encoder colours, and its wing panel's (5.29.0), synced alongside the view (both don't fit one rpc)
typedef struct PACKED {
    uint16_t generation; // the view's, so the slave can tell which profile these belong to
    uint8_t  leds[ENCODERS_PER_HALF][APP_ENC_LEDS][2]; // h, s
    uint8_t  panel[APP_PANEL_LEDS / 2][2];              // h, s: the logo, its surround
} app_enc_sync_t;
_Static_assert(sizeof(app_enc_sync_t) <= RPC_M2S_BUFFER_SIZE, "app_enc_sync_t doesn't fit the split rpc buffer");

typedef struct {
    uint16_t   keys[SLOT_KEYS_END];
    uint16_t   encoders[NUM_ENCODERS * NUM_DIRECTIONS];
    uint8_t    encoder_leds[NUM_ENCODERS][APP_ENC_LEDS][2]; // h, s: still, ccw, cw; the slave fills in only its half's
    uint8_t    key_leds[KEY_LEDS][2];                       // h, s, in chain order; the slave fills in only its half's
    uint8_t    panel[APP_PANEL_LEDS][2];                    // h, s, slot order (5.29.0); the slave fills in only its half's
    led_anim_t anim_table[APP_ANIMS_MAX];                   // the profile's animations (5.32.0); effect 0 unused
    uint8_t    key_anims[KEY_LEDS];                         // an entry + 1, 0 none, chain order; the slave only its half's
    uint8_t    dpad_anims[RGB_DPAD_COUNT * 2];              // likewise, DPADMAP's order
    uint8_t    layer_anim[2];                               // the profile's own: an entry + 1 (0 none), its targets
    uint8_t    enc_anims[NUM_ENCODERS];                     // each encoder's still animation, an entry + 1 (5.33.0)
    uint8_t    enc_turns[NUM_ENCODERS];                     // its turn style, LED_ANIM_TURN_*, 0 none
    uint16_t   trackball[TB_FIELDS];                        // each field or TB_UNSET (5.37.0); the master's only
    uint8_t    key_haptic[SLOT_KEYS_END][HAPTIC_CELL_FIELDS]; // effect, when; HAPTIC_NONE unset (5.39.0); the master's only
    uint8_t    enc_haptic[NUM_ENCODERS * NUM_DIRECTIONS];      // each turn's effect, slot order
    uint8_t    haptic[HAPTIC_LAYER_FIELDS];                    // the profile's own, as a layer's
    app_view_t view;
} app_profile_t;

// the slave half's animations: the table, its half's key and dpad leds' and the profile's own, sent in parts
typedef struct PACKED {
    led_anim_t table[APP_ANIMS_MAX];
    uint8_t    keys[RGB_LEDMAP_PER_HALF];
    uint8_t    dpad[RGB_DPAD_COUNT];
    uint8_t    layer[2];
    uint8_t    enc_anims[NUM_ENCODERS]; // all of them: small enough
    uint8_t    enc_turns[NUM_ENCODERS];
} app_anim_blob_t;
#define ANIM_SYNC_BYTES 27 // one less than fits, so the message is a size app_key_sync_t isn't: both go on RPC_ID_USER_APP_KEY_SYNC (qmk's 32 transaction ids are all used)
#define ANIM_SYNCS ((sizeof(app_anim_blob_t) + ANIM_SYNC_BYTES - 1) / ANIM_SYNC_BYTES)
typedef struct PACKED {
    uint16_t generation; // the view's
    uint8_t  part;
    uint8_t  data[ANIM_SYNC_BYTES];
} app_anim_sync_t;
_Static_assert(sizeof(app_anim_sync_t) <= RPC_M2S_BUFFER_SIZE, "app_anim_sync_t doesn't fit the split rpc buffer");
_Static_assert(sizeof(app_anim_sync_t) != sizeof(app_key_sync_t), "app_anim_sync_t is told from app_key_sync_t by its size");

static app_profile_t live;   // both halves; the slave only fills in view
static app_profile_t staged; // master: the one being received, then waiting for keys up

static struct {
    uint16_t generation; // the host's, echoed in the ack
    uint8_t  count;
    uint8_t  ignored; // entries with a slot or type this firmware doesn't know
    bool     begun;   // a begin arrived and its commit hasn't
    bool     ready;   // committed and complete, waiting for every key to be up
    uint8_t  received[256 / 8];
} stage;

static app_view_t    incoming; // slave: the master's latest, copied in on the serial thread
static volatile bool incoming_ready;
static app_enc_sync_t incoming_enc;
static volatile bool  incoming_enc_ready;
static app_key_sync_t incoming_keys[KEY_SYNCS];
static volatile bool  incoming_keys_ready[KEY_SYNCS];
static app_anim_sync_t incoming_anims[ANIM_SYNCS];
static volatile bool   incoming_anims_ready[ANIM_SYNCS];

static void clear_profile(app_profile_t *p) {
    for (uint16_t i = 0; i < SLOT_KEYS_END; i++) {
        p->keys[i] = KC_TRNS;
    }
    for (uint8_t i = 0; i < NUM_ENCODERS * NUM_DIRECTIONS; i++) {
        p->encoders[i] = KC_TRNS;
    }
    memset(&p->view, 0, sizeof(p->view));
    memset(p->view.colour, NO_COLOUR, sizeof(p->view.colour));
    memset(p->view.dpad, NO_COLOUR, sizeof(p->view.dpad));
    memset(p->panel, NO_COLOUR, sizeof(p->panel));
    memset(p->encoder_leds, NO_COLOUR, sizeof(p->encoder_leds));
    memset(p->key_leds, NO_COLOUR, sizeof(p->key_leds));
    memset(p->anim_table, 0, sizeof(p->anim_table));
    memset(p->key_anims, 0, sizeof(p->key_anims));
    memset(p->dpad_anims, 0, sizeof(p->dpad_anims));
    memset(p->layer_anim, 0, sizeof(p->layer_anim));
    memset(p->enc_anims, 0, sizeof(p->enc_anims));
    memset(p->enc_turns, 0, sizeof(p->enc_turns));
    for (uint8_t i = 0; i < TB_FIELDS; i++) {
        p->trackball[i] = TB_UNSET;
    }
    memset(p->key_haptic, HAPTIC_NONE, sizeof(p->key_haptic));
    memset(p->enc_haptic, HAPTIC_NONE, sizeof(p->enc_haptic));
    memset(p->haptic, HAPTIC_NONE, sizeof(p->haptic));
}

static uint8_t key_led_for_slot(uint8_t slot);

// an animation entry (ENTRY_ANIM, ENTRY_ANIM_COLOURS, ENTRY_ANIM_USE) into the staged profile; false if it can't be used
static bool stage_anim(const uint8_t *e) {
    const uint8_t slot = e[0], entry = e[2];
    const bool    encoder_slot = slot >= SLOT_ENCODER_LED_FIRST && slot < SLOT_ENCODER_LED_END;
    if (e[1] == ENTRY_ENCODER_TURN) {
        if (!encoder_slot || entry == 0 || entry > LED_ANIM_TURN_METER) return false;
        staged.enc_turns[slot - SLOT_ENCODER_LED_FIRST] = entry;
        return true;
    }
    if (entry >= APP_ANIMS_MAX) return false;
    if (e[1] == ENTRY_ANIM_USE && encoder_slot) {
        staged.enc_anims[slot - SLOT_ENCODER_LED_FIRST] = entry + 1;
        return true;
    }
    if (e[1] == ENTRY_ANIM || e[1] == ENTRY_ANIM_COLOURS) {
        if (slot != SLOT_ANIM_TABLE) return false;
        led_anim_t *a = &staged.anim_table[entry];
        if (e[1] == ENTRY_ANIM_COLOURS) {
            a->h = e[3], a->s = e[4], a->h2 = e[5], a->s2 = e[6];
            return true;
        }
        const uint16_t period = (uint16_t)e[6] << 8 | e[7];
        if (e[3] < LED_ANIM_BREATHE || e[3] >= LED_ANIM_EFFECTS || e[4] > 100 || period == 0) return false;
        a->effect = e[3], a->depth = e[4], a->flags = e[5], a->period = period;
        return true;
    }
    if (slot == SLOT_PROFILE_ANIM) {
        if (e[3] == 0 || e[3] > LED_ANIM_TARGETS) return false;
        staged.layer_anim[0] = entry + 1;
        staged.layer_anim[1] = e[3];
        return true;
    }
    if (slot >= SLOT_KEYS_END) return false;
    const uint8_t key_led = key_led_for_slot(slot);
    if (key_led != NO_KEY_LED) {
        staged.key_anims[key_led] = entry + 1;
        return true;
    }
    const uint8_t row = slot / MATRIX_COLS;
    const uint8_t led = dpad_led_for_col[slot % MATRIX_COLS];
    if ((row != DPAD_ROW_LEFT && row != DPAD_ROW_RIGHT) || led == DPAD_NO_LED) return false;
    staged.dpad_anims[(row == DPAD_ROW_RIGHT ? RGB_DPAD_COUNT : 0) + led] = entry + 1;
    return true;
}

// a key's led in chain order, or NO_KEY_LED for a key without one (the paddles and dpads)
static uint8_t key_led_for_slot(uint8_t slot) {
    const uint8_t arg = layout_arg[slot / MATRIX_COLS][slot % MATRIX_COLS];
    if (arg == 0) {
        return NO_KEY_LED;
    }
    for (uint8_t i = 0; i < KEY_LEDS; i++) {
        if (ledmap_arg[i] == arg - 1) {
            return i;
        }
    }
    return NO_KEY_LED;
}

static void send_ack(uint16_t generation, uint8_t status, uint8_t ignored) {
    uint8_t data[32] = {0};
    data[0]          = (uint8_t)(PRODUCT_ID >> 8);
    data[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    data[2]          = _PROFILE;
    data[3]          = PROFILE_ACK;
    data[4]          = generation >> 8;
    data[5]          = generation & 0xFF;
    data[6]          = status;
    data[7]          = PROTOCOL_VERSION;
    data[8]          = ignored;
    raw_hid_send(data, sizeof(data));
}

// master: the matrix holds both halves' keys
static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) {
            return true;
        }
    }
    return false;
}

// an ENTRY_HAPTIC into the staged profile; false if it can't be used (or haptics aren't built in)
static bool stage_haptic(const uint8_t *e) {
#if defined(HAPTIC_ENABLE)
    const uint8_t slot = e[0], a = e[2], b = e[3];
    const bool    effect_ok = a == HAPTIC_NONE || a < DRV2605L_EFFECT_COUNT;
    if (slot < SLOT_KEYS_END) {
        if (!effect_ok || (b != HAPTIC_NONE && b >= HAPTIC_WHENS)) return false;
        staged.key_haptic[slot][HAPTIC_CELL_EFFECT] = a;
        staged.key_haptic[slot][HAPTIC_CELL_WHEN]   = b;
        return true;
    }
    if (slot >= SLOT_ENCODER_FIRST && slot < SLOT_ENCODER_END) {
        if (!effect_ok) return false;
        staged.enc_haptic[slot - SLOT_ENCODER_FIRST] = a;
        return true;
    }
    if (slot == SLOT_PROFILE_HAPTIC && a < HAPTIC_LAYER_FIELDS) {
        if (b != HAPTIC_NONE && b >= (a == HAPTIC_LAYER_WHEN ? HAPTIC_WHENS : DRV2605L_EFFECT_COUNT)) return false;
        staged.haptic[a] = b;
        return true;
    }
#endif
    (void)e;
    return false;
}

// one 8-byte entry into the staged profile; false if this firmware can't use it
static bool stage_entry(const uint8_t *e) {
    const uint8_t  slot    = e[0];
    const uint16_t keycode = (uint16_t)e[2] << 8 | e[3];
    if (e[1] == ENTRY_ANIM || e[1] == ENTRY_ANIM_COLOURS || e[1] == ENTRY_ANIM_USE || e[1] == ENTRY_ENCODER_TURN) {
        return stage_anim(e);
    }
    if (e[1] == ENTRY_TRACKBALL) {
        const uint8_t  part = e[2], sub = e[3];
        const uint16_t value = (uint16_t)e[4] << 8 | e[5];
        if (slot != SLOT_PROFILE_TRACKBALL || part >= TB_INDEXES) return false;
        if (sub >= (part == TB_AUTOMOUSE ? TB_AUTOMOUSE_FIELDS : TB_BALL_FIELDS)) return false;
        const uint8_t field = TB_FIELD(part, sub);
        if (!tb_valid(field, value)) return false;
        staged.trackball[field] = value;
        return true;
    }
    if (e[1] == ENTRY_HAPTIC) {
        return stage_haptic(e);
    }
    if (e[1] != ENTRY_KEYCODE) {
        return false;
    }
    if (slot < SLOT_KEYS_END) {
        staged.keys[slot] = keycode;
        const uint8_t key_led = key_led_for_slot(slot);
        if (key_led != NO_KEY_LED) {
            staged.key_leds[key_led][0] = e[6];
            staged.key_leds[key_led][1] = e[7];
            return true;
        }
        const uint8_t row = slot / MATRIX_COLS;
        const uint8_t led = dpad_led_for_col[slot % MATRIX_COLS];
        if ((row == DPAD_ROW_LEFT || row == DPAD_ROW_RIGHT) && led != DPAD_NO_LED) {
            const uint8_t index            = (row == DPAD_ROW_RIGHT ? RGB_DPAD_COUNT : 0) + led;
            staged.view.dpad[index][0] = e[6];
            staged.view.dpad[index][1] = e[7];
        }
        return true;
    }
    if (slot >= SLOT_ENCODER_FIRST && slot < SLOT_ENCODER_END) {
        // a direction's led is that turn's colour (encoder_leds.c), ccw then cw as in the slot order
        const uint8_t index = slot - SLOT_ENCODER_FIRST;
        staged.encoders[index] = keycode;
        uint8_t *led = staged.encoder_leds[index / NUM_DIRECTIONS][index % NUM_DIRECTIONS ? APP_ENC_LED_CW : APP_ENC_LED_CCW];
        led[0]       = e[6];
        led[1]       = e[7];
        return true;
    }
    if (slot >= SLOT_ENCODER_LED_FIRST && slot < SLOT_ENCODER_LED_END) {
        // the encoder's still colour; its keycode means nothing
        uint8_t *led = staged.encoder_leds[slot - SLOT_ENCODER_LED_FIRST][APP_ENC_LED_STILL];
        led[0]       = e[6];
        led[1]       = e[7];
        return true;
    }
    if (slot >= SLOT_PANEL_FIRST && slot < SLOT_PANEL_END) {
        // a wing panel part's colour; its keycode means nothing. the slave gets its half's with the encoder colours
        staged.panel[slot - SLOT_PANEL_FIRST][0] = e[6];
        staged.panel[slot - SLOT_PANEL_FIRST][1] = e[7];
        return true;
    }
    return false;
}

// master: the staged profile goes live, if every key is up. _APP is on while the profile has a label or any entry
static bool try_apply(void) {
    if (!stage.ready || any_key_down()) {
        return false;
    }
    stage.ready                 = false;
    const uint16_t generation   = live.view.generation + 1;
    memcpy(&live, &staged, sizeof(live));
    live.view.generation = generation;

    const layer_state_t app_bit = (layer_state_t)1 << _APP;
    if (live.view.active != layer_state_is(_APP)) {
        layer_state_set(live.view.active ? layer_state | app_bit : layer_state & ~app_bit); // wled follows the layer change
    } else if (live.view.active) {
        send_wled_layer(layer_state); // same layer, maybe a new colour
    }
    pointing_layers_changed(); // the profile's trackball, at _APP's place (a layer change above has done it too)
    return true;
}

static void receive_begin(const uint8_t *data, uint16_t generation) {
    if (data[6] != PROTOCOL_VERSION) {
        stage.begun = false;
        send_ack(generation, ACK_UNSUPPORTED, 0);
        return;
    }
    clear_profile(&staged);
    memset(&stage, 0, sizeof(stage));
    stage.generation = generation;
    stage.count      = data[7];
    stage.begun      = true;
    staged.view.colour[0] = data[8];
    staged.view.colour[1] = data[9];
    memcpy(staged.view.label, &data[12], APP_PROFILE_LABEL_LEN);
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
        if (!stage_entry(&data[8 + i * ENTRY_SIZE])) {
            stage.ignored++;
        }
    }
}

static void receive_commit(const uint8_t *data, uint16_t generation) {
    bool complete = stage.begun && generation == stage.generation && data[6] == stage.count;
    for (uint16_t i = 0; complete && i < stage.count; i++) {
        complete = stage.received[i / 8] & (1 << (i % 8));
    }
    if (!complete) {
        send_ack(generation, ACK_INCOMPLETE, 0);
        return;
    }
    stage.begun             = false;
    stage.ready             = true;
    staged.view.active      = stage.count > 0 || staged.view.label[0] != '\0';
    send_ack(generation, try_apply() ? ACK_APPLIED : ACK_STAGED, stage.ignored);
}

// the host asks for one custom keycode at a time by index (the keymap's, then the keyboard's); the reply carries the count, so it knows when to stop. an
// index past the end gets the count and an empty name
static void reply_keycode(const uint8_t *data) {
    const uint8_t index  = data[6];
    uint8_t       out[32] = {0};
    out[0]                = (uint8_t)(PRODUCT_ID >> 8);
    out[1]                = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]                = _PROFILE;
    out[3]                = PROFILE_KEYCODE;
    out[4]                = data[4]; // the request's id, echoed
    out[5]                = data[5];
    out[6]                = index;
    out[7]                = KEYCODE_NAME_COUNT;
    if (index < KEYCODE_NAME_COUNT) {
        uint16_t    keycode;
        const char *name;
        if (index < ARRAY_SIZE(custom_keycode_names)) {
            keycode = SAFE_RANGE + index;
            name    = custom_keycode_names[index];
        } else {
            keycode = board_keycodes[index - ARRAY_SIZE(custom_keycode_names)].keycode;
            name    = board_keycodes[index - ARRAY_SIZE(custom_keycode_names)].name;
        }
        out[8] = keycode >> 8;
        out[9] = keycode & 0xFF;
        // NUL-padded; a name that fills the field isn't NUL-terminated
        memcpy(&out[KEYCODE_NAME_OFFSET], name, MIN(strlen(name), sizeof(out) - KEYCODE_NAME_OFFSET));
    }
    raw_hid_send(out, sizeof(out));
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
        case PROFILE_KEYCODE:
            reply_keycode(data);
            break;
        default:
            break;
    }
}

// slave, on the serial thread mid-transaction: only copies; app_profile_task takes it
static void app_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(incoming)) {
        memcpy(&incoming, in_data, sizeof(incoming));
        incoming_ready = true;
    }
}

// slave, on the serial thread mid-transaction: only copies; app_profile_task takes it
static void app_enc_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(incoming_enc)) {
        memcpy(&incoming_enc, in_data, sizeof(incoming_enc));
        incoming_enc_ready = true;
    }
}

// slave, on the serial thread mid-transaction: only copies; app_profile_task takes it
static void app_anim_sync_handler(uint8_t in_len, const void *in_data);
static void app_key_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(app_anim_sync_t)) {
        app_anim_sync_handler(in_len, in_data);
        return;
    }
    if (in_len != sizeof(app_key_sync_t)) {
        return;
    }
    const uint8_t part = ((const app_key_sync_t *)in_data)->first / KEY_LEDS_PER_SYNC;
    if (part < KEY_SYNCS) {
        memcpy(&incoming_keys[part], in_data, sizeof(app_key_sync_t));
        incoming_keys_ready[part] = true;
    }
}

// slave, on the serial thread mid-transaction (app_key_sync_handler's, by size): only copies; app_profile_task takes it
static void app_anim_sync_handler(uint8_t in_len, const void *in_data) {
    const uint8_t part = ((const app_anim_sync_t *)in_data)->part;
    if (part < ANIM_SYNCS) {
        memcpy(&incoming_anims[part], in_data, sizeof(app_anim_sync_t));
        incoming_anims_ready[part] = true;
    }
}

// whether the live profile animates anything
static bool has_anims(void) {
    for (uint8_t i = 0; i < APP_ANIMS_MAX; i++) {
        if (live.anim_table[i].effect) return true;
    }
    return false;
}

// this half's first key led in chain order
static uint8_t half_first_key_led(bool left) {
    return left ? 0 : RGB_LEDMAP_PER_HALF;
}

// the first encoder index on the half that isn't this one
static uint8_t other_half_first_encoder(void) {
    return is_keyboard_left() ? NUM_ENCODERS_LEFT : 0;
}

// master: the view, then the slave half's encoder colours, key colours, and (when the profile has any, or it just
// changed) its animations; false if any didn't go
static bool send_sync(bool changed) {
    if (!transaction_rpc_send(RPC_ID_USER_APP_SYNC, sizeof(live.view), &live.view)) {
        return false;
    }
    app_enc_sync_t enc = {.generation = live.view.generation};
    memcpy(enc.leds, live.encoder_leds[other_half_first_encoder()], sizeof(enc.leds));
    memcpy(enc.panel, live.panel[is_keyboard_left() ? APP_PANEL_LEDS / 2 : 0], sizeof(enc.panel));
    if (!transaction_rpc_send(RPC_ID_USER_APP_ENC_SYNC, sizeof(enc), &enc)) {
        return false;
    }
    const uint8_t first = half_first_key_led(!is_keyboard_left());
    for (uint8_t part = 0; part < KEY_SYNCS; part++) {
        app_key_sync_t keys = {.first = part * KEY_LEDS_PER_SYNC};
        memset(keys.leds, NO_COLOUR, sizeof(keys.leds));
        memcpy(keys.leds, live.key_leds[first + keys.first], MIN(KEY_LEDS_PER_SYNC, RGB_LEDMAP_PER_HALF - keys.first) * 2);
        if (!transaction_rpc_send(RPC_ID_USER_APP_KEY_SYNC, sizeof(keys), &keys)) {
            return false;
        }
    }
    if (!changed && !has_anims()) {
        return true;
    }
    app_anim_blob_t blob;
    memcpy(blob.table, live.anim_table, sizeof(blob.table));
    memcpy(blob.keys, &live.key_anims[first], sizeof(blob.keys));
    memcpy(blob.dpad, &live.dpad_anims[is_keyboard_left() ? RGB_DPAD_COUNT : 0], sizeof(blob.dpad));
    memcpy(blob.layer, live.layer_anim, sizeof(blob.layer));
    memcpy(blob.enc_anims, live.enc_anims, sizeof(blob.enc_anims));
    memcpy(blob.enc_turns, live.enc_turns, sizeof(blob.enc_turns));
    for (uint8_t part = 0; part < ANIM_SYNCS; part++) {
        app_anim_sync_t msg = {.generation = live.view.generation, .part = part};
        const uint16_t  at  = part * ANIM_SYNC_BYTES;
        memcpy(msg.data, (const uint8_t *)&blob + at, MIN(ANIM_SYNC_BYTES, sizeof(blob) - at));
        if (!transaction_rpc_send(RPC_ID_USER_APP_KEY_SYNC, sizeof(msg), &msg)) {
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
    transaction_register_rpc(RPC_ID_USER_APP_ENC_SYNC, app_enc_sync_handler);
    transaction_register_rpc(RPC_ID_USER_APP_KEY_SYNC, app_key_sync_handler);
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
        if (incoming_enc_ready) {
            incoming_enc_ready = false;
            // this half's encoders: the master sent the half that isn't its own
            const uint8_t first = is_keyboard_left() ? 0 : NUM_ENCODERS_LEFT;
            memcpy(live.encoder_leds[first], incoming_enc.leds, sizeof(incoming_enc.leds));
            memcpy(live.panel[is_keyboard_left() ? 0 : APP_PANEL_LEDS / 2], incoming_enc.panel, sizeof(incoming_enc.panel));
        }
        // this half's key leds, likewise
        const uint8_t first = half_first_key_led(is_keyboard_left());
        for (uint8_t part = 0; part < KEY_SYNCS; part++) {
            if (incoming_keys_ready[part]) {
                incoming_keys_ready[part] = false;
                const uint8_t at          = incoming_keys[part].first;
                memcpy(live.key_leds[first + at], incoming_keys[part].leds, MIN(KEY_LEDS_PER_SYNC, RGB_LEDMAP_PER_HALF - at) * 2);
            }
        }
        // the animations, once every part of one generation is in
        bool all = true;
        for (uint8_t part = 0; part < ANIM_SYNCS; part++) {
            all = all && incoming_anims_ready[part] && incoming_anims[part].generation == incoming_anims[0].generation;
        }
        if (all) {
            app_anim_blob_t blob;
            for (uint8_t part = 0; part < ANIM_SYNCS; part++) {
                incoming_anims_ready[part] = false;
                const uint16_t at          = part * ANIM_SYNC_BYTES;
                memcpy((uint8_t *)&blob + at, incoming_anims[part].data, MIN(ANIM_SYNC_BYTES, sizeof(blob) - at));
            }
            memcpy(live.anim_table, blob.table, sizeof(blob.table));
            memcpy(&live.key_anims[first], blob.keys, sizeof(blob.keys));
            memcpy(&live.dpad_anims[is_keyboard_left() ? 0 : RGB_DPAD_COUNT], blob.dpad, sizeof(blob.dpad));
            memcpy(live.layer_anim, blob.layer, sizeof(blob.layer));
            memcpy(live.enc_anims, blob.enc_anims, sizeof(blob.enc_anims));
            memcpy(live.enc_turns, blob.enc_turns, sizeof(blob.enc_turns));
        }
    }
}

// an entry of the live profile's table, or NULL
static const led_anim_t *app_anim(uint8_t cell) {
    if (!live.view.active || cell == 0 || cell > APP_ANIMS_MAX || !led_anim_valid(&live.anim_table[cell - 1])) return NULL;
    return &live.anim_table[cell - 1];
}

const led_anim_t *app_profile_led_anim(bool dpad, uint16_t index) {
    if (dpad ? index >= RGB_DPAD_COUNT * 2 : index >= KEY_LEDS) return NULL;
    return app_anim(dpad ? live.dpad_anims[index] : live.key_anims[index]);
}

bool app_profile_trackball(uint8_t field, uint16_t *value) {
    if (field >= TB_FIELDS || live.trackball[field] == TB_UNSET) return false;
    *value = live.trackball[field];
    return true;
}

const led_anim_t *app_profile_encoder_anim(uint8_t encoder, uint8_t *turn) {
    *turn = 0;
    if (!live.view.active || encoder >= NUM_ENCODERS) return NULL;
    *turn = live.enc_turns[encoder];
    return app_anim(live.enc_anims[encoder]);
}

const led_anim_t *app_profile_anim(uint8_t target) {
    return live.layer_anim[1] & target ? app_anim(live.layer_anim[0]) : NULL;
}

uint16_t app_profile_generation(void) {
    return live.view.generation;
}

const char *app_profile_label(void) {
    static char label[APP_PROFILE_LABEL_LEN + 1];
    memcpy(label, live.view.label, APP_PROFILE_LABEL_LEN);
    label[APP_PROFILE_LABEL_LEN] = '\0';
    return label;
}

bool app_profile_colour(hsv_t *hsv) {
    if (!live.view.active || (live.view.colour[0] == NO_COLOUR && live.view.colour[1] == NO_COLOUR)) {
        return false;
    }
    *hsv = (hsv_t){live.view.colour[0], live.view.colour[1], 255};
    return true;
}

bool app_profile_dpad_colour(uint8_t index, uint8_t *h, uint8_t *s) {
    if (!live.view.active || index >= RGB_DPAD_COUNT * 2) {
        return false;
    }
    *h = live.view.dpad[index][0];
    *s = live.view.dpad[index][1];
    return !(*h == NO_COLOUR && *s == NO_COLOUR);
}

bool app_profile_panel_colour(uint8_t half, uint8_t part, uint8_t *h, uint8_t *s) {
    if (!live.view.active || half > 1 || part > 1) {
        return false;
    }
    *h = live.panel[half * 2 + part][0];
    *s = live.panel[half * 2 + part][1];
    return !(*h == NO_COLOUR && *s == NO_COLOUR);
}

bool app_profile_key_colour(uint8_t index, uint8_t *h, uint8_t *s) {
    if (!live.view.active || index >= KEY_LEDS) {
        return false;
    }
    *h = live.key_leds[index][0];
    *s = live.key_leds[index][1];
    return !(*h == NO_COLOUR && *s == NO_COLOUR);
}

bool app_profile_encoder_colour(uint8_t encoder, uint8_t which, hsv_t *hsv) {
    if (!live.view.active || encoder >= NUM_ENCODERS || which >= APP_ENC_LEDS) {
        return false;
    }
    const uint8_t *led = live.encoder_leds[encoder][which];
    if (led[0] == NO_COLOUR && led[1] == NO_COLOUR) {
        return false;
    }
    *hsv = (hsv_t){led[0], led[1], 255};
    return true;
}

// _APP's keycodes come from the live profile; every other layer from the layers overlay where it sets the key, else as
// qmk core looks it up (keymap_common.c)
static uint16_t key_to_keycode(uint8_t layer, keypos_t key) {
    if (layer == _APP) {
        if (key.row < MATRIX_ROWS && key.col < MATRIX_COLS) {
            return live.keys[key.row * MATRIX_COLS + key.col];
        }
        if ((key.row == KEYLOC_ENCODER_CW || key.row == KEYLOC_ENCODER_CCW) && key.col < NUM_ENCODERS) {
            return live.encoders[key.col * NUM_DIRECTIONS + (key.row == KEYLOC_ENCODER_CW ? 1 : 0)];
        }
        return KC_TRNS;
    }
#if defined(LAYERS_OVERLAY_ENABLE)
    uint16_t overlay;
    if (layers_overlay_keycode(layer, key, &overlay)) {
        return overlay;
    }
#endif
    if (key.row < MATRIX_ROWS && key.col < MATRIX_COLS) {
        return keycode_at_keymap_location(layer, key.row, key.col);
    }
#ifdef ENCODER_MAP_ENABLE
    else if (key.row == KEYLOC_ENCODER_CW && key.col < NUM_ENCODERS) {
        return keycode_at_encodermap_location(layer, key.col, true);
    } else if (key.row == KEYLOC_ENCODER_CCW && key.col < NUM_ENCODERS) {
        return keycode_at_encodermap_location(layer, key.col, false);
    }
#endif // ENCODER_MAP_ENABLE
#ifdef DIP_SWITCH_MAP_ENABLE
    else if (key.row == KEYLOC_DIP_SWITCH_ON && key.col < NUM_DIP_SWITCHES) {
        return keycode_at_dip_switch_map_location(key.col, true);
    } else if (key.row == KEYLOC_DIP_SWITCH_OFF && key.col < NUM_DIP_SWITCHES) {
        return keycode_at_dip_switch_map_location(key.col, false);
    }
#endif // DIP_SWITCH_MAP_ENABLE
    return KC_NO;
}

// a custom tap / hold, wherever it came from, as the tap dance qmk runs it (custom_keycodes.c)
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) {
    return custom_keycodes_translate(key_to_keycode(layer, key));
}

// the live profile's haptic cell for a key (HAPTIC_CELL_*) or an encoder turn's effect, and its own field (enum
// haptic_device, or HAPTIC_LAYER_WHEN); HAPTIC_NONE when it leaves them to the layers below (5.39.0)
uint8_t app_profile_key_haptic(keypos_t key, uint8_t field) {
    const uint16_t slot = key.row * MATRIX_COLS + key.col;
    return slot < SLOT_KEYS_END && field < HAPTIC_CELL_FIELDS ? live.key_haptic[slot][field] : HAPTIC_NONE;
}

uint8_t app_profile_encoder_haptic(uint8_t encoder, uint8_t direction) {
    return encoder < NUM_ENCODERS && direction < NUM_DIRECTIONS ? live.enc_haptic[encoder * NUM_DIRECTIONS + direction] : HAPTIC_NONE;
}

uint8_t app_profile_haptic(uint8_t field) {
    return field < HAPTIC_LAYER_FIELDS ? live.haptic[field] : HAPTIC_NONE;
}
