// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the settings schema (settings_schema.h). offsets and sizes come from the structs themselves, so they can't drift; the
// asserts at the bottom stop the build when a field is added anywhere without being listed here.
//
// formats: qmk's fields take a crc of the typedef that lays them out (build_info.py's SETTINGS_FORMAT_*), so a qmk
// update that changes one shows up. ours are numbers kept by hand: bump a field's when the meaning of its bytes changes
// (not when it's only added). the magic number and the user word carry their own values, so a change to either shows

#include QMK_KEYBOARD_H
#include <stddef.h>
#include "nvm_eeconfig.h"
#include "nvm_eeprom_eeconfig_internal.h"
#include "keymap.h"
#include "settings_schema.h"

#ifndef SPLIT_FINGERPRINT
#    error "build_info.py didn't run or failed: run keymaps/christrotter/build_info.py to see why"
#endif

#define MEMBER_SIZE(type, member) sizeof(((type *)0)->member)

// qmk's settings: name, eeprom_core_t member, format. the kb and user words are listed below, by their parts
#define QMK_FIELDS(X)                                                 \
    X("magic", magic, EECONFIG_MAGIC_NUMBER)                          \
    X("debug", debug, SETTINGS_FORMAT_DEBUG)                          \
    X("default_layer", default_layer, 1)                              \
    X("keymap", keymap, SETTINGS_FORMAT_KEYMAP)                       \
    X("backlight", backlight, SETTINGS_FORMAT_BACKLIGHT)              \
    X("audio", audio, SETTINGS_FORMAT_AUDIO)                          \
    X("rgblight", rgblight, SETTINGS_FORMAT_RGBLIGHT)                 \
    X("unicode", unicode, 1)                                          \
    X("steno", steno, 1)                                              \
    X("handedness", handedness, 1)                                    \
    X("rgb_matrix", rgb_matrix, SETTINGS_FORMAT_RGB_MATRIX)           \
    X("haptic", haptic, SETTINGS_FORMAT_HAPTIC)                       \
    X("rgblight_ext", rgblight_ext, SETTINGS_FORMAT_RGBLIGHT)         \
    X("connection", connection, SETTINGS_FORMAT_CONNECTION)

// the user datablock (user_eeprom_t in keymap.h): name, member, format
#define USER_FIELDS(X)                         \
    X("sparkle_palette", sparkle_palette, 1)   \
    X("haptic_effect", haptic_effect, 1)       \
    X("hold_mode", hold_mode, 1)               \
    X("tapping_term", tapping_term, 1)         \
    X("oneshot_timeout", oneshot_timeout, 1)   \
    X("haptic_when", haptic_when, 1)           \
    X("haptic_motor", haptic_motor, 1)         \
    X("haptic_drive", haptic_drive, 1)         \
    X("haptic_timing", haptic_timing, 1)

#define QMK_ENTRY(name, member, format) {name, offsetof(eeprom_core_t, member), MEMBER_SIZE(eeprom_core_t, member), SETTINGS_BLOCK_QMK, format},
#define USER_ENTRY(name, member, format) {name, (uintptr_t)EECONFIG_USER_DATABLOCK + offsetof(user_eeprom_t, member), MEMBER_SIZE(user_eeprom_t, member), SETTINGS_BLOCK_USER, format},
#define KB_BYTE(name, index, format) {name, (uintptr_t)EECONFIG_KEYBOARD + (index), 1, SETTINGS_BLOCK_KB, format},

const settings_field_t settings_schema[] = {
    QMK_FIELDS(QMK_ENTRY)
    // the kb word: arcboard_mk22.c's cpi settings, one byte each, in kb_cpi_t order (byte i is the word's bits 8i-8i+7),
    // then whether the trackballs' motion is recorded
    KB_BYTE("cpi_right", KB_CPI_RIGHT, 1)
    KB_BYTE("cpi_left", KB_CPI_LEFT, 1)
    KB_BYTE("cpi_dragscroll", KB_CPI_DRAGSCROLL, 1)
    KB_BYTE("motion_record", 3, 1) // 6.6.0; unused before
    // the user word holds the datablock's version; qmk resets the datablock at boot when it doesn't match
    {"user_version", offsetof(eeprom_core_t, user), MEMBER_SIZE(eeprom_core_t, user), SETTINGS_BLOCK_USER, EECONFIG_USER_DATA_VERSION},
    USER_FIELDS(USER_ENTRY)
};
const uint8_t  settings_schema_count = sizeof(settings_schema) / sizeof(settings_schema[0]);
const uint16_t settings_size         = EECONFIG_SIZE;

// every byte is listed: a field qmk or this keymap adds stops the build here until it's in the schema
#define QMK_SUM(name, member, format) +MEMBER_SIZE(eeprom_core_t, member)
#define USER_SUM(name, member, format) +MEMBER_SIZE(user_eeprom_t, member)
_Static_assert(0 QMK_FIELDS(QMK_SUM) + MEMBER_SIZE(eeprom_core_t, keyboard) + MEMBER_SIZE(eeprom_core_t, user) == sizeof(eeprom_core_t), "a field of eeprom_core_t isn't in settings_schema.c");
_Static_assert(0 USER_FIELDS(USER_SUM) == sizeof(user_eeprom_t), "a field of user_eeprom_t isn't in settings_schema.c");
_Static_assert(KB_CPI_COUNT == 3 && MEMBER_SIZE(eeprom_core_t, keyboard) == 4, "the kb word's parts changed: list them in settings_schema.c");
_Static_assert(EECONFIG_KB_DATA_SIZE == 0, "a kb datablock needs its fields in settings_schema.c");
_Static_assert(EECONFIG_MODULE_DATA_SIZE == 0, "a module datablock needs its fields in settings_schema.c");
_Static_assert(EECONFIG_SIZE <= UINT16_MAX, "settings offsets are 16 bits");
