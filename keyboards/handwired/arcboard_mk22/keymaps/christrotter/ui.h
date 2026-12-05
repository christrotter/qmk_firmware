// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// what ui.c shares with the separately compiled rgb_ledmaps.c

// true while the displays are in power save (SCREEN_TIMEOUT or UI_SLEEP), i.e. the keyboard isn't being used
bool ui_asleep(void);
// a random colour from the sparkle panel's current palette, with v = 0; advances the palette's drift like a painted cell
hsv_t ui_sparkle_colour(void);
