// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdint.h>

#define DISPLAY_BACKLIGHT_MAX 1000 // display_backlight_set() takes 0 (off) to this (full)

void display_backlight_init(void);
void display_backlight_set(uint16_t level);
