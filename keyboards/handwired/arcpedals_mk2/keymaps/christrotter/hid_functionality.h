// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// raw hid with qmk-hid-host, and through its relay with the mk22. the packet types are the mk22's
// (arcboard_mk22/keymaps/christrotter/hid_functionality.h); keep the ones used here in step with it

#pragma once

#include <stdint.h>
#include "quantum.h"

#if defined(RAW_ENABLE)
    // [2-byte source id][type][type id][data]
    typedef struct PACKED {
        uint16_t source_id;
        uint8_t type;
        uint8_t type_id;
        uint8_t payload[16];
    } hid_msg_t;

    typedef enum {
        // 0x01 was _APPSENSE, the app ids that picked the _FUSION layer; the host stopped sending them, and _PROFILE
        // replaced them here in 1.1.0
        _LAYER      = 0x02,
        _ONESHOT    = 0x03,
        _DRAGSCROLL = 0x04,
        _PROFILE    = 0x0A, // app profiles: app_profile.c, the mk22's app-profiles.md
        _FIRMWARE   = 0x11, // INFO, REBOOT, BOOTLOADER and UID: firmware.c
        _IDENT      = 0x12, // the pedals' version and a version per host feature: ident.c, the mk22's ident.md
        _PEDAL_LAYERS = 0x13, // the layer block from the host, both ways: layer_block.c, layers-on-pedals.md
        _LAYER_STATE = 0x14, // from the mk22, relayed by the host: its layer state, which the pedals follow (follow_keyboard_layers)
        _CYCLE_PEDAL_LAYERS = 0xBA, // from the mk22's KC_PD_LAYER, relayed by the host; a type of its own, no type id
    } hid_types;

    typedef enum {
        _ONESHOT_SHIFT = 0x01,
        _ONESHOT_LGUI  = 0x02,
        _ONESHOT_LCTRL = 0x03,
        _ONESHOT_LALT  = 0x04,
    } hid_oneshot_ids;

    typedef enum {
        PEDAL_LAYER_PRESS   = 0x10, // a _LAYER type id: a layer key on a pedal went down, for the mk22 to do; payload the operation, the layer
        PEDAL_LAYER_RELEASE = 0x11, // and came up
        _TOGGLE_KB_RECT = 0xDF, // a _LAYER type id: the mk22 turns on its _RECT layer as a one-shot
    } hid_layers;

    // a layer key's operation, as the mk22's hid_functionality.h has it
    typedef enum {
        PEDAL_LAYER_MO  = 1, // MO(), and LT()'s hold
        PEDAL_LAYER_TG  = 2,
        PEDAL_LAYER_TO  = 3,
        PEDAL_LAYER_OSL = 4,
    } pedal_layer_ops;

    // master: ask the mk22, through the host's relay
    void send_keyboard_dragscroll(void);
    void send_keyboard_oneshot_gui(void);
    void send_keyboard_rect(void);

    // the keyboard's layers (layers-on-pedals.md, phase 2): the master follows the mk22's _LAYER_STATE, keeping _APP
    // its own; the slave gets it over the split's layer sync. While it's following, a layer key on a pedal goes to the
    // keyboard instead (layer_key_to_keyboard). With no state for FOLLOW_TIMEOUT_MS the pedals go back to their own
    // layers, from _QWERTY
    bool following_keyboard_layers(void);
    void follow_keyboard_layers_task(void);
    // true when keycode is a layer key that went to the keyboard: the caller then stops QMK doing it here
    bool layer_key_to_keyboard(uint16_t keycode, keyrecord_t *record);
#endif // RAW_ENABLE
