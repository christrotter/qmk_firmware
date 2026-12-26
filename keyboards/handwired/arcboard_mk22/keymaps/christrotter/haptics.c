// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from keymap.c. the drv2605l's power, init and calibration abort are hardware, so they're in arcboard_mk22.c;
// this is the keymap's choice of effect for each device (enum haptic_device), and which half's motor plays it.
// haptics.md lists the settings worth trying.

#include "drv2605l.h"
#include "transactions.h"
#include "haptic_names.h"
#include "haptic_layers.h"
#include "app_profile.h"

#define HAPTICS_NONE 0xFF // no buzz waiting

static const uint8_t haptics_defaults[HAPTIC_DEVICE_COUNT] = {
    [HAPTIC_RING] = HAPTIC_RING_EFFECT, [HAPTIC_TOP_UPPER] = HAPTIC_TOP_UPPER_EFFECT, [HAPTIC_TOP_LOWER] = HAPTIC_TOP_LOWER_EFFECT, [HAPTIC_KEYS] = HAPTIC_KEYS_EFFECT,
};
static uint8_t          haptics_effects[HAPTIC_DEVICE_COUNT];   // in use: the master's own, the slave's from the ui sync
static uint8_t          haptics_saved[HAPTIC_DEVICE_COUNT];     // what this half's eeprom holds, resolved, so a default isn't written back
static uint8_t          haptics_when = HAPTIC_DEFAULT_FEEDBACK; // master: when keys buzz, past the bottom layer (HAPTIC_WHEN_*)
static uint8_t          haptics_motor = HAPTIC_DEFAULT_MOTOR;   // kb_haptic_motor_t: the master's own, the slave's from the ui sync
static uint8_t          haptics_motor_saved = HAPTIC_DEFAULT_MOTOR; // as haptics_saved
static uint8_t          haptics_remote   = HAPTICS_NONE;        // master: an effect for the other half's motor, sent by haptics_task
static volatile uint8_t haptics_received = HAPTICS_NONE;        // slave: an effect from the master, played by haptics_task

// slave, on the serial thread: only keeps the effect; the i2c write happens in haptics_task
static void haptics_play_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == 1) {
        haptics_received = *(const uint8_t *)in_data;
    }
}

