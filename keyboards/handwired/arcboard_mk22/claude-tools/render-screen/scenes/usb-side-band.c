// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the left half's note that usb belongs in the right one (usb_side_band.c), in the panel's place as ui.c lays it out
#include "render.h"

#define PANEL_Y 99
#define PANEL_H 131
#include "usb_side_band.c"

static void scenes(void) {
    draw_usb_side_band();
    screen_save("usb-side-band");
}
