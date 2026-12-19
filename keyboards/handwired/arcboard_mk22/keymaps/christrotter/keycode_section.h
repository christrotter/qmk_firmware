// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the keycode section (custom-keycodes.md; layers-overlay.md, format 4): the behaviours (text, macro, tap / hold) and
// the hold mode overrides, as layers.c's factory_keycodes and a layers.bin's section after its cells both have them.
// checked whole here before anything reads it. plain c with no qmk in it, so it can be tested on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define KEYCODE_SECTION_FORMAT 1
#define KEYCODE_SECTION_HEADER 4   // format, behaviours, given here, overrides
#define KEYCODE_SECTION_ENTRY 14   // index, kind, hold mode, 0, then 10 bytes (a tap / hold's or a macro's)
#define KEYCODE_SECTION_OVERRIDE 4 // keycode, hold mode, 0
#define KEYCODE_SECTION_MAX_WAIT_MS 10000

enum { KEYCODE_ENTRY_TAP_HOLD = 1, KEYCODE_ENTRY_MACRO = 2 };
// a hold mode byte: an entry's, an override's, and the keyboard's setting (stored as these)
enum { HOLD_MODE_KEYBOARD = 0, HOLD_MODE_VIAL = 1, HOLD_MODE_PERMISSIVE = 2 };
// a macro step's tag, then a NUL-terminated text, a keycode (2 bytes) or milliseconds (2 bytes)
enum { MACRO_STEP_TEXT = 1, MACRO_STEP_TAP = 2, MACRO_STEP_DOWN = 3, MACRO_STEP_UP = 4, MACRO_STEP_WAIT = 5 };
// a tap / hold's four actions, in the entry's order
enum { TAP_HOLD_TAP, TAP_HOLD_HOLD, TAP_HOLD_DOUBLE_TAP, TAP_HOLD_TAP_THEN_HOLD, TAP_HOLD_ACTIONS };

// where the parts of a checked section are, as offsets, so the bytes can be copied (layers_overlay.c's swap)
typedef struct {
    uint16_t size;
    uint8_t  behaviours; // the numbering: CUSTOM_BASE + 0..behaviours - 1
    uint8_t  given;      // entries here; any other index below behaviours is the factory's
    uint8_t  overrides;
    uint16_t overrides_at;
    uint16_t pool_at;
    uint16_t pool_size;
} keycode_section_t;

// checks data (size bytes) as a section with at most max_behaviours behaviours, max_overrides overrides and a pool of at
// most max_pool bytes; factory (NULL for the factory's own) is what an index not given here falls back to, which must
// have it. fills *out; false if anything is wrong
bool keycode_section_check(const uint8_t *data, uint16_t size, uint8_t max_behaviours, uint8_t max_overrides, uint16_t max_pool,
                           const keycode_section_t *factory, keycode_section_t *out);

// behaviour index's entry (KEYCODE_SECTION_ENTRY bytes), or NULL when this section doesn't give it
const uint8_t *keycode_section_entry(const uint8_t *data, const keycode_section_t *s, uint8_t index);

// keycode's hold mode override, HOLD_MODE_KEYBOARD when it has none
uint8_t keycode_section_override(const uint8_t *data, const keycode_section_t *s, uint16_t keycode);

// a tap / hold entry's action (TAP_HOLD_*), and its term in ms (0: the keyboard's)
uint16_t keycode_entry_action(const uint8_t *entry, uint8_t which);
uint16_t keycode_entry_term(const uint8_t *entry);
// a macro entry's steps: their offset in the pool and their size
uint16_t keycode_entry_macro_at(const uint8_t *entry);
uint16_t keycode_entry_macro_size(const uint8_t *entry);
