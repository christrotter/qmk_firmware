// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"

// audio_init() plays the startup song before keyboard_post_init, so the amp's supply has to come up here.
// SD# is held low first so the amp stays shut down while VDD ramps; the audio core releases it per sound.
void keyboard_pre_init_user(void) {
    gpio_set_pin_output_push_pull(AUDIO_POWER_CONTROL_PIN);
    gpio_write_pin_low(AUDIO_POWER_CONTROL_PIN);
    gpio_set_pin_output_push_pull(AMP_POWER_PIN);
    gpio_write_pin_high(AMP_POWER_PIN);
}
