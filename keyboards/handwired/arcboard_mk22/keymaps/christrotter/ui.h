// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// what ui.c shares with the separately compiled rgb_ledmaps.c

// true while the displays are in power save (SCREEN_TIMEOUT or UI_SLEEP), i.e. the keyboard isn't being used
bool ui_asleep(void);
// master: ends a sleep from UI_SLEEP, as input would. SCREEN_TIMEOUT's is still there unless something counts as input
void ui_wake(void);
// a random colour from the sparkle panel's current palette, with v = 0; advances the palette's drift like a painted cell
hsv_t ui_sparkle_colour(void);
// step 0..steps-1 of a gradient through the sparkle panel's current palette, with v = 0
hsv_t ui_palette_step(uint8_t step, uint8_t steps);
// true for the rainbow palette, which has no colour list (ui_palette_step goes round the wheel for it)
bool ui_palette_rainbow(void);
// the sparkle panel's current palette, one of ui.c's UI_SPARKLE_* (0 is rainbow)
uint8_t ui_palette(void);
// true once QK_BOOT has been pressed on the master (the slave learns it from the ui sync)
bool ui_bootloader(void);

// what ui.c shares with rom_link.c: the DO NOT UNPLUG band, drawn at once, for a blocking flash of the other half over
// the split link; the end fades back to the normal screen
typedef enum { UI_FLASH_CHECKING, UI_FLASH_ERASING, UI_FLASH_WRITING, UI_FLASH_RESTARTING } ui_flash_step_t;
void ui_flashing_begin(void);
void ui_flashing_progress(ui_flash_step_t step, uint32_t done, uint32_t total); // as often as liked: it's throttled
void ui_flashing_end(void);
// while this half's startup screen is up: how far through its UI_STARTUP_SCREEN_MS hold it is (0-1000, staying at 1000
// if it's held longer for the link), and how lit it is as it fades out (0-1000, 1000 until the fade out starts). false
// once it's gone, and from then on costs no timer read
bool ui_startup_showing(uint16_t *progress, uint16_t *fade);

// what ui.c shares with piezo.c, so the boot chime starts with the startup sequence
#define UI_STARTUP_UNKNOWN UINT16_MAX
// ms until this half's startup sequence begins (the same moment on both halves): 0 once it has, UI_STARTUP_UNKNOWN
// until the start time is set. costs no timer read once it has begun
uint16_t ui_startup_in(void);
// master: true once the startup sequence has begun without the slave (none reached by UI_STARTUP_WAIT_MS)
bool ui_startup_alone(void);
