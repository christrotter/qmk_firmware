// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// what clock.c shares with keymap.c (init), hid_functionality.c (the host's time) and ui.c (its housekeeping, and
// drawing the time)

// bytes of the host's time in a raw hid packet's payload: year (from 2000), month, day, weekday (1 = monday), hour,
// minute, second, all local time
#define CLOCK_PAYLOAD_LEN 7

void clock_post_init(void);
// either half, every housekeeping pass: sets the rtc from what arrived, and on the master keeps the slave's in step
void clock_task(void);
// master: the time from the host's raw hid packet, CLOCK_PAYLOAD_LEN bytes. taken up by the next clock_task
void clock_set_from_host(const uint8_t *payload);
// this half's rtc time; false until the rtc has been set (by the host, or the master's sync) since its battery was out
bool clock_get(uint8_t *hour, uint8_t *minute);
