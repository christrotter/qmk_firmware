// Copyright 2021 Mikael Manukyan <arm.localhost@gmail.com>
// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "layer_fields.h"

// takes colours laid out like the keymap (key rows top to bottom, then thumbs) and reorders them into ws2812 chain order
#define LEDMAP( \
    L_40, L_41, L_42, L_43, L_44, L_45,                             R_40, R_41, R_42, R_43, R_44, R_45, \
    L_30, L_31, L_32, L_33, L_34, L_35,                             R_30, R_31, R_32, R_33, R_34, R_35, \
    L_20, L_21, L_22, L_23, L_24, L_25,                             R_20, R_21, R_22, R_23, R_24, R_25, \
    L_10, L_11, L_12, L_13, L_14, L_15,                             R_10, R_11, R_12, R_13, R_14, R_15, \
    L_00, L_01, L_02, L_03, L_04,                                   R_00, R_01, R_02, R_03, R_04  \
) { \
    L_35, L_25, L_15, L_45, \
    L_34, L_24, L_14, L_44, \
    L_33, L_23, L_13, L_43, \
    L_32, L_22, L_12, L_42, \
    L_31, L_21, L_11, L_41, \
    L_30, L_20, L_10, L_40, \
    L_04, L_03, L_02, L_01, L_00, \
    R_30, R_20, R_10, R_40, \
    R_31, R_21, R_11, R_41, \
    R_32, R_22, R_12, R_42, \
    R_33, R_23, R_13, R_43, \
    R_34, R_24, R_14, R_44, \
    R_35, R_25, R_15, R_45, \
    R_04, R_03, R_02, R_01, R_00 \
}

// the dpad's leds in chain order (left half's, then right half's)
#define DPADMAP(L_0, L_1, L_2, L_3, R_0, R_1, R_2, R_3) \
    { L_0, L_1, L_2, L_3, R_0, R_1, R_2, R_3 }

#define ___t___ {255, 255} // Transparent color that inherits from lower layers
// off: drawn black over the base effect, and ends the layer walk like a colour does. black itself ({0, 0}) can't be
// used, since it's skipped and shows the base effect (wont-do.md, issue 3). no HSV_* colour has hue 254
#define ___o___ {254, 255}
// base effect: like ___t___ the led shows the rgb matrix effect, but it stops the layer walk, so an ___o___ below
// doesn't turn it off. hue 0 sat 0 is skipped when drawing
#define ___b___ {0, 0}
// a colour with no name, as layers.json's [hue, sat] (gen-layers.py, from qmk-hid-host's Custom…): a function-like
// macro, so its comma stays inside LEDMAP() and DPADMAP()'s arguments
#define LED_HS(h, s) {h, s, 255}

typedef uint8_t ledmap[RGB_MATRIX_LED_COUNT][3];
extern const ledmap ledmaps[];

typedef uint8_t dpadmap[RGB_DPAD_COUNT * 2][3];
extern const dpadmap dpadmaps[];

// the wing's led panel, per layer (layers.json's panelLeds, 5.28.0): each half's logo and the logo's surround, left half
// first
typedef uint8_t panelmap[2][PANEL_PARTS][3];
extern const panelmap panelmaps[];

void set_rgb_ledmap(uint16_t start, uint16_t count, uint8_t val);
void set_rgb_dpadmap(uint16_t start, uint16_t count, uint8_t val);
void set_rgb_range(uint16_t start, uint16_t count, hsv_t hsv, uint8_t val);
hsv_t layer_colour(uint8_t layer);

#if defined(QUANTUM_PAINTER_ENABLE)
// master: switches the leds to the sleep effect while asleep (ui_asleep()), once they've all been replaced
// (sleep_leds.h), and back on waking; call every loop
void rgb_sleep_task(bool asleep);
// master, from shutdown_user on QK_BOOT: lights this half's fins in the palette's steps and flushes them straight away,
// since the rgb task won't run again before the jump
void rgb_boot_fins_show(void);
#endif
