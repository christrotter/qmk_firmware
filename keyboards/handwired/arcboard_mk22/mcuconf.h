// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include_next <mcuconf.h>

#undef STM32_PLLM_VALUE
#define STM32_PLLM_VALUE 12

// rtc: clocked from the 32.768 kHz lse crystal on C14/C15, which keeps running from the cr2032 on vbat while unplugged.
// chibios waits for the lse with no timeout before qmk starts, so a half whose crystal won't start hangs dark (reflash
// from tinyuf2). the first boot after changing the rtc clock source resets the backup domain once, losing the time
#undef STM32_LSE_ENABLED
#define STM32_LSE_ENABLED TRUE
#undef STM32_RTCSEL
#define STM32_RTCSEL STM32_RTCSEL_LSE

#undef STM32_SPI_USE_SPI1
#define STM32_SPI_USE_SPI1 TRUE

// display backlight pwm on B1 (TIM1_CH3N)
#undef STM32_PWM_USE_TIM1
#define STM32_PWM_USE_TIM1 TRUE

#undef STM32_PWM_USE_TIM3
#define STM32_PWM_USE_TIM3 TRUE

#undef STM32_SERIAL_USE_USART1
#define STM32_SERIAL_USE_USART1 TRUE

// audio (dac_basic): DAC1 ch1/ch2 on A4/A5, triggered by TIM6/TIM7; TIM8 runs the note state updates
#undef STM32_DAC_USE_DAC1_CH1
#define STM32_DAC_USE_DAC1_CH1 TRUE
#undef STM32_DAC_USE_DAC1_CH2
#define STM32_DAC_USE_DAC1_CH2 TRUE
#undef STM32_GPT_USE_TIM6
#define STM32_GPT_USE_TIM6 TRUE
#undef STM32_GPT_USE_TIM7
#define STM32_GPT_USE_TIM7 TRUE
#undef STM32_GPT_USE_TIM8
#define STM32_GPT_USE_TIM8 TRUE

// haptic (drv2605l): I2C2 on B10/B11; its rx dma defaults to DMA1 stream 2, which the ws2812 pwm driver already owns
#undef STM32_I2C_USE_I2C2
#define STM32_I2C_USE_I2C2 TRUE
#undef STM32_I2C_I2C2_RX_DMA_STREAM
#define STM32_I2C_I2C2_RX_DMA_STREAM STM32_DMA_STREAM_ID(1, 3)
