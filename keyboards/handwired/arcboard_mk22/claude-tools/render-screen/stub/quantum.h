// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// host stand-in for qmk's quantum.h: only what quantum painter and input_map.c need to render on a mac
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "util.h"
#include "color.h"
static inline uint32_t timer_read32(void) { return 0; }
static inline uint16_t timer_read(void) { return 0; }
#define timer_elapsed32(t) 0
#define wait_ms(ms) ((void)0)
#define wait_us(us) ((void)0)
#define TIMER_DIFF_32(a, b) ((uint32_t)((a) - (b)))
static inline uint32_t last_input_activity_elapsed(void) { return 0; }
static bool debug_enable;
