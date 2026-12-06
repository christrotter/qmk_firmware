// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include_next <board.h>

#undef STM32_HSECLK
#define STM32_HSECLK 12000000U

// rtc crystal (U17, ABS07-120) on C14/C15
#undef STM32_LSECLK
#define STM32_LSECLK 32768U

#undef STM32_HSE_BYPASS
