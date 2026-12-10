// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a host sync on the board (phase 6 of keyboard-files.md): the fins as a progress bar, and the slave's message area
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"

enum { SYNC_UI_IDLE, SYNC_UI_RUNNING, SYNC_UI_DONE, SYNC_UI_FAILED };

// what the slave needs to show the same thing, carried in the ui sync
typedef struct {
    uint8_t phase;  // SYNC_UI_*
    uint8_t filled; // fins full, 0-4, while running
    uint8_t fails;  // failed syncs, cleared after SYNC_CLEAR_AFTER good ones in a row
    uint8_t seq;    // changes with each new phase, so the slave restarts its own timers
} sync_ui_state_t;

void            sync_ui_task(void);              // both halves, every pass: the master follows storage, the slave its timers
sync_ui_state_t sync_ui_state(void);             // master: for the ui sync
void            sync_ui_set(sync_ui_state_t s);  // slave: from the ui sync, on the main loop
bool            sync_ui_fins(rgb_t fins[4]);     // the fins' colours, front to back, while a sync owns them
const char     *sync_ui_message(void);           // the slave's message area: "" when there's nothing to say
uint8_t         sync_ui_fails(void);
uint32_t        sync_ui_failed_ms(void);         // ms since the last sync failed, while the message area says so; UINT32_MAX otherwise
