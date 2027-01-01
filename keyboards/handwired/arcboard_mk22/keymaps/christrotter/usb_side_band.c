// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from ui.c, and by claude-tools/render-screen, which makes a picture of it

// the cable is in the left half. the keyboard works, but the right ball, the pointer, is best on the half with usb (the
// user, 2026-12-31), so it's a note for a while after the start, in yellow rather than a warning's red. drawn once
static void draw_usb_side_band(void) {
    const uint16_t small = font->line_height, big = layer_font->line_height;
    const uint16_t top   = PANEL_Y + (PANEL_H - (small + big + small)) / 2;
    fill(0, PANEL_Y, LCD_WIDTH, PANEL_H, HSV_YELLOW);
    text_centred(0, top, LCD_WIDTH, small, "USB IS BEST IN THE", 0, HSV_BLACK, HSV_YELLOW);
    text_centred_font(layer_font, 0, top + small, LCD_WIDTH, big, "RIGHT", 0, HSV_BLACK, HSV_YELLOW);
    text_centred(0, top + small + big, LCD_WIDTH, small, "HALF, FOR TRACKBALLS", 0, HSV_BLACK, HSV_YELLOW);
}
