// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// custom rgb matrix effects. qmk includes this twice: once in rgb_matrix.h to number the effects
// (RGB_MATRIX_CUSTOM_<name>), and once in rgb_matrix.c with RGB_MATRIX_CUSTOM_EFFECT_IMPLS for the code.
// the sleep effects are switched in by rgb_sleep_task (rgb_ledmaps.c) once the normal look has been replaced; the
// sparkle's palette and sleep state are the display's, so it needs quantum painter.

#if defined(QUANTUM_PAINTER_ENABLE)
RGB_MATRIX_EFFECT(SLEEP_SPARKLE)
#    ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#        include "sleep_leds.h"

// drawn by sleep_leds.c, which also draws it while the normal look is being replaced. so the effect carries on from
// there: it doesn't clear anything on its first frame. qmk renders an effect in chunks of leds over several loop passes
// (params->iter, RGB_MATRIX_USE_LIMITS)
static bool SLEEP_SPARKLE(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (params->iter == 0) {
        sleep_sparkle_step();
    }
    sleep_sparkle_draw(led_min, led_max);
    return rgb_matrix_check_finished_leds(led_max);
}

#    endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#endif     // QUANTUM_PAINTER_ENABLE
