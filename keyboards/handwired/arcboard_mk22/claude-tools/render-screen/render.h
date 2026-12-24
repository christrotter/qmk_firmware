// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// renders the keymap's screens on the mac, pixel for pixel: qmk's own quantum painter, compiled with the system cc
// against the stubs in stub/, drawing into its rgb565 surface (240 x 280, as the st7789) with the keymap's fonts.
// a scene file (scenes/<name>.c) #includes this, stands in for whatever its screen reads (the split, the host, a
// subsystem's state), #includes the keymap's drawing code and defines scenes(), which draws each scene and calls
// screen_save(). fill and the text helpers are ui.c's, copied: keep them in step

#include "quantum.h"
#include "qp.h"
#include "qp_surface.h"
#include "config.h" // the keymap's

#define LCD_WIDTH 240
#define LCD_HEIGHT 280
#define BOTTOM_MARGIN 10
#define CONFIG_X 5
#define CONFIG_CHARS 23
#ifndef UI_FG_COLOUR
#    define UI_FG_COLOUR HSV_WHITE
#endif
#ifndef UI_BG_COLOUR
#    define UI_BG_COLOUR HSV_BLACK
#endif
#if UI_INVERT_COLOURS
#    define UI_FG UI_BG_COLOUR
#    define UI_BG UI_FG_COLOUR
#else
#    define UI_FG UI_FG_COLOUR
#    define UI_BG UI_BG_COLOUR
#endif

extern const uint8_t font_vt323_24[];
extern const uint8_t font_vt323_54[];

// the painter's animations aren't used here
deferred_token defer_exec_advanced(deferred_executor_t *table, size_t table_count, uint32_t delay_ms, deferred_exec_callback callback, void *cb_arg) { return INVALID_DEFERRED_TOKEN; }
bool           cancel_deferred_exec_advanced(deferred_executor_t *table, size_t table_count, deferred_token token) { return true; }
void           deferred_exec_advanced_task(deferred_executor_t *table, size_t table_count, uint32_t *last_execution_time) {}

static painter_device_t      display;
static painter_font_handle_t font, layer_font;
static uint8_t               screen_buffer[SURFACE_REQUIRED_BUFFER_BYTE_SIZE(LCD_WIDTH, LCD_HEIGHT, 16)];
static const char           *screen_dir;

// ui.c's
static void fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t hue, uint8_t sat, uint8_t val) {
    qp_rect(display, x, y, x + w - 1, y + h - 1, hue, sat, val, true);
}
static void text_centred_font(painter_font_handle_t f, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t pad_to, uint8_t fh, uint8_t fs, uint8_t fv, uint8_t bh, uint8_t bs, uint8_t bv) {
    char    buf[24];
    uint8_t len    = MIN(strlen(text), sizeof(buf) - 1);
    uint8_t padded = MAX(len, MIN(pad_to, sizeof(buf) - 1));
    if ((padded - len) % 2 && padded < sizeof(buf) - 1) padded++;
    memset(buf, ' ', padded);
    memcpy(buf + (padded - len) / 2, text, len);
    buf[padded] = '\0';
    qp_drawtext_recolor(display, x + (w - qp_textwidth(f, buf)) / 2, y + (h - f->line_height) / 2, f, buf, fh, fs, fv, bh, bs, bv);
}
static void text_centred(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t pad_to, uint8_t fh, uint8_t fs, uint8_t fv, uint8_t bh, uint8_t bs, uint8_t bv) {
    text_centred_font(font, x, y, w, h, text, pad_to, fh, fs, fv, bh, bs, bv);
}

// the screen as it is now, as <dir>/<name>.rgb565; topng.py puts them side by side, in name order
static void screen_save(const char *name) {
    qp_flush(display);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.rgb565", screen_dir, name);
    FILE *f = fopen(path, "wb");
    fwrite(screen_buffer, 1, sizeof(screen_buffer), f);
    fclose(f);
}

static void scenes(void);

int main(int argc, char **argv) {
    screen_dir = argc > 1 ? argv[1] : ".";
    display    = qp_make_rgb565_surface(LCD_WIDTH, LCD_HEIGHT, screen_buffer);
    qp_init(display, QP_ROTATION_0);
    font       = qp_load_font_mem(font_vt323_24);
    layer_font = qp_load_font_mem(font_vt323_54);
    scenes();
    return 0;
}
