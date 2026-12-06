// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define HAL_USE_SPI TRUE
#define HAL_USE_SERIAL TRUE
#define HAL_USE_PWM TRUE
#define HAL_USE_DAC TRUE
#define HAL_USE_GPT TRUE
#define HAL_USE_I2C TRUE
#define HAL_USE_RTC TRUE // battery-backed clock, see mcuconf.h

#include_next <halconf.h>