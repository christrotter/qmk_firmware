// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from keymap.c. the drv2605l's power, init and calibration abort are hardware, so they're in arcboard_mk22.c;
// this is the keymap's choice of effect for each device (enum haptic_device), and which half's motor plays it.
// haptics.md lists the settings worth trying.

#include "drv2605l.h"
#include "transactions.h"
#include "haptic_names.h"
#include "haptic_layers.h"
#include "layers_run.h"
#include "firmware.h"

#define HAPTICS_NONE 0xFF // no buzz waiting

_Static_assert(sizeof(((user_eeprom_t *)0)->haptic_drive) + sizeof(((user_eeprom_t *)0)->haptic_timing) == sizeof(((kb_haptic_t *)0)->drive), "a motor's values aren't all saved");

static const uint8_t haptics_defaults[HAPTIC_DEVICE_COUNT] = {
    [HAPTIC_RING] = HAPTIC_RING_EFFECT, [HAPTIC_TOP_UPPER] = HAPTIC_TOP_UPPER_EFFECT, [HAPTIC_TOP_LOWER] = HAPTIC_TOP_LOWER_EFFECT, [HAPTIC_KEYS] = HAPTIC_KEYS_EFFECT,
};
static uint8_t          haptics_effects[HAPTIC_DEVICE_COUNT];   // in use: the master's own, the slave's from the ui sync
static uint8_t          haptics_saved[HAPTIC_DEVICE_COUNT];     // what this half's eeprom holds, resolved, so a default isn't written back
static uint8_t          haptics_when = HAPTIC_DEFAULT_FEEDBACK; // master: when keys buzz, past the bottom layer (HAPTIC_WHEN_*)
// each half has its own drv2605l to set up, and the ui sync is full, so every effect for the other half says which motor
// to play it on. then that half is right even if it has just started
typedef struct {
    uint8_t     effect; // DRV2605L_EFFECT_CLEAR_SEQUENCE plays nothing: it's only to set the motor up
    bool        is_try; // the app tries this motor, so it isn't saved
    kb_haptic_t motor;
} haptics_message_t;

static kb_haptic_t haptics_motor       = {.kind = HAPTIC_DEFAULT_MOTOR}; // the board's: the master's own, the slave's from the master
static kb_haptic_t haptics_motor_saved = {.kind = HAPTIC_DEFAULT_MOTOR}; // as haptics_saved
static kb_haptic_t haptics_tried;                // master: the one that the app tries, while haptics_trying
static bool        haptics_trying    = false;
static uint32_t    haptics_tried_at;             // the last try
static bool        haptics_is_set_up = false;    // master: the other half has had the board's motor since it was connected
static uint32_t    haptics_set_up_at;            // when it was last sent
static uint8_t     haptics_remote    = HAPTICS_NONE; // master: an effect for the other half's motor, sent by haptics_task
static haptics_message_t haptics_received;       // slave: the master's last message, played by haptics_task
static volatile bool     haptics_has_received = false;

