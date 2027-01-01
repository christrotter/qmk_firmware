// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see stuck.h. plain c with no qmk in it

#include "stuck.h"

// a saved xpsr of a thread: the thumb bit, no exception's number, and nothing in the bits that are always 0
#define XPSR_FIXED 0x01FF01FFu
#define XPSR_THREAD 0x01000000u

static uint16_t half(const uint8_t *text, uint32_t at) {
    return (uint16_t)(text[at] | text[at + 1] << 8);
}

// whether the instruction before this offset is a call: bl (two halves) or blx with a register
static bool follows_call(const uint8_t *text, uint32_t at) {
    if (at >= 2 && (half(text, at - 2) & 0xFF87) == 0x4780) return true;
    return at >= 4 && (half(text, at - 4) & 0xF800) == 0xF000 && (half(text, at - 2) & 0xD000) == 0xD000;
}

uint8_t stuck_places(const uint32_t *sp, const uint32_t *end, uint32_t text_start, uint32_t text_end, const uint8_t *text, uint32_t out[STUCK_PLACES]) {
    uint8_t n = 0;
    for (const uint32_t *word = sp; word < end && n < STUCK_PLACES; word++) {
        const uint32_t value = *word;
        if (value < text_start || value >= text_end) continue;
        if (value & 1) {
            if (follows_call(text, (value & ~1u) - text_start)) out[n++] = value & ~1u;
        } else if (word + 1 < end && (word[1] & XPSR_FIXED) == XPSR_THREAD) {
            out[n++] = value; // where an interrupt came in
        }
    }
    return n;
}
