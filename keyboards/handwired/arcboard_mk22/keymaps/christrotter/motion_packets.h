// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a trackball's readings put together into _MOTION packets (motion.c). no qmk in here: claude-tools/motion-test tests it
// on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define MOTION_PACKET 32
#define MOTION_FORMAT 1
#define MOTION_READINGS 5     // the most in a packet
#define MOTION_STILL_MS 100   // a ball that's this long without moving has stopped, which ends its stretch
#define MOTION_LATE_MS 15     // readings are 10 ms apart (POINTING_DEVICE_TASK_THROTTLE_MS). a later one starts a packet of its own, with its own time

enum { MOTION_KIND_BALL = 1, MOTION_KIND_BUTTONS = 2 };
enum { MOTION_LEFT = 0x01, MOTION_CABLE = 0x02, MOTION_LAST = 0x04 }; // flags; the top four bits are how many readings

typedef struct {
    bool     moving; // it's in a stretch
    uint8_t  count;  // readings that wait
    uint8_t  cpi;    // in hundreds, theirs
    uint32_t first;  // when the first of them was, ms
    uint32_t last;   // and the last
    uint32_t moved;  // when it last moved
    int16_t  xy[MOTION_READINGS][2];
} motion_ball_t;

// one reading, also of a ball that's still. true when out has a packet to send, with all but its product id, type and
// number. at most one for each reading
bool motion_reading(motion_ball_t *b, uint32_t now, uint8_t cpi, int16_t x, int16_t y, uint8_t flags, uint8_t out[MOTION_PACKET]);
void motion_buttons(uint32_t now, uint8_t buttons, uint8_t out[MOTION_PACKET]);
