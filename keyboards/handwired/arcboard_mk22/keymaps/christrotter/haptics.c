// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from keymap.c. the drv2605l's power, init and calibration abort are hardware, so they're in arcboard_mk22.c;
// this is the keymap's choice of effect for each device (enum haptic_device), and which half's motor plays it.
// haptics.md lists the settings worth trying.

#include "drv2605l.h"
#include "transactions.h"
#include "haptic_names.h"

#define HAPTICS_NONE 0xFF // no buzz waiting

static const uint8_t haptics_defaults[HAPTIC_DEVICE_COUNT] = {
    [HAPTIC_RING] = HAPTIC_RING_EFFECT, [HAPTIC_TOP_UPPER] = HAPTIC_TOP_UPPER_EFFECT, [HAPTIC_TOP_LOWER] = HAPTIC_TOP_LOWER_EFFECT, [HAPTIC_KEYS] = HAPTIC_KEYS_EFFECT,
};
static uint8_t          haptics_effects[HAPTIC_DEVICE_COUNT];   // in use: the master's own, the slave's from the ui sync
static uint8_t          haptics_saved[HAPTIC_DEVICE_COUNT];     // what this half's eeprom holds, resolved, so a default isn't written back
static uint8_t          haptics_remote   = HAPTICS_NONE;        // master: an effect for the other half's motor, sent by haptics_task
static volatile uint8_t haptics_received = HAPTICS_NONE;        // slave: an effect from the master, played by haptics_task

// slave, on the serial thread: only keeps the effect; the i2c write happens in haptics_task
static void haptics_play_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == 1) {
        haptics_received = *(const uint8_t *)in_data;
    }
}

static void haptics_post_init(void) {
    // the default only applies on an eeprom reset, so the saved value would win otherwise. writes eeprom only on a change
    haptic_set_feedback(HAPTIC_DEFAULT_FEEDBACK);

    user_eeprom_t eeprom;
    eeconfig_read_user_datablock_field(eeprom, haptic_effect);
    for (uint8_t i = 0; i < HAPTIC_DEVICE_COUNT; i++) {
        const uint8_t stored = eeprom.haptic_effect[i];
        haptics_effects[i] = haptics_saved[i] = stored && stored <= DRV2605L_EFFECT_COUNT ? stored - 1 : haptics_defaults[i];
    }
    transaction_register_rpc(RPC_ID_USER_HAPTIC_PLAY, haptics_play_handler);
}

// the effect a device plays now
static uint8_t haptics_effect(enum haptic_device device) {
    return device < HAPTIC_DEVICE_COUNT ? haptics_effects[device] : DRV2605L_EFFECT_CLEAR_SEQUENCE;
}

#if defined(QUANTUM_PAINTER_ENABLE) // the config screen and the ui sync are these functions' only callers
// an effect's name for the config screen, 16 characters at most
static const char *haptics_effect_name(uint8_t effect) {
    return effect < DRV2605L_EFFECT_COUNT ? haptic_effect_names[effect] : "?";
}

// master: every device's effect, for the ui sync
static void haptics_get_effects(uint8_t effects[HAPTIC_DEVICE_COUNT]) {
    memcpy(effects, haptics_effects, sizeof(haptics_effects));
}

// slave: the master's effects, from the ui sync (on the main loop), so this half shows and saves them too
static void haptics_set_effects(const uint8_t effects[HAPTIC_DEVICE_COUNT]) {
    for (uint8_t i = 0; i < HAPTIC_DEVICE_COUNT; i++) {
        if (effects[i] < DRV2605L_EFFECT_COUNT) haptics_effects[i] = effects[i]; // a master on another build may send anything
    }
}
#endif

enum haptics_side { HAPTICS_LEFT, HAPTICS_RIGHT, HAPTICS_BOTH };

// plays an effect on one half's motor or both. the other half's goes over our own rpc rather than core's split haptic
// sync: the slave's end of that calls haptic_set_mode(), which writes its eeprom whenever the effect differs from the
// last one, i.e. on every switch between devices with different effects
static void haptics_play(enum haptics_side side, uint8_t effect) {
    if (effect == DRV2605L_EFFECT_CLEAR_SEQUENCE || effect >= DRV2605L_EFFECT_COUNT) return;
    const bool here = side == HAPTICS_BOTH || (side == HAPTICS_LEFT) == is_keyboard_left();
    if (here) drv2605l_pulse(effect);
    if (side == HAPTICS_BOTH || !here) haptics_remote = effect; // a newer one replaces one not yet sent
}

#if defined(QUANTUM_PAINTER_ENABLE) // the config screen's
// master: moves a device's effect through the library, round in either direction, and plays it on both halves as a preview
static void haptics_step_effect(enum haptic_device device, int8_t step) {
    if (device >= HAPTIC_DEVICE_COUNT) return;
    haptics_effects[device] = (haptics_effects[device] + DRV2605L_EFFECT_COUNT + step) % DRV2605L_EFFECT_COUNT;
    if (haptic_get_enable()) haptics_play(HAPTICS_BOTH, haptics_effects[device]);
}
#endif

