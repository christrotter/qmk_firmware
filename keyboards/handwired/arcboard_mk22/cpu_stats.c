// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see cpu_stats.h. the hook only adds the cycles the thread being switched out ran to its bucket; the main loop reads
// them once a second. the counts are 32-bit cycles (~25 s at 168 MHz): only differences over a second are used

#include "quantum.h"
#include <ch.h>
#include "cpu_stats.h"

enum { BUCKET_MAIN, BUCKET_STORAGE, BUCKET_IDLE, BUCKET_OTHER, BUCKETS };
#define CYCLES_PER_US (STM32_SYSCLK / 1000000)

static thread_t *main_thread;
static thread_t *watched;
static uint32_t  since;            // when the running thread was switched in
static uint32_t  cycles[BUCKETS];  // per bucket, run so far
static uint32_t  storage_run;      // the file thread's longest run this second, in cycles
static bool      started;

static uint32_t     window_start, window_passes, longest, last_pass;
static uint32_t     window_cycles[BUCKETS];
static cpu_second_t second;

void cpu_stats_switch(void *ntp, void *otp) {
    if (!started) return;
    const uint32_t now = DWT->CYCCNT;
    thread_t      *out = otp;
    const uint8_t  b   = out == main_thread ? BUCKET_MAIN : out == watched ? BUCKET_STORAGE : out->hdr.pqueue.prio == IDLEPRIO ? BUCKET_IDLE : BUCKET_OTHER;
    cycles[b] += now - since;
    if (b == BUCKET_STORAGE && now - since > storage_run) storage_run = now - since;
    since = now;
    (void)ntp;
}

void cpu_stats_init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    main_thread = chThdGetSelfX();
    chSysLock();
    since = window_start = last_pass = DWT->CYCCNT;
    started = true;
    chSysUnlock();
}

void cpu_stats_watch(void *thread) {
    watched = thread;
}

void cpu_stats_pass(void) {
    if (!started) return;
    const uint32_t now  = DWT->CYCCNT;
    const uint32_t pass = now - last_pass;
    last_pass           = now;
    if (pass > longest) longest = pass;
    window_passes++;
    if (now - window_start < STM32_SYSCLK) return;
    uint32_t snap[BUCKETS], run;
    chSysLock();
    memcpy(snap, cycles, sizeof(snap));
    run         = storage_run;
    storage_run = 0;
    chSysUnlock();
    second.passes     = window_passes > UINT16_MAX ? UINT16_MAX : window_passes;
    second.storage_us = (snap[BUCKET_STORAGE] - window_cycles[BUCKET_STORAGE]) / CYCLES_PER_US;
    second.idle_us    = (snap[BUCKET_IDLE] - window_cycles[BUCKET_IDLE]) / CYCLES_PER_US;
    second.other_us   = (snap[BUCKET_OTHER] - window_cycles[BUCKET_OTHER]) / CYCLES_PER_US;
    second.longest_us = longest / CYCLES_PER_US;
    second.storage_run_us = run / CYCLES_PER_US;
    second.seq++;
    memcpy(window_cycles, snap, sizeof(snap));
    window_start  = now;
    window_passes = 0;
    longest       = 0;
}

const cpu_second_t *cpu_stats_second(void) {
    return &second;
}
