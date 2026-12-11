// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "arcpedals_mk2.h"
#include "keymap.h"
#include "print.h"

#if defined(POINTING_DEVICE_ENABLE)
    // a flick of the ball picks a layer; the pointer never moves. a flick up picked _FUSION until 1.1.0, when the
    // fusion pedals moved into its app profile, so it's free (improvements.md, Ideas)
    report_mouse_t pointing_device_task_user(report_mouse_t mouse_report) {
        int8_t x = 0;
        int8_t y = 0;
        x = mouse_report.x;
        y = mouse_report.y;
        if (x > 100) {
            pedal_layer_move(_SCROLL);
        } else if (x < -100) {
            pedal_layer_move(_MOUSE);
        }
        if (y < -100) {
            pedal_layer_move(_MGMT);
        }
        mouse_report.x = 0;
        mouse_report.y = 0;
        return mouse_report;
    }
#endif
