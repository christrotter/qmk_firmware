// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// every setting this half keeps in its eeprom, by name (settings_schema.c; build-and-flash.md, "Settings"). the menu-bar
// app's flash reads it over _FIRMWARE from the running firmware, and build-checks.py reads it out of a new build's .elf,
// so a flash knows which settings it can keep, which to carry over and which would be reset

#pragma once

#include <stdint.h>

enum settings_block {
    SETTINGS_BLOCK_QMK  = 0, // qmk's own (eeprom_core_t); its magic number's change resets them all at boot
    SETTINGS_BLOCK_KB   = 1, // the kb word (arcboard_mk22.c's trackball cpis); no version of its own
    SETTINGS_BLOCK_USER = 2, // the user word (the datablock's version) and the user datablock (user_eeprom_t)
};

// a field's format says what its bytes mean: the same name, size and format reads the same way. 0 is a byte nobody uses
#define SETTINGS_FORMAT_UNUSED 0

typedef struct __attribute__((packed)) {
    char     name[16]; // nul-padded
    uint16_t offset;   // in the eeprom, as eeprom_read_block takes it
    uint8_t  size;
    uint8_t  block; // enum settings_block
    uint32_t format;
} settings_field_t;
_Static_assert(sizeof(settings_field_t) == 24, "build-checks.py reads settings_field_t as 24 bytes");

// global, not static, so build-checks.py finds them in the .elf's symbol table
extern const settings_field_t settings_schema[];
extern const uint8_t          settings_schema_count;
extern const uint16_t         settings_size; // EECONFIG_SIZE: the bytes the fields lie in
