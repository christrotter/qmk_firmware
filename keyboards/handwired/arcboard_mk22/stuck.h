// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// says where the main loop stopped, when it stops (issue 49). a thread of its own looks a few times a second whether the
// main loop still goes round. when it hasn't for STUCK_MS, it prints on the qmk console, and so into arc host's log, what
// the main loop was in the middle of: the addresses on its stack, which claude-tools/stuck-where.sh turns into functions
// with the build's .elf. it's also left in ccm ram, which keeps it over a reset but not without power, and the next start
// prints that. it only reports: nothing is reset or started again
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STUCK_PLACES 12 // addresses kept, the innermost first

void stuck_init(void);  // early in the start, both halves: from here on the start is watched too
void stuck_alive(void); // the main loop goes round; also from a loop that keeps it busy on purpose (rom_link.c)
void stuck_task(void);  // main loop, every pass: stuck_alive, and prints what an earlier start left, once usb is up

// the stack's words that are places in the program: where an interrupt came in, and return addresses, which follow a
// call. there's no qmk in it: claude-tools/stuck-test tests it
uint8_t stuck_places(const uint32_t *sp, const uint32_t *end, uint32_t text_start, uint32_t text_end, const uint8_t *text, uint32_t out[STUCK_PLACES]);
