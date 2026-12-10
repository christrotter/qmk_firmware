// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// meeting mute and camera keys: MTG_MIC and MTG_CAM ask qmk-hid-host to toggle the live meeting's mic or camera, and
// their leds show the state the host reports. design and packet formats in meeting-controls.md
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { MEETING_UNKNOWN, MEETING_OFF, MEETING_LIVE }; // a mic or camera's state, as on the wire

// what the slave needs to colour the leds, carried in the ui sync
typedef struct {
    uint8_t mic; // MEETING_*
    uint8_t cam;
} meeting_state_t;

void            meeting_post_init(void);              // both halves: finds the keys' leds
void            meeting_task(void);                   // master, every pass: forgets a state the host stopped sending
void            meeting_toggle(bool camera);          // master: MTG_MIC (false) or MTG_CAM (true) was pressed
void            meeting_receive(const uint8_t *data); // master: a raw hid packet of type _MEETING
meeting_state_t meeting_state(void);                  // master: for the ui sync
void            meeting_set(meeting_state_t s);       // slave: from the ui sync, on the main loop
void            meeting_leds(uint16_t base, uint16_t count, uint8_t val); // both halves: this half's leds [base, base + count)
