// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see motion_packets.h, and motion.h for the packet
#include <string.h>
#include "motion_packets.h"

static void head(uint8_t *out, uint8_t kind, uint8_t what, uint32_t time) {
    memset(out, 0, MOTION_PACKET);
    out[3] = kind;
    out[4] = MOTION_FORMAT;
    out[5] = what;
    for (uint8_t i = 0; i < 4; i++) out[8 + i] = time >> (24 - 8 * i);
}

static void take_out(motion_ball_t *b, uint8_t flags, uint8_t *out) {
    head(out, MOTION_KIND_BALL, flags | b->count << 4, b->first);
    out[7]       = b->cpi;
    uint8_t *put = &out[12];
    for (uint8_t i = 0; i < b->count; i++) {
        for (uint8_t axis = 0; axis < 2; axis++) {
            *put++ = (uint16_t)b->xy[i][axis] >> 8;
            *put++ = (uint16_t)b->xy[i][axis];
        }
    }
    b->count = 0;
}

bool motion_reading(motion_ball_t *b, uint32_t now, uint8_t cpi, int16_t x, int16_t y, uint8_t flags, uint8_t out[MOTION_PACKET]) {
    const bool moves = x || y;
    if (!b->moving && !moves) return false; // nearly every reading there is
    bool sends = false;
    if (b->count && (cpi != b->cpi || now - b->last > MOTION_LATE_MS)) {
        take_out(b, flags, out);
        sends = true;
    }
    if (!b->count) {
        b->first = now;
        b->cpi   = cpi;
    }
    if (moves) b->moved = now;
    b->moving         = true;
    b->last           = now;
    b->xy[b->count][0] = x;
    b->xy[b->count][1] = y;
    b->count++;
    if (sends) return true; // what this one ends goes with the next
    const bool stopped = now - b->moved >= MOTION_STILL_MS;
    if (!stopped && b->count < MOTION_READINGS) return false;
    if (stopped) b->moving = false;
    take_out(b, flags | (stopped ? MOTION_LAST : 0), out);
    return true;
}

void motion_buttons(uint32_t now, uint8_t buttons, uint8_t out[MOTION_PACKET]) {
    head(out, MOTION_KIND_BUTTONS, buttons, now);
}
