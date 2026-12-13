// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// raw hid with qmk-hid-host, and through its relay with the mk22. the packet types are the mk22's
// (arcboard_mk22/keymaps/christrotter/hid_functionality.h); keep the ones used here in step with it

#pragma once

#include <stdint.h>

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
        _FIRMWARE   = 0x11, // only INFO (subtype 1): firmware.c
        _IDENT      = 0x12, // the pedals' version and a version per host feature: ident.c, the mk22's ident.md
        _CYCLE_PEDAL_LAYERS = 0xBA, // from the mk22's KC_PD_LAYER, relayed by the host; a type of its own, no type id
    } hid_types;

    typedef enum {
        _ONESHOT_SHIFT = 0x01,
        _ONESHOT_LGUI  = 0x02,
        _ONESHOT_LCTRL = 0x03,
        _ONESHOT_LALT  = 0x04,
    } hid_oneshot_ids;

    typedef enum {
        _TOGGLE_KB_RECT = 0xDF, // a _LAYER type id: the mk22 turns on its _RECT layer as a one-shot
    } hid_layers;

    // master: ask the mk22, through the host's relay
    void send_keyboard_dragscroll(void);
    void send_keyboard_oneshot_gui(void);
    void send_keyboard_rect(void);
#endif // RAW_ENABLE
