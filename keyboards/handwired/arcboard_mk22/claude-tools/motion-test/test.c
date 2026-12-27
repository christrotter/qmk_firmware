// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// tests motion_packets.c on a computer: run.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "motion_packets.h"

#define CHECK(what)                                         \
    do {                                                    \
        if (!(what)) {                                      \
            printf("FAIL line %d: %s\n", __LINE__, #what);  \
            exit(1);                                        \
        }                                                   \
    } while (0)

static uint8_t out[MOTION_PACKET];

static int count(void) {
    return out[5] >> 4;
}
static uint32_t at(void) {
    return (uint32_t)out[8] << 24 | out[9] << 16 | out[10] << 8 | out[11];
}
static int value(int reading, int axis) {
    const uint8_t *p = &out[12 + reading * 4 + axis * 2];
    return (int16_t)(p[0] << 8 | p[1]);
}

// everything that goes in comes out, once, at its time, whatever the ball does
static void nothing_is_lost(uint32_t start) {
    motion_ball_t b = {0};
    static int    in[20000][2], got[20000][2];
    memset(in, 0, sizeof(in));
    memset(got, 0, sizeof(got));
    srand(1);
    int  left = 0, packets = 0;
    bool moving = false;
    for (int i = 0; i < 20000; i++) {
        if (!left) {
            moving = !moving;
            left   = 1 + rand() % 40;
        }
        left--;
        // the last ones are still, so the end comes out too
        const int x = moving && i < 19900 ? rand() % 65536 - 32768 : 0, y = moving && i < 19900 ? rand() % 5 - 2 : 0;
        in[i][0] = x, in[i][1] = y;
        if (!motion_reading(&b, start + i * 10, 6, x, y, MOTION_LEFT, out)) continue;
        packets++;
        CHECK(out[3] == MOTION_KIND_BALL && out[4] == MOTION_FORMAT && out[7] == 6);
        CHECK((out[5] & MOTION_LEFT) && !(out[5] & MOTION_CABLE));
        CHECK(count() >= 1 && count() <= MOTION_READINGS);
        const uint32_t from = (at() - start) / 10;
        for (int r = 0; r < count(); r++) got[from + r][0] = value(r, 0), got[from + r][1] = value(r, 1);
    }
    CHECK(!memcmp(in, got, sizeof(in)));
    CHECK(!b.moving && packets > 1000);
}

static void a_still_ball_says_nothing(void) {
    motion_ball_t b = {0};
    for (int i = 0; i < 1000; i++) CHECK(!motion_reading(&b, i * 10, 6, 0, 0, 0, out));
    // one count, then nothing: the stretch ends 100 ms later, and it's quiet after that
    CHECK(!motion_reading(&b, 10000, 6, 1, 0, 0, out));
    int packets = 0, last = 0;
    for (int i = 1; i < 100; i++) {
        if (motion_reading(&b, 10000 + i * 10, 6, 0, 0, 0, out)) {
            packets++;
            if (out[5] & MOTION_LAST) last = i;
        }
    }
    CHECK(packets == 3 && last == 10);
}

static void another_speed_or_a_late_reading_starts_a_packet(void) {
    motion_ball_t b = {0};
    CHECK(!motion_reading(&b, 100, 6, 1, 2, MOTION_CABLE, out));
    CHECK(!motion_reading(&b, 110, 6, 3, 4, MOTION_CABLE, out));
    CHECK(motion_reading(&b, 120, 1, 5, 6, MOTION_CABLE, out));
    CHECK(count() == 2 && out[7] == 6 && at() == 100 && value(1, 1) == 4 && (out[5] & MOTION_CABLE));
    CHECK(!motion_reading(&b, 131, 1, 7, 8, 0, out)); // 11 ms isn't late
    CHECK(motion_reading(&b, 160, 1, 9, 10, 0, out));
    CHECK(count() == 2 && out[7] == 1 && at() == 120 && value(0, 0) == 5 && value(1, 0) == 7);
    // one that comes long after: the stretch still ends
    CHECK(motion_reading(&b, 5000, 1, 0, 0, 0, out));
    CHECK(count() == 1 && at() == 160 && !(out[5] & MOTION_LAST));
    CHECK(motion_reading(&b, 5010, 1, 0, 0, 0, out));
    CHECK(count() == 2 && at() == 5000 && (out[5] & MOTION_LAST));
}

static void buttons(void) {
    motion_buttons(0x01020304, 5, out);
    CHECK(out[3] == MOTION_KIND_BUTTONS && out[4] == MOTION_FORMAT && out[5] == 5 && at() == 0x01020304);
}

int main(void) {
    nothing_is_lost(0);
    nothing_is_lost(UINT32_MAX - 5000); // the clock comes round
    a_still_ball_says_nothing();
    another_speed_or_a_late_reading_starts_a_packet();
    buttons();
    printf("ok\n");
}
