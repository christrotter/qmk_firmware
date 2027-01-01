// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see telemetry.h. the packet, big-endian, keyboard to host:
//   [0-1] PRODUCT_ID, [2] _TELEMETRY, [3] format (1), [4-5] the second's number
//   [6-7] main loop passes (= scans) in the second    [8-9]   the longest pass, us (65535: longer)
//   [10-11] file thread ran, 0.1 ms                   [12-13] idle thread ran (the main loop waiting), 0.1 ms
//   [14-15] other threads ran, 0.1 ms                 [16-17] flash pages programmed
//   [18-19] flash sectors erased                      [20-21] _FILES packets from the host
//   [22-23] file rpcs to the other half               [24]    copying to the other half: storage_replica_t
//   from 5.24.0 (0 before, same format):
//   [25-26] flash reads (littlefs's bd_read calls)    [27-28] bytes they read, in 16s (littlefs's read size)
//   [29-30] the file thread's longest run without a switch, 0.1 ms: how long it kept the main loop out at once
//   from 5.25.0: [25-28] count the chip's spi reads, after the line cache (storage_fs.c), and
//   [31] the share of littlefs's reads the line cache answered, percent (255: none that second)
// and every KEYS_SAY_MS, if there were any: [3] 2, [4-7] the keys pressed since the last one of these (6.16.0). without the
// host they wait for it, until the power goes
// costs one raw hid send a second (~0 scans); nothing is sent without the host

#include QMK_KEYBOARD_H
#include <string.h>
#include "raw_hid.h"
#include "hid_functionality.h"
#include "cpu_stats.h"
#include "telemetry.h"
#if defined(STORAGE_ENABLE)
#    include "storage_fs.h"
#    include "storage_replicate.h"
#endif

#define TELEMETRY_FORMAT 1
#define TELEMETRY_KEYS 2
#define KEYS_SAY_MS 10000 // rarely, so it says little about when each key was pressed

static uint32_t keys_pressed;

void telemetry_key_pressed(void) {
    keys_pressed++;
}

static void put16(uint8_t *p, uint32_t v) {
    if (v > UINT16_MAX) v = UINT16_MAX;
    p[0] = v >> 8;
    p[1] = v;
}

static void say_keys(void) {
    static uint32_t said;
    if (keys_pressed == 0 || timer_elapsed32(said) < KEYS_SAY_MS) return;
    said            = timer_read32();
    uint8_t out[32] = {PRODUCT_ID >> 8, PRODUCT_ID & 0xFF, _TELEMETRY, TELEMETRY_KEYS};
    out[4]          = keys_pressed >> 24;
    out[5]          = keys_pressed >> 16;
    out[6]          = keys_pressed >> 8;
    out[7]          = keys_pressed;
    keys_pressed    = 0;
    raw_hid_send(out, sizeof(out));
}

void telemetry_task(void) {
    static uint16_t sent_seq;
    const cpu_second_t *s = cpu_stats_second();
    if (s->seq == sent_seq) return;
    sent_seq = s->seq;
#if defined(STORAGE_ENABLE)
    static storage_stats_t last;
    const storage_stats_t  now = storage_stats;
#endif
    if (!is_keyboard_master() || !heartbeat_state) {
#if defined(STORAGE_ENABLE)
        last = now; // so the first second after the host comes back isn't everything since
#endif
        return;
    }
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _TELEMETRY;
    out[3]          = TELEMETRY_FORMAT;
    put16(&out[4], s->seq);
    put16(&out[6], s->passes);
    put16(&out[8], s->longest_us);
    put16(&out[10], s->storage_us / 100);
    put16(&out[12], s->idle_us / 100);
    put16(&out[14], s->other_us / 100);
#if defined(STORAGE_ENABLE)
    put16(&out[16], (uint16_t)(now.pages - last.pages));
    put16(&out[18], (uint16_t)(now.erases - last.erases));
    put16(&out[20], (uint16_t)(now.host_packets - last.host_packets));
    put16(&out[22], (uint16_t)(now.split_rpcs - last.split_rpcs));
    out[24] = storage_replica_state();
    put16(&out[25], (uint16_t)(now.reads - last.reads));
    put16(&out[27], (now.read_bytes - last.read_bytes) / 16);
    const uint16_t calls = now.read_calls - last.read_calls;
    out[31]              = calls ? (uint8_t)((uint32_t)(uint16_t)(now.cache_hits - last.cache_hits) * 100 / calls) : 255;
    last    = now;
#endif
    put16(&out[29], s->storage_run_us / 100);
    raw_hid_send(out, sizeof(out));
    say_keys();
}
