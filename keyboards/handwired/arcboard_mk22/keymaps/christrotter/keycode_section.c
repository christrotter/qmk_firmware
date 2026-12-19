// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the keycode section's format and its checks (keycode_section.h); layers-overlay.md has the layout

#include <stddef.h>
#include "keycode_section.h"

static uint16_t get16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

// a macro's steps, from..to in the pool, each whole and nothing after the last
static bool steps_ok(const uint8_t *pool, uint16_t from, uint16_t to) {
    uint16_t at = from;
    while (at < to) {
        const uint8_t tag = pool[at++];
        switch (tag) {
            case MACRO_STEP_TEXT: {
                const uint16_t start = at;
                while (at < to && pool[at] != 0) {
                    const uint8_t c = pool[at++];
                    if (!(c >= 32 && c < 127) && c != '\n' && c != '\t') return false; // what send_string types
                }
                if (at == to || at == start) return false; // no NUL in the macro, or no text
                at++;
                break;
            }
            case MACRO_STEP_TAP:
            case MACRO_STEP_DOWN:
            case MACRO_STEP_UP:
                if (to - at < 2) return false;
                at += 2;
                break;
            case MACRO_STEP_WAIT:
                if (to - at < 2 || get16(&pool[at]) > KEYCODE_SECTION_MAX_WAIT_MS) return false;
                at += 2;
                break;
            default:
                return false;
        }
    }
    return true;
}

bool keycode_section_check(const uint8_t *data, uint16_t size, uint8_t max_behaviours, uint8_t max_overrides, uint16_t max_pool,
                           const keycode_section_t *factory, keycode_section_t *out) {
    if (size < KEYCODE_SECTION_HEADER + 2 || data[0] != KEYCODE_SECTION_FORMAT) return false;
    keycode_section_t s = {.size = size, .behaviours = data[1], .given = data[2], .overrides = data[3]};
    if (s.behaviours > max_behaviours || s.given > s.behaviours || s.overrides > max_overrides) return false;
    s.overrides_at = KEYCODE_SECTION_HEADER + (uint16_t)s.given * KEYCODE_SECTION_ENTRY;
    const uint16_t pool_size_at = s.overrides_at + (uint16_t)s.overrides * KEYCODE_SECTION_OVERRIDE;
    if ((uint32_t)pool_size_at + 2 > size) return false;
    s.pool_size = get16(&data[pool_size_at]);
    s.pool_at   = pool_size_at + 2;
    if (s.pool_size > max_pool || (uint32_t)s.pool_at + s.pool_size != size) return false;
    const uint8_t *pool = &data[s.pool_at];

    int16_t last = -1;
    uint8_t past_factory = 0; // given here with an index the factory hasn't got
    for (uint8_t i = 0; i < s.given; i++) {
        const uint8_t *e = &data[KEYCODE_SECTION_HEADER + (uint16_t)i * KEYCODE_SECTION_ENTRY];
        if (e[0] <= last || e[0] >= s.behaviours || e[2] > HOLD_MODE_PERMISSIVE || e[3] != 0) return false; // ascending, once each
        last = e[0];
        if (factory && e[0] >= factory->behaviours) past_factory++;
        if (e[1] == KEYCODE_ENTRY_TAP_HOLD) continue;
        if (e[1] != KEYCODE_ENTRY_MACRO || e[2] != HOLD_MODE_KEYBOARD) return false;
        for (uint8_t b = 8; b < KEYCODE_SECTION_ENTRY; b++) {
            if (e[b] != 0) return false;
        }
        const uint16_t at = keycode_entry_macro_at(e), n = keycode_entry_macro_size(e);
        if (n == 0 || (uint32_t)at + n > s.pool_size || !steps_ok(pool, at, at + n)) return false;
    }
    // an index not given is the factory's, which has to have it: every index past the factory's is given here. the
    // factory's own section gives them all
    if (s.given < s.behaviours) {
        if (!factory) return false;
        if (s.behaviours > factory->behaviours && past_factory != s.behaviours - factory->behaviours) return false;
    }

    for (uint8_t i = 0; i < s.overrides; i++) {
        const uint8_t *o = &data[s.overrides_at + (uint16_t)i * KEYCODE_SECTION_OVERRIDE];
        if (o[2] == HOLD_MODE_KEYBOARD || o[2] > HOLD_MODE_PERMISSIVE || o[3] != 0) return false;
    }
    *out = s;
    return true;
}

const uint8_t *keycode_section_entry(const uint8_t *data, const keycode_section_t *s, uint8_t index) {
    // ascending, so stop past it; 64 at most
    for (uint8_t i = 0; i < s->given; i++) {
        const uint8_t *e = &data[KEYCODE_SECTION_HEADER + (uint16_t)i * KEYCODE_SECTION_ENTRY];
        if (e[0] == index) return e;
        if (e[0] > index) break;
    }
    return NULL;
}

uint8_t keycode_section_override(const uint8_t *data, const keycode_section_t *s, uint16_t keycode) {
    for (uint8_t i = 0; i < s->overrides; i++) {
        const uint8_t *o = &data[s->overrides_at + (uint16_t)i * KEYCODE_SECTION_OVERRIDE];
        if (get16(o) == keycode) return o[2];
    }
    return HOLD_MODE_KEYBOARD;
}

uint16_t keycode_entry_action(const uint8_t *entry, uint8_t which) {
    return which < TAP_HOLD_ACTIONS ? get16(&entry[4 + which * 2]) : 0;
}

uint16_t keycode_entry_term(const uint8_t *entry) {
    return get16(&entry[12]);
}

uint16_t keycode_entry_macro_at(const uint8_t *entry) {
    return get16(&entry[4]);
}

uint16_t keycode_entry_macro_size(const uint8_t *entry) {
    return get16(&entry[6]);
}
