// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the clock: the host's local time, kept by each half's stm32 rtc. qmk-hid-host sends the time when it connects and
// every minute; the master sets its rtc from that and passes its own rtc time to the slave, which sets its rtc and
// shows it. each rtc runs from its own cr2032 while unplugged, so the time is there without the host. both halves set
// theirs, since either can be the master

#include QMK_KEYBOARD_H
#include <ch.h>
#include <hal.h>
#include "split_util.h"
#include "transactions.h"
#include "clock.h"

#ifndef CLOCK_SYNC_TOLERANCE_S
#    define CLOCK_SYNC_TOLERANCE_S 2 // seconds the rtc may be off before a sync rewrites it
#endif
#ifndef CLOCK_SEND_RETRY_MS
#    define CLOCK_SEND_RETRY_MS 1000 // master: ms between tries at passing the time to the slave
#endif
#ifndef CLOCK_SEND_TRIES
#    define CLOCK_SEND_TRIES 3 // master: tries per sync before waiting for the next one (host's next minute, or link up)
#endif

#define RTC_YEAR_FROM_2000 20 // chibios counts the rtc's years from 1980

// one time, as the host sends it and the master passes it on
typedef struct PACKED {
    uint8_t year; // from 2000
    uint8_t month, day;
    uint8_t weekday; // 1 = monday
    uint8_t hour, minute, second;
} clock_time_t;
_Static_assert(sizeof(clock_time_t) == CLOCK_PAYLOAD_LEN, "clock_time_t must match the host's packet");

// the latest time to set: from the host (master, main loop) or from the master's rpc (slave, serial thread)
static clock_time_t  incoming;
static volatile bool incoming_ready;

// the year field is 0 only after a backup domain reset (battery out, or the clock source changed), and every time we
// set has a later year, so this says whether the rtc has been set since
static bool rtc_is_set(void) {
    return RTCD1.rtc->ISR & RTC_ISR_INITS;
}

static uint32_t seconds_of_day(const clock_time_t *t) {
    return (uint32_t)t->hour * 3600 + t->minute * 60 + t->second;
}

// rejects garbage, including the time packet stock qmk-hid-host sends (hour and minute only)
static bool time_ok(const clock_time_t *t) {
    return t->year < 100 && t->month >= 1 && t->month <= 12 && t->day >= 1 && t->day <= 31 && t->weekday >= 1 && t->weekday <= 7 && t->hour < 24 && t->minute < 60 && t->second < 60;
}

// direct register reads (chibios sets the rtc to bypass its shadow registers), so this doesn't wait
static void rtc_read(clock_time_t *t) {
    RTCDateTime dt;
    rtcGetTime(&RTCD1, &dt);
    const uint32_t s = dt.millisecond / 1000;
    t->year          = dt.year - RTC_YEAR_FROM_2000;
    t->month         = dt.month;
    t->day           = dt.day;
    t->weekday       = dt.dayofweek;
    t->hour          = s / 3600;
    t->minute        = s / 60 % 60;
    t->second        = s % 60;
}

// writes only when the rtc is unset or off by CLOCK_SYNC_TOLERANCE_S or more: a write restarts the rtc's second, and the
// host's seconds are whole ones sent up to ~100 ms late, so rewriting every minute would only add jitter
static void rtc_write(const clock_time_t *t) {
    if (rtc_is_set()) {
        clock_time_t now;
        rtc_read(&now);
        const int32_t off = (int32_t)seconds_of_day(t) - (int32_t)seconds_of_day(&now);
        if (now.year == t->year && now.month == t->month && now.day == t->day && off < CLOCK_SYNC_TOLERANCE_S && off > -CLOCK_SYNC_TOLERANCE_S) {
            return;
        }
    }
    const RTCDateTime dt = {
        .year        = t->year + RTC_YEAR_FROM_2000,
        .month       = t->month,
        .dstflag     = 0,
        .dayofweek   = t->weekday,
        .day         = t->day,
        .millisecond = seconds_of_day(t) * 1000,
    };
    rtcSetTime(&RTCD1, &dt);
}

// slave, on the serial thread mid-transaction: only copies; clock_task writes the rtc
static void clock_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(incoming)) {
        memcpy(&incoming, in_data, sizeof(incoming));
        incoming_ready = true;
    }
}

void clock_post_init(void) {
    transaction_register_rpc(RPC_ID_USER_CLOCK_SYNC, clock_sync_handler);
}

void clock_set_from_host(const uint8_t *payload) {
    memcpy(&incoming, payload, sizeof(incoming));
    incoming_ready = true;
}

bool clock_get(uint8_t *hour, uint8_t *minute) {
    if (!rtc_is_set()) {
        return false;
    }
    clock_time_t t;
    rtc_read(&t);
    *hour   = t.hour;
    *minute = t.minute;
    return true;
}

void clock_task(void) {
    static bool     linked;
    static bool     send_due; // master: the slave should get this half's time
    static uint8_t  tries;
    static uint32_t last_try;

    if (incoming_ready) {
        clock_time_t t;
        // the slave's copy is written on the serial thread, so take it whole
        chSysLock();
        t              = incoming;
        incoming_ready = false;
        chSysUnlock();
        if (time_ok(&t)) {
            rtc_write(&t);
            send_due = true;
            tries    = 0;
        }
    }
    if (!is_keyboard_master()) {
        return;
    }
    // the link counts as up from boot, before the slave answers, hence the spaced tries. a slave that comes back may have
    // missed a sync, or be fresh from a battery change with the host away
    const bool up = is_transport_connected();
    if (up && !linked) {
        send_due = true;
        tries    = 0;
    }
    linked = up;
    if (!send_due || !up || !rtc_is_set() || (tries && timer_elapsed32(last_try) < CLOCK_SEND_RETRY_MS)) {
        return;
    }
    clock_time_t t;
    rtc_read(&t);
    last_try = timer_read32();
    if (transaction_rpc_send(RPC_ID_USER_CLOCK_SYNC, sizeof(t), &t) || ++tries >= CLOCK_SEND_TRIES) {
        send_due = false;
    }
}
