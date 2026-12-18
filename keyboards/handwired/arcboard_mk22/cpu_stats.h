// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// where the main loop's time goes, a second at a time: its passes (each one matrix scan), its longest pass, and the
// time other threads ran instead (the file thread, the idle thread while the main loop waits on something, the rest),
// timed with the cpu's cycle counter from chibios's thread switch hook (chconf.h). for the scan telemetry
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t seq;          // counts the seconds; a new value is a new second
    uint16_t passes;       // main loop passes in it
    uint32_t storage_us;   // the file thread ran (cpu_stats_watch)
    uint32_t idle_us;      // the idle thread ran: the main loop was waiting
    uint32_t other_us;     // any other thread ran
    uint32_t longest_us;   // the longest main loop pass
    uint32_t storage_run_us; // the file thread's longest run without a switch: how long it kept the main loop out at once
} cpu_second_t;

void cpu_stats_init(void);           // main loop, once: starts the cycle counter, notes the main loop's thread
void cpu_stats_watch(void *thread);  // the file thread, to time on its own
void cpu_stats_pass(void);           // main loop, every pass (housekeeping_task_kb)
const cpu_second_t *cpu_stats_second(void); // main loop: the last whole second
