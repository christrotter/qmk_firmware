// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include QMK_KEYBOARD_H

#define __LED__ KC_NO

// the keymap's single keycodes (HOME_E, REC_33_LEFT, ...) and its behaviours (KC_YAY, MAGIPLAY, ...) are layers.json's
// "keycodes" (custom-keycodes.md), made in qmk-hid-host's Keycodes tab: gen-layers.py writes their names into
// factory_keycodes.h, #included below, and the behaviours into layers.c

// the keymap's own keycodes, numbered from SAFE_RANGE in this order. a list macro, so layers_run.c can report each
// one's name and number to qmk-hid-host, and profiles can use them by name even after the order changes
#define CUSTOM_KEYCODE_LIST(X) \
    X(ALT_TAB)                 \
    X(SFT_ALT_TAB)             \
    X(SUP_ALT_TAB)             \
    X(KC_PD_LAYER)             \
    X(AM_Toggle)               \
    X(UI_MODE)    /* cycles the display's middle panel */ \
    X(UI_CONFIG)  /* shows the config screen on the displays; again, or leaving _MGMT, goes back */ \
    X(UI_PALETTE) /* cycles the sparkle panel's colour palette; saved to eeprom */ \
    X(UI_SLEEP)   /* sleeps the displays now (fins sparkle) instead of waiting for SCREEN_TIMEOUT; any input wakes */ \
    X(UI_CFG_UP)    /* config screen (_MGMT, right dpad): highlights the line above */ \
    X(UI_CFG_DOWN)  /* config screen: highlights the line below */ \
    X(UI_CFG_LEFT)  /* config screen: the highlighted setting's previous value */ \
    X(UI_CFG_RIGHT) /* config screen: the highlighted setting's next value */ \
    X(MTG_MIC)    /* mutes or unmutes the live meeting (zoom, teams, slack, meet) through qmk-hid-host; meeting.c */ \
    X(MTG_CAM)    /* turns the live meeting's camera on or off, likewise */ \
    X(LAYERS_RESET) /* the keyboard's own layers back to the template's; layers_run.c */

#define CUSTOM_KEYCODE_ENUM(name) name,
enum custom_keycodes {
    CUSTOM_KEYCODE_BEFORE_FIRST = SAFE_RANGE - 1, // so the first in the list is SAFE_RANGE
    CUSTOM_KEYCODE_LIST(CUSTOM_KEYCODE_ENUM)
    CUSTOM_KEYCODE_END
};
#undef CUSTOM_KEYCODE_ENUM

// the behaviours (text, macro, tap / hold) are numbered from here, in layers.json's name order (factory_keycodes.h), as
// qmk-hid-host numbers them; custom_keycodes.c runs them. CUSTOM_KEYCODES_MAX_BEHAVIOURS (config.h) of them at most
#define CUSTOM_BASE CUSTOM_KEYCODE_END
#include "factory_keycodes.h"

// each layer's colour (the layer fin, wled) and its label on the screens are layers.json's "colour" and "label"
// (gen-layers.py writes them into layers.c), so the menu-bar app can change them without a flash

// the colour names the layers use (TOG_NAV, SPACE, ...) are the board template's colours.names (board-templates.md):
// gen-layers.py writes them into template_colours.h
#include "template_colours.h"

// what has a haptic effect of its own (haptics.c), in the config screen's order; both halves' encoders share a setting
enum haptic_device {
    HAPTIC_RING,
    HAPTIC_TOP_UPPER,
    HAPTIC_TOP_LOWER,
    HAPTIC_KEYS, // every key, and combos
    HAPTIC_DEVICE_COUNT,
};

// the keymap's eeprom, qmk's user datablock (EECONFIG_USER_DATA_SIZE). each subsystem reads and writes only its own
// field, with eeconfig_read/update_user_datablock_field. every setting is stored as its value + 1, so 0, what an eeprom
// reset leaves, means the config.h default. a new field goes on the end, where it reads as 0 until set
typedef struct {
    uint8_t  sparkle_palette;                    // ui.c
    uint8_t  haptic_effect[HAPTIC_DEVICE_COUNT]; // haptics.c, by enum haptic_device
    uint8_t  hold_mode;                          // custom_keycodes.c: HOLD_MODE_VIAL or _PERMISSIVE (keycode_section.h), 0 the default
    uint16_t tapping_term;                       // custom_keycodes.c: ms + 1 (g_tapping_term)
    uint16_t oneshot_timeout;                    // custom_keycodes.c: ms + 1 (ONESHOT_TIMEOUT)
    uint8_t  haptic_when;                        // haptics.c: when keys buzz past the bottom layer, HAPTIC_WHEN_* + 1 (5.38.0)
    uint8_t  haptic_motor;                       // haptics.c: the board's haptic motors, kb_haptic_motor_t + 1 (5.50.0; padding before)
    uint8_t  haptic_drive[4];                    // haptics.c: that motor's values, kb_haptic_t's drive (6.3.0); 0 = config.h's
    uint8_t  haptic_timing[4];                   // haptics.c: the rest of it, from KB_HAPTIC_LRA_DRIVE on (6.17.0)
} user_eeprom_t;
_Static_assert(sizeof(user_eeprom_t) <= EECONFIG_USER_DATA_SIZE, "user_eeprom_t doesn't fit the user datablock");
