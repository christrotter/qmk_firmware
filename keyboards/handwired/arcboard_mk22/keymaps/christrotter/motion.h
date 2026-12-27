// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _MOTION (0x1A): the trackballs' own readings and the mouse buttons, for the app to keep and look at how the bearings
// do (arc-host's docs/trackball-care.md). only with the setting on (kb_motion_recorded) and while the host's heartbeat is
// there. it reads a copy of each report and never changes one
#pragma once

#include <stdint.h>

void motion_ball(uint8_t ball, uint16_t cpi, int16_t x, int16_t y); // master, each poll: a kb_ball_t's report before the layers' settings
void motion_poll(void);                                             // master, each poll, after the balls: the buttons
void motion_task(void);                                             // main loop: sends what waits, one packet a ms at most
