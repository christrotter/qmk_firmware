// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see motion.h. the packet, big-endian, keyboard to host:
//   [0-1] PRODUCT_ID, [2] _MOTION, [3] kind: 1 a ball's readings, 2 the buttons
//   [4] format (1)
//   [5] kind 1: flags, 0x01 the left ball, 0x02 its half has the usb cable, 0x04 the stretch ends here; the top four bits:
//       how many readings (1-5). kind 2: the buttons that are down, a bit each
//   [6] the packet's number, over both kinds, so a lost one shows
//   [7] kind 1: the sensor's cpi, in hundreds
//   [8-11] the first reading's time, or the change's, in ms since the start
//   [12-31] kind 1: five readings, 10 ms apart: x and y, 2 bytes each
// about 20 a second for each ball that moves, none while they're still. est. under 5 scans/s

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "hid_functionality.h"
#include "motion_packets.h"
#include "motion.h"
#if defined(MOUSEKEY_ENABLE)
#    include "mousekey.h"
#endif

#if defined(POINTING_DEVICE_ENABLE) && defined(RAW_ENABLE)

#    define WAITING 8 // packets that can wait to be sent. one too many is dropped, and its number is missing

static motion_ball_t balls[KB_BALLS];
static uint8_t       waiting[WAITING][MOTION_PACKET];
static uint8_t       first, count, number;

static bool records(void) {
    return heartbeat_state && kb_motion_recorded();
}

static void add(const uint8_t *packet) {
    const uint8_t this = number++;
    if (count == WAITING) return;
    uint8_t *to = waiting[(first + count++) % WAITING];
    memcpy(to, packet, MOTION_PACKET);
    to[0] = (uint8_t)(PRODUCT_ID >> 8);
    to[1] = (uint8_t)(PRODUCT_ID & 0xFF);
    to[2] = _MOTION;
    to[6] = this;
}

void motion_ball(uint8_t ball, uint16_t cpi, int16_t x, int16_t y) {
    motion_ball_t *b = &balls[ball];
    if (!b->moving && !x && !y) return; // still, as nearly always
    if (!records()) {
        b->moving = false;
        b->count  = 0;
        return;
    }
    uint8_t    packet[MOTION_PACKET];
    const bool is_left = ball == KB_BALL_LEFT;
    const uint8_t flags = (is_left ? MOTION_LEFT : 0) | (is_left == is_keyboard_left() ? MOTION_CABLE : 0);
    if (motion_reading(b, timer_read32(), cpi / PMW33XX_CPI_STEP, x, y, flags, packet)) add(packet);
}

void motion_poll(void) {
#    if defined(MOUSEKEY_ENABLE)
    static uint8_t before;
    const uint8_t  buttons = mousekey_get_report().buttons;
    if (buttons == before) return;
    before = buttons;
    if (!records()) return;
    uint8_t packet[MOTION_PACKET];
    motion_buttons(timer_read32(), buttons, packet);
    add(packet);
#    endif
}

void motion_task(void) {
    static uint16_t sent;
    if (!count || timer_read() == sent) return;
    sent = timer_read();
    if (heartbeat_state) raw_hid_send(waiting[first], MOTION_PACKET);
    first = (first + 1) % WAITING;
    count--;
}

#else

void motion_ball(uint8_t ball, uint16_t cpi, int16_t x, int16_t y) {}
void motion_poll(void) {}
void motion_task(void) {}

#endif
