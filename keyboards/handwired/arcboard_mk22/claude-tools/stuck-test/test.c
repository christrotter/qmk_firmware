// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// stuck_places.c on a made-up stack and program (run.sh)
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "stuck.h"

#define BASE 0x08010000u

int main(void) {
    uint8_t text[64] = {0};
    // bl at 4 (f000 f800) returns to 8; blx r3 at 20 (4798) returns to 22; at 40 something that isn't a call
    memcpy(&text[4], "\x00\xf0\x00\xf8", 4);
    memcpy(&text[20], "\x98\x47", 2);
    uint32_t       out[STUCK_PLACES];
    const uint32_t stack[] = {
        0, 0x20001000,
        BASE + 30, 0x61000000, // interrupted at 30, with flags set
        BASE + 32, 0x0100000F, // an exception's, not a thread's
        BASE + 34,             // data: no xpsr after it
        BASE + 8 + 1, BASE + 22 + 1,
        BASE + 40 + 1,         // no call before it
        BASE + 1,              // nothing before it at all
        BASE + 64 + 1,         // after the program
        BASE - 1,
    };
    const uint32_t *end = stack + sizeof(stack) / sizeof(stack[0]);
    assert(stuck_places(stack, end, BASE, BASE + sizeof(text), text, out) == 3);
    assert(out[0] == BASE + 30 && out[1] == BASE + 8 && out[2] == BASE + 22);
    assert(stuck_places(end, end, BASE, BASE + sizeof(text), text, out) == 0);
    // a place as the stack's last word has nothing after it to read
    const uint32_t last[] = {BASE + 30};
    assert(stuck_places(last, last + 1, BASE, BASE + sizeof(text), text, out) == 0);
    // never more than there's room for
    uint32_t many[40];
    for (int i = 0; i < 40; i++) many[i] = BASE + 9;
    assert(stuck_places(many, many + 40, BASE, BASE + sizeof(text), text, out) == STUCK_PLACES);
    puts("stuck-test: passed");
}