static void haptics_post_init(void) {
    // core asks get_haptic_enabled_key on both press and release, and it picks which by the layers (when; T2). writes
    // eeprom only on a change
    haptic_set_feedback(HAPTIC_WHEN_BOTH);

    user_eeprom_t eeprom;
    eeconfig_read_user_datablock_field(eeprom, haptic_when);
    if (eeprom.haptic_when && eeprom.haptic_when <= HAPTIC_WHENS) haptics_when = eeprom.haptic_when - 1;
    eeconfig_read_user_datablock_field(eeprom, haptic_effect);
    for (uint8_t i = 0; i < HAPTIC_DEVICE_COUNT; i++) {
        const uint8_t stored = eeprom.haptic_effect[i];
        haptics_effects[i] = haptics_saved[i] = stored && stored <= DRV2605L_EFFECT_COUNT ? stored - 1 : haptics_defaults[i];
    }
    eeconfig_read_user_datablock_field(eeprom, haptic_motor);
    if (eeprom.haptic_motor && eeprom.haptic_motor <= KB_HAPTIC_MOTORS) haptics_motor = eeprom.haptic_motor - 1;
    haptics_motor_saved = haptics_motor;
    kb_set_haptic_motor(haptics_motor);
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

// the same two for the kind of motor. each half has its own drv2605l to set up for it
static uint8_t haptics_get_motor(void) {
    return haptics_motor;
}

static void haptics_set_motor(uint8_t motor) {
    if (motor >= KB_HAPTIC_MOTORS) return;
    haptics_motor = motor;
    kb_set_haptic_motor(motor); // nothing unless it's another one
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
    if (haptics_motor_saved != haptics_motor) {
        haptics_motor_saved        = haptics_motor;
        const user_eeprom_t eeprom = {.haptic_motor = haptics_motor + 1};
        eeconfig_update_user_datablock_field(eeprom, haptic_motor);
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

// a layers.c value (+ 1, 0 unset) as a lookup's, HAPTIC_NONE unset
static uint8_t haptics_compiled(uint8_t value) {
    return value ? value - 1 : HAPTIC_NONE;
}

// a layer's own cell for the event (a key's or an encoder turn's) and field (HAPTIC_CELL_*): the layer file's when
// it gives one (HAPTIC_NONE for one put back to ___t___), else the compiled one
static uint8_t haptics_cell(uint8_t layer, const keyrecord_t *record, uint8_t field) {
    const keypos_t key = record->event.key;
    uint8_t        value;
    if (layer == _APP) { // the app profile's (T3), not a compiled layer's
        if (IS_KEYEVENT(record->event)) return app_profile_key_haptic(key, field);
#if defined(ENCODER_ENABLE)
        if (IS_ENCODEREVENT(record->event) && field == HAPTIC_CELL_EFFECT) {
            return app_profile_encoder_haptic(key.col, key.row == KEYLOC_ENCODER_CW ? 1 : 0);
        }
#endif
        return HAPTIC_NONE;
    }
    if (IS_KEYEVENT(record->event)) {
#if defined(LAYERS_OVERLAY_ENABLE)
        if (layers_overlay_key_haptic(layer, key, field, &value)) return value;
#endif
        return haptics_compiled(key_haptics[layer][field][key.row][key.col]);
    }
#if defined(ENCODER_ENABLE)
    if (IS_ENCODEREVENT(record->event) && field == HAPTIC_CELL_EFFECT && key.col < NUM_ENCODERS) {
        const uint8_t direction = key.row == KEYLOC_ENCODER_CW ? 1 : 0;
#    if defined(LAYERS_OVERLAY_ENABLE)
        if (layers_overlay_encoder_haptic(layer, key.col, direction, &value)) return value;
#    endif
        return haptics_compiled(encoder_haptics[layer][key.col][direction]);
    }
#endif
    return HAPTIC_NONE;
}

// a layer's own field (enum haptic_device, or HAPTIC_LAYER_WHEN): the layer file's, else the compiled one
static uint8_t haptics_layer_field(uint8_t layer, uint8_t field) {
    uint8_t value;
    if (layer == _APP) return app_profile_haptic(field); // the app profile's own (T3)
#if defined(LAYERS_OVERLAY_ENABLE)
    if (layers_overlay_layer_haptic(layer, field, &value)) return value;
#endif
    (void)value;
    return haptics_compiled(layer_haptics[layer][field]);
}

// the effect and when for an event (trackball-and-haptics.md, "The model"): from the highest active layer down, the
// key's own cell, then its layer's field; the first that's set wins, effect and when apart; past the bottom layer, the
// global ones. a lookup per press or release, never per scan
static void haptics_walk(const keyrecord_t *record, enum haptic_device device, uint8_t *effect, uint8_t *when) {
    *effect                   = HAPTIC_NONE;
    *when                     = HAPTIC_NONE;
    const layer_state_t state = layer_state | default_layer_state;
    for (int8_t layer = layer_haptic_layers - 1; layer >= 0 && (*effect == HAPTIC_NONE || *when == HAPTIC_NONE); layer--) {
        if (!(state & ((layer_state_t)1 << layer)) && layer != 0) continue;
        if (*effect == HAPTIC_NONE) *effect = haptics_cell(layer, record, HAPTIC_CELL_EFFECT);
        if (*effect == HAPTIC_NONE) *effect = haptics_layer_field(layer, device);
        if (device == HAPTIC_KEYS) {
            if (*when == HAPTIC_NONE) *when = haptics_cell(layer, record, HAPTIC_CELL_WHEN);
            if (*when == HAPTIC_NONE) *when = haptics_layer_field(layer, HAPTIC_LAYER_WHEN);
        }
    }
    if (*effect == HAPTIC_NONE) *effect = haptics_effect(device);
    if (*when == HAPTIC_NONE || *when >= HAPTIC_WHENS) *when = haptics_when;
}

// core's process_haptic calls this on the master only, and only when haptics are on and the event matches the feedback
// timing, then calls haptic_play() if it returns true. playing here and returning false keeps all of that, but lets
// this pick the effect and the motor: haptic_play() would play qmk's one saved effect on both halves
bool get_haptic_enabled_key(uint16_t keycode, keyrecord_t *record) {
    const enum haptic_device device = haptics_event_device(record);
    uint8_t                  effect, when;
    haptics_walk(record, device, &effect, &when);
    if (device != HAPTIC_KEYS) when = HAPTIC_WHEN_PRESS; // an encoder's step is a tap: one buzz
    const bool pressed = record->event.pressed;
    if (when == HAPTIC_WHEN_BOTH || pressed == (when == HAPTIC_WHEN_PRESS)) {
        haptics_play(haptics_event_side(record), effect);
    }
    return false;
}

// master, from the host (_HAPTIC, trackball-and-haptics.md T2): plays an effect as the app's preview, on one half
// (0 left, 1 right) or both, while haptics are on
void haptics_preview(uint8_t effect, uint8_t half) {
    if (!haptic_get_enable() || effect >= DRV2605L_EFFECT_COUNT || half > HAPTICS_BOTH) return;
    haptics_play((enum haptics_side)half, effect);
}