// both halves, every pass: saves a changed effect, and passes a buzz between the halves. cheap when there's nothing to do
static void haptics_task(void) {
    for (uint8_t i = 0; i < HAPTIC_DEVICE_COUNT; i++) {
        if (haptics_saved[i] != haptics_effects[i]) {
            // only that device's byte, so the others keep following config.h until they're changed
            haptics_saved[i]       = haptics_effects[i];
            const uint8_t stored   = haptics_saved[i] + 1;
            eeconfig_update_user_datablock(&stored, offsetof(user_eeprom_t, haptic_effect) + i, sizeof(stored));
        }
    }
    if (is_keyboard_master()) {
        if (haptics_remote != HAPTICS_NONE) {
            const uint8_t effect = haptics_remote;
            haptics_remote       = HAPTICS_NONE; // not retried: a buzz that can't go now would only arrive late
            transaction_rpc_send(RPC_ID_USER_HAPTIC_PLAY, sizeof(effect), &effect);
        }
    } else if (haptics_received != HAPTICS_NONE) {
        const uint8_t effect = haptics_received;
        haptics_received     = HAPTICS_NONE;
        drv2605l_pulse(effect);
    }
}

// in a split matrix the left half's rows come first, and so do its encoders, whichever half is the master
static enum haptics_side haptics_event_side(const keyrecord_t *record) {
#if HAPTICS_PER_HALF
    if (IS_KEYEVENT(record->event)) {
        return record->event.key.row < MATRIX_ROWS_PER_HAND ? HAPTICS_LEFT : HAPTICS_RIGHT;
    }
#    if defined(ENCODER_ENABLE)
    if (IS_ENCODEREVENT(record->event)) {
        return record->event.key.col < NUM_ENCODERS_LEFT ? HAPTICS_LEFT : HAPTICS_RIGHT;
    }
#    endif
#endif
    return HAPTICS_BOTH; // combos and the like aren't tied to one half, and without HAPTICS_PER_HALF nothing is
}

// encoders by their place on the half (keyboard config.h), the same on both halves; anything else is a key
static enum haptic_device haptics_event_device(const keyrecord_t *record) {
#if defined(ENCODER_ENABLE)
    if (IS_ENCODEREVENT(record->event)) {
        uint8_t index = record->event.key.col;
        if (index >= NUM_ENCODERS_LEFT) index -= NUM_ENCODERS_LEFT;
        switch (index) {
            case ENCODER_INDEX_RING:
                return HAPTIC_RING;
            case ENCODER_INDEX_TOP_UPPER:
                return HAPTIC_TOP_UPPER;
            case ENCODER_INDEX_TOP_LOWER:
                return HAPTIC_TOP_LOWER;
        }
    }
#endif
    return HAPTIC_KEYS;
}

// a copy of core's default get_haptic_enabled_key, which this file replaces, so the NO_HAPTIC_* groups still work
static bool haptics_key_allowed(uint16_t keycode, const keyrecord_t *record) {
    switch (keycode) {
#ifdef NO_HAPTIC_MOD
        case QK_MOD_TAP ... QK_MOD_TAP_MAX:
            if (record->tap.count == 0) return false;
            break;
        case QK_LAYER_TAP_TOGGLE ... QK_LAYER_TAP_TOGGLE_MAX:
            if (record->tap.count != TAPPING_TOGGLE) return false;
            break;
        case QK_LAYER_TAP ... QK_LAYER_TAP_MAX:
            if (record->tap.count == 0) return false;
            break;
        case KC_LEFT_CTRL ... KC_RIGHT_GUI:
        case QK_MOMENTARY ... QK_MOMENTARY_MAX:
        case QK_LAYER_MOD ... QK_LAYER_MOD_MAX:
#endif
#ifdef NO_HAPTIC_ALPHA
        case KC_A ... KC_Z:
#endif
#ifdef NO_HAPTIC_PUNCTUATION
        case KC_ENTER:
        case KC_ESCAPE:
        case KC_BACKSPACE:
        case KC_SPACE:
        case KC_MINUS:
        case KC_EQUAL:
        case KC_LEFT_BRACKET:
        case KC_RIGHT_BRACKET:
        case KC_BACKSLASH:
        case KC_NONUS_HASH:
        case KC_SEMICOLON:
        case KC_QUOTE:
        case KC_GRAVE:
        case KC_COMMA:
        case KC_SLASH:
        case KC_DOT:
        case KC_NONUS_BACKSLASH:
#endif
#ifdef NO_HAPTIC_LOCKKEYS
        case KC_CAPS_LOCK:
        case KC_SCROLL_LOCK:
        case KC_NUM_LOCK:
#endif
#ifdef NO_HAPTIC_NAV
        case KC_PRINT_SCREEN:
        case KC_PAUSE:
        case KC_INSERT:
        case KC_DELETE:
        case KC_PAGE_DOWN:
        case KC_PAGE_UP:
        case KC_LEFT:
        case KC_UP:
        case KC_RIGHT:
        case KC_DOWN:
        case KC_END:
        case KC_HOME:
#endif
#ifdef NO_HAPTIC_NUMERIC
        case KC_1 ... KC_0:
#endif
            return false;
    }
    return true;
}

// core's process_haptic calls this on the master only, and only when haptics are on and the event matches the feedback
// timing, then calls haptic_play() if it returns true. playing here and returning false keeps all of that, but lets
// this pick the effect and the motor: haptic_play() would play qmk's one saved effect on both halves
bool get_haptic_enabled_key(uint16_t keycode, keyrecord_t *record) {
    if (haptics_key_allowed(keycode, record)) {
        haptics_play(haptics_event_side(record), haptics_effect(haptics_event_device(record)));
    }
    return false;
}