// slave, on the serial thread: only keeps the message; the i2c writes happen in haptics_task
static void haptics_play_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(haptics_message_t)) {
        memcpy(&haptics_received, in_data, sizeof(haptics_received));
        haptics_has_received = true;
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
    if (eeprom.haptic_motor && eeprom.haptic_motor <= KB_HAPTIC_MOTORS) haptics_motor.kind = eeprom.haptic_motor - 1;
    eeconfig_read_user_datablock_field(eeprom, haptic_drive);
    memcpy(haptics_motor.drive, eeprom.haptic_drive, sizeof(eeprom.haptic_drive));
    eeconfig_read_user_datablock_field(eeprom, haptic_timing);
    memcpy(&haptics_motor.drive[sizeof(eeprom.haptic_drive)], eeprom.haptic_timing, sizeof(eeprom.haptic_timing));
    haptics_motor_saved = haptics_motor;
    kb_set_haptic_motor(&haptics_motor);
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

// master: ends a try, and sends the other half its effects. it's also sent the board's motor once it's there, so that it
// has that saved for when the usb cable goes in it
static void haptics_task_master(void) {
    if (haptics_trying && timer_elapsed32(haptics_tried_at) > HAPTIC_TRY_MS) {
        haptics_trying    = false;
        haptics_is_set_up = false;
        kb_set_haptic_motor(&haptics_motor);
    }
    const bool is_there = firmware_other_connected();
    if (!is_there) haptics_is_set_up = false;
    const bool sets_up = is_there && !haptics_is_set_up && !haptics_trying && timer_elapsed32(haptics_set_up_at) > HAPTIC_SETUP_RETRY_MS;
    if (haptics_remote == HAPTICS_NONE && !sets_up) return;
    const haptics_message_t message = {
        .effect = haptics_remote == HAPTICS_NONE ? DRV2605L_EFFECT_CLEAR_SEQUENCE : haptics_remote,
        .is_try = haptics_trying,
        .motor  = haptics_trying ? haptics_tried : haptics_motor,
    };
    haptics_remote    = HAPTICS_NONE; // not retried: a buzz that can't go now would only arrive late
    haptics_set_up_at = timer_read32();
    if (transaction_rpc_send(RPC_ID_USER_HAPTIC_PLAY, sizeof(message), &message) && !haptics_trying) haptics_is_set_up = true;
}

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
    if (memcmp(&haptics_motor_saved, &haptics_motor, sizeof(haptics_motor))) {
        haptics_motor_saved  = haptics_motor;
        user_eeprom_t eeprom = {.haptic_motor = haptics_motor.kind + 1};
        memcpy(eeprom.haptic_drive, haptics_motor.drive, sizeof(eeprom.haptic_drive));
        memcpy(eeprom.haptic_timing, &haptics_motor.drive[sizeof(eeprom.haptic_drive)], sizeof(eeprom.haptic_timing));
        eeconfig_update_user_datablock_field(eeprom, haptic_motor);
        eeconfig_update_user_datablock_field(eeprom, haptic_drive);
        eeconfig_update_user_datablock_field(eeprom, haptic_timing);
    }
    if (is_keyboard_master()) {
        haptics_task_master();
    } else if (haptics_has_received) {
        chSysLock(); // the serial thread may write a newer one meanwhile
        const haptics_message_t message = haptics_received;
        haptics_has_received            = false;
        chSysUnlock();
        if (message.motor.kind >= KB_HAPTIC_MOTORS) return;
        if (!message.is_try) haptics_motor = message.motor;
        kb_set_haptic_motor(&message.motor); // nothing unless it's another one
        if (message.effect != DRV2605L_EFFECT_CLEAR_SEQUENCE) drv2605l_pulse(message.effect);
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

// a layer's own cell for the event (a key's or an encoder turn's) and field (HAPTIC_CELL_*), HAPTIC_NONE for none
static uint8_t haptics_cell(uint8_t layer, const keyrecord_t *record, uint8_t field) {
    const keypos_t key = record->event.key;
    if (IS_KEYEVENT(record->event)) {
        const uint8_t place = layer_key_place(key);
        return place < LAYER_KEYS ? layer_at(layer)->key_haptics[place][field] : HAPTIC_NONE;
    }
#if defined(ENCODER_ENABLE)
    if (IS_ENCODEREVENT(record->event) && field == HAPTIC_CELL_EFFECT && key.col < NUM_ENCODERS) {
        return layer_at(layer)->encoder_haptics[key.col][key.row == KEYLOC_ENCODER_CW ? 1 : 0];
    }
#endif
    return HAPTIC_NONE;
}

// a layer's own field (enum haptic_device, or HAPTIC_LAYER_WHEN)
static uint8_t haptics_layer_field(uint8_t layer, uint8_t field) {
    return layer_at(layer)->haptics[field];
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

// master, from the host (haptics.md, "the motors' values"): plays an effect on both halves as a motor with these values
// would, its kind + 1 and then its drive bytes, as they're saved. it isn't saved, and ends HAPTIC_TRY_MS after the last
void haptics_try_motor(uint8_t effect, uint8_t half, const uint8_t motor[]) {
    if (!haptic_get_enable() || effect >= DRV2605L_EFFECT_COUNT || half > HAPTICS_BOTH) return;
    if (!motor[0] || motor[0] > KB_HAPTIC_MOTORS) return;
    haptics_tried.kind = motor[0] - 1;
    memcpy(haptics_tried.drive, &motor[1], sizeof(haptics_tried.drive));
    haptics_trying   = true;
    haptics_tried_at = timer_read32();
    kb_set_haptic_motor(&haptics_tried);
    haptics_play((enum haptics_side)half, effect);
}
