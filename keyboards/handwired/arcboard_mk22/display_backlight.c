// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the st7789's backlight, dimmed with pwm so it can fade. LCD_BL runs through the loom to the waveshare module's BL
// input; waveshare's docs drive that pin with pwm for brightness, and the module switches the backlight leds itself
#include <hal.h>
#include "display_backlight.h"
#include "gpio.h"

static PWMConfig pwm_config = {
    .frequency = DISPLAY_BL_PWM_COUNTER_HZ,
    .period    = DISPLAY_BL_PWM_PERIOD,
};

void display_backlight_init(void) {
    palSetLineMode(DISPLAY_BL_PIN, PAL_MODE_ALTERNATE(DISPLAY_BL_PWM_PAL_MODE) | PAL_STM32_OTYPE_PUSHPULL);
    pwm_config.channels[DISPLAY_BL_PWM_CHANNEL - 1].mode = DISPLAY_BL_PWM_OUTPUT_MODE;
    pwmStart(&DISPLAY_BL_PWM_DRIVER, &pwm_config); // channel starts disabled, so the backlight starts off
}

// 0 to DISPLAY_BACKLIGHT_MAX, linear in duty; callers shape the curve. a register write, cheap enough to call per scan,
// but callers only call it on a change
void display_backlight_set(uint16_t level) {
    if (level > DISPLAY_BACKLIGHT_MAX) {
        level = DISPLAY_BACKLIGHT_MAX;
    }
    pwmEnableChannel(&DISPLAY_BL_PWM_DRIVER, DISPLAY_BL_PWM_CHANNEL - 1, PWM_FRACTION_TO_WIDTH(&DISPLAY_BL_PWM_DRIVER, DISPLAY_BACKLIGHT_MAX, level));
}
