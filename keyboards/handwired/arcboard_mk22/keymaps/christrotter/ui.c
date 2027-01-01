// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// included from keymap.c. both halves draw the same screens, except that only the master has the appsense cell, and
// only the slave shows clock.c's time, over the middle panel; the
// state only the master knows (appsense, mouse lock, panel mode, config screen, entering the bootloader) is sent to the
// slave over split rpc. spi writes block the matrix scan, so apart from the one-off full-screen draws, only what has
// changed gets redrawn.

#include <string.h>
#include <qp.h>
#include "lib/lib8tion/lib8tion.h"
#include "qp_st7789.h"
#include "split_util.h"
#include "transactions.h"
#include "version.h"
#include "ui.h"
#include "display_backlight.h"
#include "sync_ui.h"
#include "led_anims.h"
#include "hardware_id.h"
#include "selftest.h"
#include "input_test.h"
#if defined(MEETING_ENABLE)
#    include "meeting.h"
#endif
#if defined(VOLUME_LEDS_ENABLE)
#    include "volume_leds.h"
#endif
#if defined(STORAGE_ENABLE)
#    include "storage.h"
#    include "storage_fs.h"
#endif
#if defined(STORAGE_EEPROM)
#    include "storage_eeprom.h"
#endif
#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
#    include "rgb_ledmaps.h"
#endif
#include "layers_run.h"

#include "graphics/vt323-24.qff.h"
#include "graphics/vt323-54.qff.h"
#include "graphics/qmk-logo-mono.qgf.h"
// bongocat: keyboards/kbdfans/odin75/lib/bongocat.c (HorrorTroll, GPL-2.0-or-later), scaled up 2x. its prep frame
// (both paws up) is the base; its two tap frames only differ from it in one paw each, so those are cut out as sprites
#include "graphics/bongo-base.qgf.h"
#include "graphics/bongo-left-up.qgf.h"
#include "graphics/bongo-left-down.qgf.h"
#include "graphics/bongo-right-up.qgf.h"
#include "graphics/bongo-right-down.qgf.h"
#if defined(CLOCK_ENABLE)
#    include "graphics/clock-glyphs.h" // the slave's clock digits, from claude-tools/make-clock-glyphs.py
#endif

enum ui_panel_mode {
    UI_PANEL_SPARKLE,
    UI_PANEL_BONGOCAT,
    UI_PANEL_COUNT,
};

enum ui_sparkle_palette {
    UI_SPARKLE_RAINBOW, // the whole hue wheel, drifting
    UI_SPARKLE_BLUE_PURPLE_RED,
    UI_SPARKLE_RED_GREEN_BLUE,
    UI_SPARKLE_RED_WHITE_BLUE,
    UI_SPARKLE_REDS,
    UI_SPARKLE_BLUES,
    UI_SPARKLE_GREENS,
    UI_SPARKLE_BLUE_GREY,
    UI_SPARKLE_COUNT,
};

static const char *const sparkle_palette_names[UI_SPARKLE_COUNT] = {
    [UI_SPARKLE_RAINBOW] = "rainbow", [UI_SPARKLE_BLUE_PURPLE_RED] = "blue/purp/red", [UI_SPARKLE_RED_GREEN_BLUE] = "red/grn/blu", [UI_SPARKLE_RED_WHITE_BLUE] = "red/wht/blu",
    [UI_SPARKLE_REDS] = "reds", [UI_SPARKLE_BLUES] = "blues", [UI_SPARKLE_GREENS] = "greens", [UI_SPARKLE_BLUE_GREY] = "blue/grey",
};

#ifndef ARCBOARD_VERSION
#    define ARCBOARD_VERSION "0.0.0" // set from the keyboard's VERSION file in its rules.mk
#endif
#ifndef UI_KEYBOARD_NAME
#    define UI_KEYBOARD_NAME "ARCBOARD MK22"
#endif
#ifndef UI_FG_COLOUR
#    define UI_FG_COLOUR HSV_WHITE
#endif
#ifndef UI_BG_COLOUR
#    define UI_BG_COLOUR HSV_BLACK
#endif
#ifndef UI_PANEL_DEFAULT
#    define UI_PANEL_DEFAULT UI_PANEL_SPARKLE
#endif
#ifndef UI_SPARKLE_PALETTE
#    define UI_SPARKLE_PALETTE UI_SPARKLE_RAINBOW
#endif
#ifndef UI_FLASH_STRIPE_COLOUR
#    define UI_FLASH_STRIPE_COLOUR 36, 255, 255
#endif
#ifndef UI_FLASH_STRIPE_W
#    define UI_FLASH_STRIPE_W 14
#endif
#ifndef UI_FLASH_STRIPE_ROWS
#    define UI_FLASH_STRIPE_ROWS 12
#endif

#if UI_INVERT_COLOURS
#    define UI_FG UI_BG_COLOUR
#    define UI_BG UI_FG_COLOUR
#else
#    define UI_FG UI_FG_COLOUR
#    define UI_BG UI_BG_COLOUR
#endif

#ifndef UI_APPSENSE_PULSE_MS
#    define UI_APPSENSE_PULSE_MS 750 // appsense cell with no connection: one full pulse (there and back) takes this long
#endif
#ifndef UI_HEARTBEAT_TIMEOUT
#    define UI_HEARTBEAT_TIMEOUT 2500 // ms without a heartbeat before appsense counts as off; qmk-hid-host sends one every 1s
#endif
#ifndef UI_APPSENSE_PULSE_TIMEOUT_MS
#    define UI_APPSENSE_PULSE_TIMEOUT_MS 5000 // appsense cell pulses orange this long after losing the connection, then stays red
#endif
#define APPSENSE_PULSE_LEVELS 4 // orange, dark orange, dark grey, black
#define APPSENSE_CONNECTED APPSENSE_PULSE_LEVELS
#define APPSENSE_DISCONNECTED (APPSENSE_PULSE_LEVELS + 1)
#define MESSAGE_PLAIN (APPSENSE_PULSE_LEVELS + 2) // the slave's message area as plain text, no fill
#define APPSENSE_INACTIVE (APPSENSE_PULSE_LEVELS + 3) // the host sees this board but uses another (multiple-boards.md)
#ifndef UI_APPSENSE_INACTIVE_COLOUR
#    define UI_APPSENSE_INACTIVE_COLOUR 170, 255, 170 // medium blue: the host is there and this board is fine, just not the one in use
#endif
#ifndef UI_APPSENSE_CONNECTED_COLOUR
#    define UI_APPSENSE_CONNECTED_COLOUR 92, 255, 200 // between pure HSV_GREEN (looks yellowish on this panel) and 100, 255, 150 (looks grey-green)
#endif

static const uint8_t appsense_pulse[APPSENSE_PULSE_LEVELS][3] = {
    {HSV_ORANGE}, {21, 255, 128}, {0, 0, 64}, {HSV_BLACK},
};

// the step of the orange pulse at this moment, there and back over UI_APPSENSE_PULSE_MS
static uint8_t pulse_step(uint32_t now) {
    const uint8_t step = (now % UI_APPSENSE_PULSE_MS) * (2 * APPSENSE_PULSE_LEVELS - 2) / UI_APPSENSE_PULSE_MS;
    return step < APPSENSE_PULSE_LEVELS ? step : (2 * APPSENSE_PULSE_LEVELS - 2) - step;
}

#ifndef UI_NO_LINK_FLASH_MS
#    define UI_NO_LINK_FLASH_MS 750 // the question mark on the no-connection screen toggles this often
#endif
#ifndef UI_FLASH_PROGRESS_MS
#    define UI_FLASH_PROGRESS_MS 250 // while flashing the other half: how often the bar and the blink are redrawn
#endif
#ifndef UI_MISMATCH_BLINK_MS
#    define UI_MISMATCH_BLINK_MS 750 // the FW MISMATCH band's big word blinks this often
#endif
#ifndef UI_STARTUP_SCREEN_MS
#    define UI_STARTUP_SCREEN_MS 2000 // the startup screen stays up at least this long after boot, even once the link is up
#endif
#ifndef UI_STARTUP_LEAD_MS
#    define UI_STARTUP_LEAD_MS 150 // both halves start the startup sequence this long after the master first reaches the slave, so the start time gets across first
#endif
#ifndef UI_STARTUP_WAIT_MS
#    define UI_STARTUP_WAIT_MS 1000 // the master starts the startup sequence alone if it hasn't reached the slave this long after boot
#endif
#ifndef UI_FADE_MS
#    define UI_FADE_MS 400 // screen changes: the old screen fades out over this long, then the new one fades in over the same
#endif
#ifndef UI_BACKLIGHT_LEVEL
#    define UI_BACKLIGHT_LEVEL DISPLAY_BACKLIGHT_MAX // backlight while awake, 0 to DISPLAY_BACKLIGHT_MAX (1000)
#endif
#ifndef UI_NO_LINK_TIMEOUT_MS
#    define UI_NO_LINK_TIMEOUT_MS 2000 // slave: no state from the master for this long shows the no-connection screen
#endif

#define UI_FRAME_MS 33              // ~30fps; nothing is drawn unless it changed
#define UI_SYNC_MS 250              // master resends its state this often, even if unchanged
#define UI_STARTUP_RETRY_MS 33      // master resends the start time this often until the slave has it, well inside UI_STARTUP_LEAD_MS
#define UI_STARTUP_SLAVE_WAIT_MS (2 * UI_STARTUP_WAIT_MS) // slave: starts alone after this long without a start time; longer than the master's wait, as the master's start time can land after it
#define UI_FLASH_SCREEN_MS 1000     // the usb half goes dark once it resets into the bootloader, so it holds the flashing screen this long first

#define SPARKLE_CELL 8         // the panel is a grid of cells this size
#define SPARKLE_COLS (LCD_WIDTH / SPARKLE_CELL)
#define SPARKLE_MIN 2          // cells repainted per frame while idle
#define SPARKLE_WPM_DIV 6      // plus one more per this many wpm
#define SPARKLE_MAX 24         // up to this many
#define SPARKLE_HUE_CELLS 40   // the base hue moves one step per this many cells painted, so typing speeds the drift up too
#define SPARKLE_HUE_SPREAD 24  // rainbow: cells vary this much either side of the base hue
#define SPARKLE_LEAD_CHANCE 2  // palettes: 1 in this many cells takes the lead colour, which the drift rotates through the palette; the rest pick at random
#define SPARKLE_GLINT_CHANCE 6 // 1 in this many cells flashes white first
#define SPARKLE_GLINT_FRAMES 4 // for this many frames, before settling into a colour
#define SPARKLE_SWITCH_MS 1500 // after a palette change, SPARKLE_MAX cells a frame for this long, so the new one sparkles in quickly
#define BONGO_REST_MS 300  // paws go back up this long after the last keystroke
#define BONGO_LEFT_X 38    // paw sprite positions within the base image
#define BONGO_LEFT_Y 16
#define BONGO_RIGHT_X 116
#define BONGO_RIGHT_Y 28

// 240x280 portrait. the bezel rounds the corners off with a 5mm (~43px) radius, so the top and bottom rows are tall
// enough to keep their text clear of it
#define BORDER 4
#define ROW_A_H 55 // layer, drawn in the big font (its 45px line is ~80% of this)
#define ROW_B_Y (ROW_A_H + BORDER)
#define ROW_B_H 36 // mouse lock | dragscroll
#define PANEL_Y (ROW_B_Y + ROW_B_H + BORDER)
#define ROW_C_H 36 // scans | appsense
#define BOTTOM_MARGIN 10 // the cover panel hides the bottom ~1.5mm of the screen, so nothing is drawn there
#define ROW_C_Y (LCD_HEIGHT - BOTTOM_MARGIN - ROW_C_H)
#define PANEL_H (ROW_C_Y - BORDER - PANEL_Y)
#define COL_W ((LCD_WIDTH - BORDER) / 2)
#define COL2_X (COL_W + BORDER)
#define SCANS_W 86
#define APPSENSE_X (SCANS_W + BORDER)

typedef struct { // the yes/no ones are bits, as all of it has to fit one split rpc (32 bytes)
    uint8_t panel_mode;
    uint8_t sparkle_palette;
    uint8_t taps; // keypresses, counted while bongocat is showing
    bool    heartbeat : 1;
    bool    host_inactive : 1; // the host's _INACTIVE arrives and its heartbeat doesn't: another board is the active one
    bool    mouse_lock : 1;
    bool    bootloader : 1; // the master is about to jump to its bootloader
    bool    flash_run : 1;  // the menu-bar app is running a flash (firmware_flash_run): the panel shows construction stripes
    bool    config : 1;     // showing the config screen
    uint8_t config_tab;  // the config screen's tab (config_tabs[]); both halves are built alike
    uint8_t config_line; // the config screen's highlighted line (enum config_line), or CONFIG_ON_TABS for the tab strip
    uint8_t config_scroll; // the config screen's line in its top row
    uint8_t selftest_run;  // the self-test's run, counted up from DIAG; each half runs it again when it changes (selftest.c)
    bool    sleep : 1;      // UI_SLEEP: asleep without waiting for SCREEN_TIMEOUT, until the next input
    uint8_t demo : 2;       // demo mode, a led_demo_t (led_anims.c, R5), since demo_at (g_rgb_timer)
    uint32_t demo_at;
    // ms from this message until both halves start the startup sequence, 0 once it has started, UI_STARTUP_UNKNOWN
    // until the master has picked a time. a relative time, so it holds even before qmk's sync timer has reached a
    // freshly booted slave. the master only fills it in the copy it sends, so it doesn't count as a change
    uint16_t startup_in;
    sync_ui_state_t sync; // a host sync's fins and message (sync_ui.c)
#if defined(MEETING_ENABLE)
    meeting_state_t meeting; // the meeting keys' leds (meeting.c)
#endif
#if defined(VOLUME_LEDS_ENABLE)
    volume_leds_t volume; // the computer's volume, and the encoders that show it (volume_leds.c)
#endif
#if defined(HAPTIC_ENABLE)
    uint8_t haptic_effects[HAPTIC_DEVICE_COUNT]; // the master's, so the slave can show and save them (haptics.c)
#endif
} ui_state_t;
_Static_assert(sizeof(ui_state_t) <= RPC_M2S_BUFFER_SIZE, "ui_state_t doesn't fit the split rpc buffer");

static ui_state_t ui_state = {.panel_mode = UI_PANEL_DEFAULT, .sparkle_palette = UI_SPARKLE_PALETTE};
static bool       link_up  = false; // the startup screen stays up until the split link is
// both halves start the startup sequence (screen fade in, key and fin charge up, chime) at the same moment, so they
// stay in step even if one finished its init later. startup_at is in this half's own timer. the slave's are set from
// the master's sync, on the serial thread
static uint32_t          startup_booted;       // when ui_post_init ran, for the waits before starting alone
static volatile uint32_t startup_at;           // when the startup sequence begins on this half
static volatile bool     startup_timed;        // startup_at is set
static volatile bool     startup_begun;        // startup_at has passed; the slave then ignores new start times
static bool              startup_alone;        // master: started without reaching the slave, so the startup screen doesn't wait for the link
static bool              startup_up = true;    // the startup screen is still showing, so the fins run their startup sequence
static uint16_t   startup_fade = 1000;  // how lit the startup screen is while it fades out, 0-1000, for the fins to follow
static uint32_t   last_rx;              // when the other half last answered: the master's state arriving (slave) or a send succeeding (master)

// the config screen's GLITCH and LINK GAP lines, since boot, RAM only: how often the normal panel was swapped out for a
// moment (the slave's screen flicker, issue 44), and the longest wait between answers from the other half, against
// UI_NO_LINK_TIMEOUT_MS. the gap is written on the serial thread on the slave, so it's volatile
static struct {
    uint16_t no_link, flash_run, mismatch, selftest; // times each took the panel's place
} glitches;
static volatile uint32_t link_gap_max; // ms

// a new answer from the other half at now: the gap since the last one, once the link has been up
static void note_rx(uint32_t now) {
    if (link_up) {
        const uint32_t gap = TIMER_DIFF_32(now, last_rx);
        if (gap > link_gap_max) link_gap_max = gap;
    }
    last_rx = now;
}

static uint8_t sparkle_saved; // the palette this half's eeprom holds, resolved, so a default isn't written back

// what's currently on screen, so labels are only redrawn when their value changes
static struct {
    uint8_t  layer, mouse_lock, dragscroll, heartbeat, panel_mode, appsense_fill;
    uint16_t layers_generation;     // the layers last drawn in the layer cell, for their labels
    uint16_t config_app_generation; // the layers last drawn on the config screen
    uint8_t  config_flash;          // storage self-test result last drawn on the config screen
    uint8_t  config_fails;          // sync fail count last drawn on the config screen
    uint8_t  config_sparkle;        // sparkle palette last drawn on the config screen
    uint8_t  config_host;           // the host line last drawn on the config screen: 0 none, 1 active, 2 inactive
    uint32_t config_other;          // the other half's lines last drawn: 0 link down, else 1 + a sum of its chip id
    uint16_t config_selftest;       // selftest_generation() last drawn on the config screen
    uint16_t config_inputs;         // input_test_generation() last drawn on the config screen
    uint32_t config_glitch;         // the glitch counts last drawn on the config screen, summed
    uint32_t config_link_gap;       // the longest link gap last drawn on the config screen, ms
#if defined(HAPTIC_ENABLE)
    uint8_t  config_haptic[HAPTIC_DEVICE_COUNT]; // haptic effects last drawn on the config screen
#endif
#if defined(POINTING_DEVICE_ENABLE)
    uint16_t config_cpi[KB_CPI_COUNT]; // trackball cpi settings last drawn on the config screen
#endif
    char     message[16];           // the slave's message area (row C)
    uint8_t  message_fill;          // its background: MESSAGE_PLAIN, a pulse step or APPSENSE_DISCONNECTED
    uint16_t config_files;          // storage_fs_generation() last drawn on the config screen
    char     clock[5]; // hh:mm
    uint32_t scans;
} drawn;

static painter_device_t       display;
static painter_font_handle_t  font;
static painter_font_handle_t  layer_font;
static painter_image_handle_t logo;
static painter_image_handle_t bongo_base;
static painter_image_handle_t bongo_left[2]; // [0] up, [1] down
static painter_image_handle_t bongo_right[2];



static void fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t hue, uint8_t sat, uint8_t val) {
    qp_rect(display, x, y, x + w - 1, y + h - 1, hue, sat, val, true);
}

// glyphs are drawn opaque, so text padded out to a fixed number of characters overwrites the previous value
// without having to clear the cell first
static void text_centred_font(painter_font_handle_t f, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t pad_to, uint8_t fh, uint8_t fs, uint8_t fv, uint8_t bh, uint8_t bs, uint8_t bv) {
    char    buf[24];
    uint8_t len    = MIN(strlen(text), sizeof(buf) - 1);
    uint8_t padded = MAX(len, MIN(pad_to, sizeof(buf) - 1));
    // an odd number of spaces can't be split evenly, which would put the text half a character left of centre
    if ((padded - len) % 2 && padded < sizeof(buf) - 1) padded++;
    memset(buf, ' ', padded);
    memcpy(buf + (padded - len) / 2, text, len);
    buf[padded] = '\0';
    qp_drawtext_recolor(display, x + (w - qp_textwidth(f, buf)) / 2, y + (h - f->line_height) / 2, f, buf, fh, fs, fv, bh, bs, bv);
}

static void text_centred(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t pad_to, uint8_t fh, uint8_t fs, uint8_t fv, uint8_t bh, uint8_t bs, uint8_t bv) {
    text_centred_font(font, x, y, w, h, text, pad_to, fh, fs, fv, bh, bs, bv);
}

static void filled_cell(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t fh, uint8_t fs, uint8_t fv, uint8_t bh, uint8_t bs, uint8_t bv) {
    fill(x, y, w, h, bh, bs, bv);
    text_centred(x, y, w, h, text, 0, fh, fs, fv, bh, bs, bv);
}

static void toggle_cell(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, bool on) {
    if (on) {
        filled_cell(x, y, w, h, text, UI_BG, UI_FG);
    } else {
        filled_cell(x, y, w, h, text, UI_FG, UI_BG);
    }
}

// a pulse step, or connected (green) / disconnected (red), as a cell's background
static void alert_cell(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const char *text, uint8_t fill) {
    if (fill == APPSENSE_CONNECTED) {
        filled_cell(x, y, w, h, text, HSV_WHITE, UI_APPSENSE_CONNECTED_COLOUR);
    } else if (fill == APPSENSE_INACTIVE) {
        filled_cell(x, y, w, h, text, HSV_WHITE, UI_APPSENSE_INACTIVE_COLOUR);
    } else if (fill == APPSENSE_DISCONNECTED) {
        filled_cell(x, y, w, h, text, HSV_WHITE, HSV_RED);
    } else {
        const uint8_t *c = appsense_pulse[fill];
        filled_cell(x, y, w, h, text, HSV_WHITE, c[0], c[1], c[2]);
    }
}

// the startup, flashing and config screens: a top row, the middle, and a bottom row
static void draw_static_frame(void) {
    fill(0, 0, LCD_WIDTH, LCD_HEIGHT, UI_BG);
    fill(0, ROW_A_H, LCD_WIDTH, BORDER, UI_FG);
    fill(0, ROW_C_Y - BORDER, LCD_WIDTH, BORDER, UI_FG);
}

static void draw_version(uint16_t y, uint16_t h) {
    // semver build metadata: the git hash tells apart builds of one version. its first 6 digits, which git can look up
    // (a suffix can't be), and without qmk's trailing * for uncommitted changes
    char version[24];
    snprintf(version, sizeof(version), "v%s+%.6s", ARCBOARD_VERSION, QMK_GIT_HASH);
    text_centred(0, y, LCD_WIDTH, h, version, 0, UI_FG, UI_BG);
}

// the startup and flashing screens: version | logo | one or two lines of text
static void draw_static_screen(painter_image_handle_t image, const char *line1, const char *line2) {
    const uint16_t mid_y = ROW_A_H + BORDER;
    const uint16_t mid_h = ROW_C_Y - BORDER - mid_y;

    draw_static_frame();
    draw_version(0, ROW_A_H);
    qp_drawimage_recolor(display, (LCD_WIDTH - image->width) / 2, mid_y + (mid_h - image->height) / 2, image, UI_FG, UI_BG);
    if (line2) {
        // two lines of the 24px font don't fit in the row, so the second sits partly in the margin
        text_centred(0, ROW_C_Y, LCD_WIDTH, font->line_height, line1, 0, UI_FG, UI_BG);
        text_centred(0, ROW_C_Y + font->line_height - 4, LCD_WIDTH, font->line_height, line2, 0, UI_FG, UI_BG);
    } else {
        text_centred(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, line1, 0, UI_FG, UI_BG);
    }
}

static void draw_startup(void) {
    draw_static_screen(logo, UI_KEYBOARD_NAME, NULL);
}

// the flashing screen: the version, then a red band like the mismatch one, DO NOT (big) / UNPLUG THE CABLE, in place of
// the logo, and "Flashing" under it. the big, blinking words are DO NOT, so a glance doesn't read as an order to unplug. the slave shows it while the master's in its bootloader, the big word blinking white
// and black (ui_task), as the host app's band does: unplugging then would cut the copy short (build-and-flash.md). the
// half being flashed shows it, unblinking, until it resets
#define FLASHING_MID_Y (ROW_A_H + BORDER)
#define FLASHING_MID_H (ROW_C_Y - BORDER - FLASHING_MID_Y)

static uint16_t flashing_top(void) {
    return FLASHING_MID_Y + (FLASHING_MID_H - (layer_font->line_height + font->line_height)) / 2;
}

static void draw_flashing_word(bool lit) {
    const uint16_t top = flashing_top();
    if (lit) {
        text_centred_font(layer_font, 0, top, LCD_WIDTH, layer_font->line_height, "DO NOT", 0, HSV_WHITE, HSV_RED);
    } else {
        text_centred_font(layer_font, 0, top, LCD_WIDTH, layer_font->line_height, "DO NOT", 0, HSV_BLACK, HSV_RED);
    }
}

static void draw_flashing(void) {
    const uint16_t top = flashing_top();
    draw_static_frame();
    draw_version(0, ROW_A_H);
    fill(0, FLASHING_MID_Y, LCD_WIDTH, FLASHING_MID_H, HSV_RED);
    draw_flashing_word(true);
    text_centred(0, top + layer_font->line_height, LCD_WIDTH, font->line_height, "UNPLUG THE CABLE", 0, HSV_WHITE, HSV_RED);
    text_centred(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, "Flashing", 0, UI_FG, UI_BG);
}

// no-connection panel: a 48x24 pixel-art usb-c plug pulled out of its socket, with a flashing red question mark
#define PLUG_W 48
#define PLUG_H 24
#define PLUG_PX 3
#define PLUG_X ((LCD_WIDTH - PLUG_W * PLUG_PX) / 2)
#define PLUG_Y (PANEL_Y + (PANEL_H - PLUG_H * PLUG_PX) / 2)
#define QMARK_PX 16

enum { PX_BLACK, PX_BODY, PX_RING, PX_PRONG, PX_SHELL };

static const uint8_t plug_hsv[][3] = {[PX_BLACK] = {0, 0, 0}, [PX_BODY] = {140, 45, 174}, [PX_RING] = {138, 89, 122}, [PX_PRONG] = {30, 209, 255}, [PX_SHELL] = {140, 20, 220}};

static const char *const qmark_glyph[7] = {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."};

// dy is the distance from the centre line, in half pixels (1..23), so the shapes stay symmetric
static uint8_t plug_base(int x, int y) {
    if (y < 0 || y >= PLUG_H) return PX_BLACK;
    const int dy = y * 2 - (PLUG_H - 1) < 0 ? (PLUG_H - 1) - y * 2 : y * 2 - (PLUG_H - 1);
    if (x <= 7) return dy <= 5 ? PX_BODY : PX_BLACK;                                           // cable
    if (x <= 15) return dy <= 11 ? PX_BODY : PX_BLACK;                                         // strain relief
    if (x <= 23) return dy <= 15 ? PX_RING : PX_BLACK;                                         // overmould
    if (x <= 33) {                                                                             // metal shell, rounded at the tip
        if (dy > (x == 33 ? 7 : 9)) return PX_BLACK;
        if (x >= 27 && dy <= 5) return (x >= 28 && dy <= 1) ? PX_PRONG : PX_RING;              // hollow with the contact tongue
        return PX_SHELL;
    }
    if (x <= 37) return PX_BLACK;                                                              // gap
    if (dy > 13) return PX_BLACK;                                                              // socket, seen side-on
    if (x <= 39) return dy <= 3 ? PX_BLACK : PX_RING;                                          // rim with a slot in it
    if (x <= 45 && dy <= 3) return dy <= 1 ? PX_PRONG : PX_BLACK;                              // the slot, with its tongue
    return PX_SHELL;
}

// light from the top: a pixel with empty space above it is a highlight, empty space within two below it a shadow
enum { SHADE_FLAT, SHADE_HI, SHADE_LO };
static uint8_t plug_pixel(uint8_t x, uint8_t y) {
    const uint8_t c = plug_base(x, y);
    if (c == PX_BLACK) return 0;
    uint8_t shade = SHADE_FLAT;
    if (plug_base(x, y - 1) == PX_BLACK) shade = SHADE_HI;
    else if (plug_base(x, y + 1) == PX_BLACK || plug_base(x, y + 2) == PX_BLACK) shade = SHADE_LO;
    return c * 3 + shade;
}

static void plug_colour(uint8_t code, uint8_t *h, uint8_t *sat, uint8_t *v) {
    const uint8_t *c = plug_hsv[code / 3];
    int            val = c[2], s = c[1];
    if (code % 3 == SHADE_HI) {
        val += 40;
        s -= 15;
    } else if (code % 3 == SHADE_LO) {
        val -= 45;
    }
    *h   = c[0];
    *sat = s < 0 ? 0 : s;
    *v   = val > 255 ? 255 : (val < 0 ? 0 : val);
}

// the mark's black outline is one unit wide; the mark is drawn on a grid of these units, outline included
#define QMARK_UNIT 4
#define QMARK_UPC (QMARK_PX / QMARK_UNIT) // units per glyph cell
#define QMARK_UW (5 * QMARK_UPC + 2)
#define QMARK_UH (7 * QMARK_UPC + 2)
#define QMARK_X ((LCD_WIDTH - 5 * QMARK_PX) / 2 - QMARK_UNIT)
#define QMARK_Y (PANEL_Y + (PANEL_H - 7 * QMARK_PX) / 2 - QMARK_UNIT)

static bool qmark_red(int u, int v) {
    if (u < 1 || v < 1 || u > 5 * QMARK_UPC || v > 7 * QMARK_UPC) return false;
    return qmark_glyph[(v - 1) / QMARK_UPC][(u - 1) / QMARK_UPC] == '#';
}

// 0 = not part of the mark, 1 = outline, 2 = red
static uint8_t qmark_unit(int u, int v) {
    if (qmark_red(u, v)) return 2;
    for (int dv = -1; dv <= 1; dv++) {
        for (int du = -1; du <= 1; du++) {
            if (qmark_red(u + du, v + dv)) return 1;
        }
    }
    return 0;
}

// the plug, clipped to columns x0..x1-1. the panel is drawn to directly, so each pixel is written once, in its
// final colour; wiping first and redrawing shows as a visible redraw
static void draw_plug(uint16_t x0, uint16_t x1) {
    for (uint8_t y = 0; y < PLUG_H; y++) {
        for (uint8_t x = 0; x < PLUG_W;) {
            const uint8_t c = plug_pixel(x, y);
            uint8_t       e = x + 1;
            while (e < PLUG_W && plug_pixel(e, y) == c) e++;
            uint16_t l = PLUG_X + x * PLUG_PX, r = PLUG_X + e * PLUG_PX;
            x          = e;
            if (l < x0) l = x0;
            if (r > x1) r = x1;
            if (l >= r) continue;
            uint8_t h, sat, v;
            plug_colour(c, &h, &sat, &v);
            fill(l, PLUG_Y + y * PLUG_PX, r - l, PLUG_PX, h, sat, v);
        }
    }
}

static void draw_no_link(bool mark, bool full) {
    const uint16_t bw = QMARK_UW * QMARK_UNIT, bh = QMARK_UH * QMARK_UNIT;
    if (full) {
        fill(0, PANEL_Y, LCD_WIDTH, PANEL_H, 0, 0, 0);
        draw_plug(0, LCD_WIDTH);
        // a loose cable, or halves on firmware that can't talk to each other (build-and-flash.md: a flash that skipped
        // a half after a split link change)
        text_centred(0, PANEL_Y + PANEL_H - font->line_height, LCD_WIDTH, font->line_height, "CABLE? FW MISMATCH?", 0, 0, 0, 255, 0, 0, 0);
    } else if (!mark) {
        // put back what the mark covered: black above and below the plug, the plug itself in between
        if (QMARK_Y < PLUG_Y) fill(QMARK_X, QMARK_Y, bw, PLUG_Y - QMARK_Y, 0, 0, 0);
        if (QMARK_Y + bh > PLUG_Y + PLUG_H * PLUG_PX) fill(QMARK_X, PLUG_Y + PLUG_H * PLUG_PX, bw, QMARK_Y + bh - (PLUG_Y + PLUG_H * PLUG_PX), 0, 0, 0);
        draw_plug(QMARK_X, QMARK_X + bw);
    }
    if (!mark) {
        return;
    }
    // runs of outline or red per unit row, drawn straight over the plug
    for (int v = 0; v < QMARK_UH; v++) {
        for (int u = 0; u < QMARK_UW;) {
            const uint8_t k = qmark_unit(u, v);
            int           e = u + 1;
            while (e < QMARK_UW && qmark_unit(e, v) == k) e++;
            if (k) {
                fill(QMARK_X + u * QMARK_UNIT, QMARK_Y + v * QMARK_UNIT, (e - u) * QMARK_UNIT, QMARK_UNIT, 0, k == 2 ? 255 : 0, k == 2 ? 255 : 0);
            }
            u = e;
        }
    }
}

// a red band across the whole panel, in place of the panel until what it says is put right: a line, a big word and what
// to do. the band is drawn once (full); after that only the big word blinks, white and black, so each blink is a short
// spi write
static void draw_band(bool lit, bool full, const char *above, const char *word, const char *action) {
    const uint16_t small = font->line_height, big = layer_font->line_height;
    const uint16_t top   = PANEL_Y + (PANEL_H - (small + big + small)) / 2;
    if (full) {
        fill(0, PANEL_Y, LCD_WIDTH, PANEL_H, HSV_RED);
        text_centred(0, top, LCD_WIDTH, small, above, 0, HSV_WHITE, HSV_RED);
        text_centred(0, top + small + big, LCD_WIDTH, small, action, 0, HSV_WHITE, HSV_RED);
    }
    if (lit) {
        text_centred_font(layer_font, 0, top + small, LCD_WIDTH, big, word, 0, HSV_WHITE, HSV_RED);
    } else {
        text_centred_font(layer_font, 0, top + small, LCD_WIDTH, big, word, 0, HSV_BLACK, HSV_RED);
    }
}

// the halves run different firmware (firmware.c). meant to be too annoying to live with (build-and-flash.md)
static void draw_mismatch(bool lit, bool full, fw_match_t match) {
    draw_band(lit, full, "FIRMWARE", "MISMATCH", match == FW_MISMATCH_FLASH_THIS ? "FLASH THIS HALF" : match == FW_MISMATCH_FLASH_OTHER ? "FLASH OTHER HALF" : "FLASH BOTH HALVES");
}

// both halves' switches say the same side. usb is normally on the right half, so of two lefts that one's is wrong, and of
// two rights the other's. a hint only: usb works on either half
static void draw_same_side(bool lit, bool full) {
    const bool left = is_keyboard_left();
    draw_band(lit, full, "BOTH SET TO", left ? "LEFT" : "RIGHT", left == is_keyboard_master() ? "CHECK THIS SWITCH" : "CHECK OTHER SWITCH");
}

// the config screen's lines, every tab's, grouped by tab (config_tabs[]) and top to bottom within one
enum config_line {
    // general: which board this is, for telling boards apart (multiple-boards.md)
    CONFIG_SERIAL,  // this half's usb serial, as the host shows it: the chip id's first 6 bytes
    CONFIG_SERIAL2, // and its last 6
    CONFIG_HALF,    // left or right, and whether it has usb
    CONFIG_HOST,    // whether the host uses this board, or sees it and uses another
    CONFIG_OTHER,         // the other half: which, or that the split link is down
    CONFIG_OTHER_SERIAL,  // its usb serial (firmware.c swaps the chip ids), first 6 bytes
    CONFIG_OTHER_SERIAL2, // and its last 6
#if defined(HAPTIC_ENABLE)
    // haptic: one line per device, by enum haptic_device
    CONFIG_HAPTIC,
    CONFIG_HAPTIC_LAST = CONFIG_HAPTIC + HAPTIC_DEVICE_COUNT - 1,
#endif
#if defined(POINTING_DEVICE_ENABLE)
    // mouse
    CONFIG_RBALL,
    CONFIG_LBALL,
    CONFIG_DRAGSCRL,
#endif
    // diag
    CONFIG_STORAGE, // where the settings live, and which half: first, so the top half stays readable on a cracked panel
    CONFIG_SELFTEST, // the self-test's summary; right runs it again on both halves (selftest.c, input-test.md)
    CONFIG_SELFTEST_CHECK, // one line per check, by selftest_check_t; FLASH has its own line below
    CONFIG_SELFTEST_LAST = CONFIG_SELFTEST_CHECK + SELFTEST_SHOWN - 1,
    CONFIG_INPUTS, // the input test's last result; right starts it (input_test.c)
    CONFIG_SPARKLE,
#if defined(STORAGE_EEPROM)
    CONFIG_EE, // issue 35's diagnostic
#endif
    CONFIG_FLASH,
    CONFIG_FILES,
    CONFIG_FAILS,
    CONFIG_SCANS,
    CONFIG_APPSENSE,
    CONFIG_GLITCH,   // the normal panel's swaps since boot (issue 44)
    CONFIG_LINK_GAP, // the longest wait for the other half since boot
    CONFIG_LINES,
};
#define CONFIG_ON_TABS 0xFF // config_line while the tab strip is highlighted, above a tab's first line

// the tabs along the top row, left to right; a tab whose feature is off isn't there
static const struct {
    const char *name;
    uint8_t     first, end; // its lines, enum config_line, end excluded
} config_tabs[] = {
    {"GENERAL", CONFIG_SERIAL, CONFIG_OTHER_SERIAL2 + 1},
#if defined(HAPTIC_ENABLE)
    {"HAPTIC", CONFIG_HAPTIC, CONFIG_HAPTIC_LAST + 1},
#endif
#if defined(POINTING_DEVICE_ENABLE)
    {"MOUSE", CONFIG_RBALL, CONFIG_DRAGSCRL + 1},
#endif
    {"DIAG", CONFIG_STORAGE, CONFIG_LINK_GAP + 1},
};
#define CONFIG_TABS (sizeof(config_tabs) / sizeof(config_tabs[0]))
#define CONFIG_X 5      // 23 characters wide
#define CONFIG_CHARS 23 // every line is padded to the screen's width, so the highlight is one solid bar
#define CONFIG_ROWS 8   // lines on screen at once: 8 fit the middle at 20px per line; a longer tab scrolls
#define CONFIG_TAB_UNDERLINE 2 // px under the current tab while the highlight is on a line, so it still shows which tab

static uint16_t config_top;                                  // the first row's y
static char     config_text[CONFIG_LINES][CONFIG_CHARS + 1]; // every line's text, on screen or not, to redraw it when the highlight moves, the screen scrolls or the tab changes
static uint8_t  config_tab;                                  // the tab drawn
static uint8_t  config_lit;                                  // the line drawn highlighted (inverted), or CONFIG_ON_TABS
static uint8_t  config_scroll;                               // the line drawn in the top row
static uint8_t  config_tab_offset;                           // the tab strip's first character on screen, when it's wider than the screen

// a tab from the sync; a half on another build could send one this half doesn't have
static uint8_t config_tab_index(uint8_t tab) {
    return tab < CONFIG_TABS ? tab : 0;
}

// one whole row, margins included, inverted if its line is the highlighted one; blank past the tab's last line
static void config_draw_row(uint8_t row) {
    static const uint8_t fg[3] = {UI_FG}, bg[3] = {UI_BG};
    const uint8_t        line  = config_scroll + row;
    const bool           shown = line < config_tabs[config_tab].end;
    const uint8_t       *ink = shown && line == config_lit ? bg : fg, *paper = shown && line == config_lit ? fg : bg;
    const uint16_t       y   = config_top + row * font->line_height;
    char                 buf[CONFIG_CHARS + 1];

    snprintf(buf, sizeof(buf), "%-*s", CONFIG_CHARS, shown ? config_text[line] : "");
    const int16_t w = qp_drawtext_recolor(display, CONFIG_X, y, font, buf, ink[0], ink[1], ink[2], paper[0], paper[1], paper[2]);
    fill(0, y, CONFIG_X, font->line_height, paper[0], paper[1], paper[2]);
    if (w > 0 && CONFIG_X + w < LCD_WIDTH) {
        fill(CONFIG_X + w, y, LCD_WIDTH - CONFIG_X - w, font->line_height, paper[0], paper[1], paper[2]);
    }
}

// one line, if it's on screen: in the tab drawn, and scrolled into view
static void config_draw_line(uint8_t line) {
    if (line >= config_tabs[config_tab].end || line < config_scroll || line >= config_scroll + CONFIG_ROWS) return; // also a highlight from a half on another build
    config_draw_row(line - config_scroll);
}

static void config_set_line(uint8_t line, const char *text) {
    snprintf(config_text[line], sizeof(config_text[line]), "%.*s", CONFIG_CHARS, text);
    config_draw_line(line);
}

// the top row: every tab's name, the current one inverted while the highlight is on the strip and underlined while it's
// on a line. wider than the screen, the strip scrolls just enough to show the current tab whole
static void config_draw_tabs(void) {
    static const uint8_t fg[3] = {UI_FG}, bg[3] = {UI_BG};
    char                 strip[CONFIG_TABS * 12 + 1]; // each name padded by a space either side
    uint8_t              start[CONFIG_TABS + 1];      // each tab's first character in the strip, then the strip's length
    uint8_t              len = 0;
    for (uint8_t i = 0; i < CONFIG_TABS; i++) {
        start[i] = len;
        len += snprintf(strip + len, sizeof(strip) - len, " %.10s ", config_tabs[i].name);
    }
    start[CONFIG_TABS] = len;

    const uint16_t char_w = qp_textwidth(font, " ");
    const uint8_t  fit    = MIN(LCD_WIDTH / char_w, sizeof(strip) - 1);
    const uint8_t  tab    = config_tab;
    if (start[tab] < config_tab_offset) {
        config_tab_offset = start[tab];
    } else if (start[tab + 1] > config_tab_offset + fit) {
        config_tab_offset = start[tab + 1] - fit;
    }
    config_tab_offset = MIN(config_tab_offset, len > fit ? len - fit : 0);

    // the visible window in three pieces, so the current tab can be drawn in its own colours
    const uint8_t  cut[4] = {config_tab_offset, MAX(start[tab], config_tab_offset), MIN(start[tab + 1], config_tab_offset + fit), config_tab_offset + fit};
    const uint16_t y      = (ROW_A_H - font->line_height) / 2;
    const bool     lit    = config_lit == CONFIG_ON_TABS;
    char           piece[sizeof(strip)];
    fill(0, y + font->line_height, LCD_WIDTH, CONFIG_TAB_UNDERLINE, UI_BG); // the last tab's underline, wherever it was
    for (uint8_t i = 0; i < 3; i++) {
        if (cut[i + 1] <= cut[i]) continue;
        const uint8_t  n     = cut[i + 1] - cut[i];
        const bool     cur   = i == 1;
        const uint8_t *ink   = cur && lit ? bg : fg, *paper = cur && lit ? fg : bg;
        const uint16_t x     = (cut[i] - config_tab_offset) * char_w;
        // past the strip's end (a short strip) is blank
        snprintf(piece, sizeof(piece), "%-*.*s", n, cut[i] < len ? MIN(n, len - cut[i]) : 0, cut[i] < len ? strip + cut[i] : "");
        qp_drawtext_recolor(display, x, y, font, piece, ink[0], ink[1], ink[2], paper[0], paper[1], paper[2]);
        if (cur && !lit) {
            fill(x, y + font->line_height, n * char_w, CONFIG_TAB_UNDERLINE, UI_FG);
        }
    }
    if (fit * char_w < LCD_WIDTH) {
        fill(fit * char_w, y, LCD_WIDTH - fit * char_w, font->line_height, UI_BG);
    }
}

// a chip id over two lines, SERIAL then its second half under it, as draw_config shows this half's
static void config_serial_lines(uint8_t first, const uint8_t *b) {
    char line[CONFIG_CHARS + 1];
    snprintf(line, sizeof(line), "SERIAL   %02X%02X %02X%02X %02X%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
    config_set_line(first, line);
    snprintf(line, sizeof(line), "         %02X%02X %02X%02X %02X%02X", b[6], b[7], b[8], b[9], b[10], b[11]);
    config_set_line(first + 1, line);
}

// the other half: which it is and its serial while the split link is up, else that it's down. firmware.c has its chip
// id once the halves have swapped them (a second or so after the link comes up)
static void config_other_lines(void) {
    uint8_t        id[12];
    const bool     linked = firmware_other_connected();
    const bool     known  = linked && firmware_other_uid(id);
    uint32_t       sig    = linked ? 1 : 0;
    if (known) {
        for (uint8_t i = 0; i < sizeof(id); i++) sig += (uint32_t)id[i] << (i % 4 * 8);
        sig |= 0x80000000; // never 0 or 1
    }
    if (drawn.config_other == sig) return;
    drawn.config_other = sig;
    if (!linked) {
        config_set_line(CONFIG_OTHER, "link down");
        config_set_line(CONFIG_OTHER_SERIAL, "");
        config_set_line(CONFIG_OTHER_SERIAL + 1, "");
        return;
    }
    config_set_line(CONFIG_OTHER, is_keyboard_left() ? "OTHER    RIGHT" : "OTHER    LEFT");
    if (known) {
        config_serial_lines(CONFIG_OTHER_SERIAL, id);
    } else {
        config_set_line(CONFIG_OTHER_SERIAL, "SERIAL   asking");
        config_set_line(CONFIG_OTHER_SERIAL + 1, "");
    }
}

// this half's settings, plus the live scan rate and appsense state, over tabs. the fixed lines are drawn once on
// entering the screen, the live ones (and the settings the dpad changes) by config_live_task. UI_CONFIG again, or
// leaving _MGMT, goes back
static void draw_config(void) {
    const uint16_t mid_y = ROW_A_H + BORDER;
    const uint16_t mid_h = ROW_C_Y - BORDER - mid_y;

    draw_static_frame();
    draw_version(ROW_C_Y, ROW_C_H);
    memset(&drawn, 0xFF, sizeof(drawn)); // so the live lines get drawn next
    memset(config_text, 0, sizeof(config_text));

    config_top        = mid_y + (mid_h - CONFIG_ROWS * font->line_height) / 2;
    config_tab        = config_tab_index(ui_state.config_tab);
    config_lit        = ui_state.config_line;
    config_scroll     = ui_state.config_scroll;
    config_tab_offset = 0;
    config_draw_tabs();
    config_draw_line(config_lit); // the bar, even on a line with nothing to show yet
    {
        // the usb serial qmk sends (SERIAL_NUMBER_USE_HARDWARE_ID, tmk_core's usb_descriptor.c): the chip id's bytes as
        // hex, in memory order. the stm32's id is 12 bytes, the rest of hardware_id_t is zero; grouped in fours as
        // qmk-hid-host's app shows it, so the two can be matched by eye
        const hardware_id_t id = get_hardware_id();
        char                line[CONFIG_CHARS + 1];
        config_serial_lines(CONFIG_SERIAL, (const uint8_t *)&id);
        snprintf(line, sizeof(line), "HALF     %-5s %s", is_keyboard_left() ? "LEFT" : "RIGHT", is_keyboard_master() ? "USB" : "");
        config_set_line(CONFIG_HALF, line);
    }
#if defined(STORAGE_EEPROM)
    // settings on the spi flash (keyboard rules.mk STORAGE_EEPROM), not the mcu's internal sector
    config_set_line(CONFIG_STORAGE, is_keyboard_left() ? "EEPROM   SPI LEFT" : "EEPROM   SPI RIGHT");
#else
    config_set_line(CONFIG_STORAGE, is_keyboard_left() ? "EEPROM   MCU LEFT" : "EEPROM   MCU RIGHT");
#endif
#if defined(STORAGE_EEPROM)
    // issue 35: qmk's keymap settings (1400 after a reset, oneshot on), the log entries played back at boot, erases
    // during that playback, failed reads, and writes that didn't read back. drawn on entering the screen
    const storage_eeprom_stats_t *ee = storage_eeprom_stats();
    char                          ee_buf[32]; // the worst case runs past the screen's 23 characters (cut there); real counts don't
    snprintf(ee_buf, sizeof(ee_buf), "EE %04X L%u B%u R%u V%u", keymap_config.raw, ee->log_entries, ee->boot_erases, ee->read_fails, ee->verify_fails);
    config_set_line(CONFIG_EE, ee_buf);
#endif
}

// this half's spi flash self-test (storage.c); live, since the test runs a few seconds after boot
static void config_flash_line(void) {
#if defined(STORAGE_ENABLE)
    const storage_test_t result = storage_test_result();
    if (drawn.config_flash == result) return;
    drawn.config_flash = result;

    char buf[24];
    char detail[16];
    switch (result) {
        case STORAGE_TEST_PENDING:
        case STORAGE_TEST_RUNNING:
            snprintf(detail, sizeof(detail), "testing");
            break;
        case STORAGE_TEST_OK:
            snprintf(detail, sizeof(detail), "ok %ums", storage_erase_ms());
            break;
        case STORAGE_TEST_NO_CHIP:
            snprintf(detail, sizeof(detail), "id %06lX", (unsigned long)storage_jedec_id());
            break;
        case STORAGE_TEST_BUSY_TIMEOUT:
            snprintf(detail, sizeof(detail), "stuck busy");
            break;
        case STORAGE_TEST_ERASE_TIMEOUT:
            snprintf(detail, sizeof(detail), "erase slow");
            break;
        case STORAGE_TEST_NOT_BLANK:
            snprintf(detail, sizeof(detail), "not blank");
            break;
        case STORAGE_TEST_PROGRAM_TIMEOUT:
            snprintf(detail, sizeof(detail), "write slow");
            break;
        case STORAGE_TEST_VERIFY_FAIL:
            snprintf(detail, sizeof(detail), "verify bad");
            break;
    }
    snprintf(buf, sizeof(buf), "FLASH    %-14.14s", detail);
    config_set_line(CONFIG_FLASH, buf);
#endif
}

// this half's file system (storage_fs.c): boots counted, space used and the last test-file write time, or what it's
// doing, or where it failed
static void config_files_line(void) {
#if defined(STORAGE_ENABLE)
    // generation 0 can't be a real one once anything happened, and the 0xFF fill on entering never matches either
    const uint16_t generation = storage_fs_generation();
    if (drawn.config_files == generation) return;
    drawn.config_files = generation;

    static const char *const steps[] = {"", "mount", "boots", "write", "read", "check"};
    char                     buf[24];
    char                     detail[32]; // cut to 14 characters when drawn
    switch (storage_fs_state()) {
        case STORAGE_FS_OFF:
            snprintf(detail, sizeof(detail), "-");
            break;
        case STORAGE_FS_MOUNTING:
            snprintf(detail, sizeof(detail), "mounting");
            break;
        case STORAGE_FS_TESTING:
            snprintf(detail, sizeof(detail), "testing");
            break;
        case STORAGE_FS_STRESSING: // never set since 4.2.0
        case STORAGE_FS_READY:
            snprintf(detail, sizeof(detail), "%lub %uK %ums", (unsigned long)storage_fs_boots(), storage_fs_used_kb(), storage_fs_write_ms());
            break;
        case STORAGE_FS_FAILED: {
            const storage_fs_step_t step = storage_fs_fail_step();
            snprintf(detail, sizeof(detail), "%s %d", step < sizeof(steps) / sizeof(steps[0]) ? steps[step] : "?", storage_fs_error());
            break;
        }
    }
    snprintf(buf, sizeof(buf), "FILES    %-14.14s", detail);
    config_set_line(CONFIG_FILES, buf);
#endif
}

// this half's self-test (selftest.c): a summary, then a line per check, redrawn when a result changes
static void config_selftest_lines(void) {
    const uint16_t generation = selftest_generation();
    if (drawn.config_selftest == generation) return;
    drawn.config_selftest = generation;

    char                      buf[CONFIG_CHARS + 1];
    char                      detail[20];
    const selftest_results_t *r = selftest_results();
    if (!selftest_done()) {
        snprintf(buf, sizeof(buf), "%-17s%s", "SELFTEST running", ">run");
    } else if (selftest_fails()) {
        snprintf(detail, sizeof(detail), "SELFTEST %u FAIL", selftest_fails());
        snprintf(buf, sizeof(buf), "%-17s%s", detail, ">run");
    } else {
        snprintf(buf, sizeof(buf), "%-17s%s", "SELFTEST ok", ">run");
    }
    config_set_line(CONFIG_SELFTEST, buf);
    for (uint8_t i = 0; i < SELFTEST_SHOWN; i++) {
        selftest_describe(r, i, detail, sizeof(detail));
        snprintf(buf, sizeof(buf), "%-8.8s %.14s", selftest_name(i), detail); // 9 + 14: the screen's 23
        config_set_line(CONFIG_SELFTEST_CHECK + i, buf);
    }
}

// the input test's last result on this half's screen: not run, all ok, or how far it got
static void config_inputs_line(void) {
    const uint16_t generation = input_test_generation();
    if (drawn.config_inputs == generation) return;
    drawn.config_inputs = generation;

    const input_test_view_t *v = input_test_view();
    char                     buf[CONFIG_CHARS + 1];
    char                     detail[20];
    if (v->reason == INPUT_TEST_NEVER) {
        snprintf(detail, sizeof(detail), "INPUTS   not run");
    } else if (v->total >= INPUT_TEST_TOTAL) {
        snprintf(detail, sizeof(detail), "INPUTS   all ok");
    } else {
        snprintf(detail, sizeof(detail), "INPUTS   %u/%u", v->total, INPUT_TEST_TOTAL);
    }
    snprintf(buf, sizeof(buf), "%-17s%s", detail, ">run");
    config_set_line(CONFIG_INPUTS, buf);
}

static void config_live_task(void) {
    char           buf[24];
    const uint32_t scans = get_matrix_scan_rate();

    const uint8_t tab        = config_tab_index(ui_state.config_tab);
    const bool    tabs_stale = tab != config_tab || (config_lit == CONFIG_ON_TABS) != (ui_state.config_line == CONFIG_ON_TABS);
    if (tab != config_tab || config_scroll != ui_state.config_scroll) {
        // every row changes, so redraw them all from the text kept for each line (blank past a short tab's end)
        config_tab    = tab;
        config_lit    = ui_state.config_line;
        config_scroll = ui_state.config_scroll;
        for (uint8_t row = 0; row < CONFIG_ROWS; row++) {
            config_draw_row(row);
        }
    } else if (config_lit != ui_state.config_line) {
        const uint8_t was = config_lit;
        config_lit        = ui_state.config_line;
        config_draw_line(was);
        config_draw_line(config_lit);
    }
    if (tabs_stale) {
        config_draw_tabs(); // the current tab moved, or the highlight went onto the strip or off it
    }
#if defined(POINTING_DEVICE_ENABLE)
    // the master's settings, which the slave gets over the kb config sync
    static const char *const cpi_labels[KB_CPI_COUNT] = {[KB_CPI_RIGHT] = "R BALL", [KB_CPI_LEFT] = "L BALL", [KB_CPI_DRAGSCROLL] = "DRAGSCRL"};
    static const uint8_t     cpi_lines[KB_CPI_COUNT]  = {[KB_CPI_RIGHT] = CONFIG_RBALL, [KB_CPI_LEFT] = CONFIG_LBALL, [KB_CPI_DRAGSCROLL] = CONFIG_DRAGSCRL};
    for (uint8_t i = 0; i < KB_CPI_COUNT; i++) {
        const uint16_t cpi = kb_get_cpi(i);
        if (drawn.config_cpi[i] != cpi) {
            drawn.config_cpi[i] = cpi;
            snprintf(buf, sizeof(buf), "%-8s %u", cpi_labels[i], cpi);
            config_set_line(cpi_lines[i], buf);
        }
    }
#endif
#if defined(HAPTIC_ENABLE)
    // the effects in use; the slave has the master's from the ui sync
    static const char *const haptic_labels[HAPTIC_DEVICE_COUNT] = {[HAPTIC_RING] = "RING", [HAPTIC_TOP_UPPER] = "TOP UP", [HAPTIC_TOP_LOWER] = "TOP LO", [HAPTIC_KEYS] = "KEYS"};
    for (uint8_t i = 0; i < HAPTIC_DEVICE_COUNT; i++) {
        const uint8_t effect = haptics_effect(i);
        if (drawn.config_haptic[i] != effect) {
            drawn.config_haptic[i] = effect;
            snprintf(buf, sizeof(buf), "%-6s %s", haptic_labels[i], haptics_effect_name(effect)); // 7 + 16 characters
            config_set_line(CONFIG_HAPTIC + i, buf);
        }
    }
#endif
    if (drawn.config_sparkle != ui_state.sparkle_palette) {
        drawn.config_sparkle = ui_state.sparkle_palette;
        // the saved palette: user_config_save_task has already saved a change, earlier in this housekeeping pass. 0 is
        // the config.h default, never saved
        user_eeprom_t eeprom;
        eeconfig_read_user_datablock_field(eeprom, sparkle_palette);
        const uint8_t saved = eeprom.sparkle_palette ? eeprom.sparkle_palette - 1 : UI_SPARKLE_PALETTE;
        snprintf(buf, sizeof(buf), "SPARKLE  %s", saved < UI_SPARKLE_COUNT ? sparkle_palette_names[saved] : "?");
        config_set_line(CONFIG_SPARKLE, buf);
    }
    config_selftest_lines();
    config_inputs_line();
    config_flash_line();
    config_files_line();
    config_other_lines();
    if (drawn.config_fails != sync_ui_fails()) {
        drawn.config_fails = sync_ui_fails();
        snprintf(buf, sizeof(buf), "SYNCFAILS %-13u", drawn.config_fails);
        config_set_line(CONFIG_FAILS, buf);
    }

    if (drawn.scans != scans) {
        drawn.scans = scans;
        snprintf(buf, sizeof(buf), "SCANS    %-14lu", scans);
        config_set_line(CONFIG_SCANS, buf);
    }
    const uint16_t app_generation = layers_generation();
    const char    *app            = layer_state_is(_APP) ? layer_label(_APP) : "-";
    const uint8_t host = ui_state.heartbeat ? 1 : ui_state.host_inactive ? 2 : 0;
    if (drawn.config_host != host) {
        drawn.config_host = host;
        static const char *const host_text[] = {"none", "active", "INACTIVE"};
        snprintf(buf, sizeof(buf), "HOST     %-14s", host_text[host]);
        config_set_line(CONFIG_HOST, buf);
    }
    if (drawn.config_app_generation != app_generation || drawn.heartbeat != ui_state.heartbeat) {
        drawn.config_app_generation = app_generation;
        drawn.heartbeat             = ui_state.heartbeat;
        if (ui_state.heartbeat) {
            snprintf(buf, sizeof(buf), "APPSENSE on %-9s", app);
        } else {
            snprintf(buf, sizeof(buf), "APPSENSE %-14s", "off");
        }
        config_set_line(CONFIG_APPSENSE, buf);
    }
    const uint32_t glitch = glitches.no_link + glitches.flash_run + glitches.mismatch + glitches.selftest;
    if (drawn.config_glitch != glitch) {
        drawn.config_glitch = glitch;
        char glitch_buf[40]; // the worst case runs past the screen's 23 characters (cut there); real counts don't
        snprintf(glitch_buf, sizeof(glitch_buf), "GLITCH   L%u F%u M%u S%u", glitches.no_link, glitches.flash_run, glitches.mismatch, glitches.selftest);
        config_set_line(CONFIG_GLITCH, glitch_buf);
    }
    const uint32_t gap = link_gap_max;
    if (drawn.config_link_gap != gap) {
        drawn.config_link_gap = gap;
        snprintf(buf, sizeof(buf), "LINK GAP %lu ms", gap);
        config_set_line(CONFIG_LINK_GAP, buf);
    }
}


static void draw_normal_frame(void) {
    fill(0, 0, LCD_WIDTH, LCD_HEIGHT, UI_BG);
    fill(0, ROW_A_H, LCD_WIDTH, BORDER, UI_FG);
    fill(0, PANEL_Y - BORDER, LCD_WIDTH, BORDER, UI_FG);
    fill(0, ROW_C_Y - BORDER, LCD_WIDTH, BORDER, UI_FG);
    fill(COL_W, ROW_B_Y, BORDER, ROW_B_H, UI_FG);
    if (is_keyboard_master()) {
        fill(SCANS_W, ROW_C_Y, BORDER, ROW_C_H, UI_FG); // scans | appsense; the slave's row C is one message area
    }
    memset(&drawn, 0xFF, sizeof(drawn)); // nothing drawn yet, so every label and the panel get drawn next
}

#if defined(CLOCK_ENABLE)
// slave: the clock sits centred over the sparkle panel, white with a black outline so it reads over the bright cells.
// it's hidden over bongocat, which it would cover. the glyphs are avenir next bold, from clock-glyphs.h rather than a
// qp font: digits share one cell width so the time doesn't shift, and the colon's cell is narrower
#    define CLOCK_CHARS ARRAY_SIZE(drawn.clock)
#    define CLOCK_OUTLINE 3 // px of outline around each stroke, rounded at the corners
#    define CLOCK_COLON_POS 2 // hh:mm
#    define CLOCK_W ((CLOCK_CHARS - 1) * CLOCK_GLYPH_W + CLOCK_COLON_W)
#    define CLOCK_X ((LCD_WIDTH - CLOCK_W) / 2)
#    define CLOCK_Y (PANEL_Y + (PANEL_H - CLOCK_GLYPH_H) / 2)
#    define CLOCK_MASK_W (CLOCK_W + 2 * CLOCK_OUTLINE)
#    define CLOCK_MASK_H (CLOCK_GLYPH_H + 2 * CLOCK_OUTLINE)
_Static_assert(CLOCK_X >= CLOCK_OUTLINE && CLOCK_Y + CLOCK_GLYPH_H + CLOCK_OUTLINE <= PANEL_Y + (PANEL_H / SPARKLE_CELL) * SPARKLE_CELL, "the clock doesn't fit the panel");

static uint8_t clock_index[CLOCK_CHARS]; // the glyph drawn at each position, +1; 0 for none
// what the clock puts at each pixel of its box (outline included): 2 a stroke, 1 its outline, 0 nothing. rebuilt
// for a character's columns when it changes, so drawing a cell is a lookup per pixel
static uint8_t clock_mask[CLOCK_MASK_H][CLOCK_MASK_W];

static bool clock_pixel(clock_glyph_row_t row, uint8_t x) {
    return (row >> (CLOCK_GLYPH_W - 1 - x)) & 1;
}

// where character position pos starts, and how wide it is, from the clock's left edge
static int16_t clock_char_x(uint8_t pos) {
    return pos * CLOCK_GLYPH_W - (pos > CLOCK_COLON_POS ? CLOCK_GLYPH_W - CLOCK_COLON_W : 0);
}

static uint8_t clock_char_w(uint8_t pos) {
    return pos == CLOCK_COLON_POS ? CLOCK_COLON_W : CLOCK_GLYPH_W;
}

static bool clock_lit(int16_t cx, int16_t cy) {
    if (cx < 0 || cy < 0 || cx >= CLOCK_W || cy >= CLOCK_GLYPH_H) {
        return false;
    }
    const int16_t colon = clock_char_x(CLOCK_COLON_POS);
    const uint8_t pos   = cx < colon ? cx / CLOCK_GLYPH_W : cx < colon + CLOCK_COLON_W ? CLOCK_COLON_POS : CLOCK_COLON_POS + 1 + (cx - colon - CLOCK_COLON_W) / CLOCK_GLYPH_W;
    const uint8_t g     = clock_index[pos];
    return g && clock_pixel(clock_glyphs[g - 1][cy], cx - clock_char_x(pos));
}

// the mask for character position pos and the outline either side of it, once a minute. the outline is spread only
// from the edges of the strokes in reach of the band, which keeps it to a fraction of a millisecond (estimated)
static void clock_mask_build(uint8_t pos) {
    const int16_t x0 = clock_char_x(pos), x1 = x0 + clock_char_w(pos) + 2 * CLOCK_OUTLINE; // the band, in mask columns

    for (int16_t my = 0; my < CLOCK_MASK_H; my++) {
        memset(&clock_mask[my][x0], 0, x1 - x0);
    }
    // in glyph coordinates, mask column = cx + CLOCK_OUTLINE
    for (int16_t cy = 0; cy < CLOCK_GLYPH_H; cy++) {
        for (int16_t cx = x0 - 2 * CLOCK_OUTLINE; cx < x1; cx++) {
            if (!clock_lit(cx, cy)) {
                continue;
            }
            const int16_t mx = cx + CLOCK_OUTLINE, my = cy + CLOCK_OUTLINE;
            if (mx >= x0 && mx < x1) {
                clock_mask[my][mx] = 2;
            }
            if (clock_lit(cx - 1, cy) && clock_lit(cx + 1, cy) && clock_lit(cx, cy - 1) && clock_lit(cx, cy + 1)) {
                continue; // inside a stroke: its edges cover the outline
            }
            for (int8_t dy = -CLOCK_OUTLINE; dy <= CLOCK_OUTLINE; dy++) {
                for (int8_t dx = -CLOCK_OUTLINE; dx <= CLOCK_OUTLINE; dx++) {
                    if (mx + dx >= x0 && mx + dx < x1 && dx * dx + dy * dy <= CLOCK_OUTLINE * (CLOCK_OUTLINE + 1) && !clock_mask[my + dy][mx + dx]) {
                        clock_mask[my + dy][mx + dx] = 1;
                    }
                }
            }
        }
    }
}

static uint8_t clock_at(uint16_t x, uint16_t y) {
    const int16_t mx = x - (CLOCK_X - CLOCK_OUTLINE), my = y - (CLOCK_Y - CLOCK_OUTLINE);
    return mx >= 0 && my >= 0 && mx < CLOCK_MASK_W && my < CLOCK_MASK_H ? clock_mask[my][mx] : 0;
}

// the rect overlaps the clock and its outline
static bool clock_over(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    return !is_keyboard_master() && x < CLOCK_X + CLOCK_W + CLOCK_OUTLINE && x + w > CLOCK_X - CLOCK_OUTLINE && y < CLOCK_Y + CLOCK_GLYPH_H + CLOCK_OUTLINE && y + h > CLOCK_Y - CLOCK_OUTLINE;
}

// the st7789's native pixel: rgb565, high byte first, converted the way quantum painter does it
static uint16_t clock_rgb565(uint8_t hue, uint8_t sat, uint8_t val) {
    const rgb_t rgb = hsv_to_rgb_nocie((hsv_t){hue, sat, val});
    return __builtin_bswap16((uint16_t)(rgb.r >> 3) << 11 | (uint16_t)(rgb.g >> 2) << 5 | (rgb.b >> 3));
}

// one sparkle cell with the clock over it, sent as a single block of pixels so it costs one spi write like a plain cell
static void clock_cell(uint16_t x, uint16_t y, uint8_t hue, uint8_t sat, uint8_t val) {
    static uint16_t px[SPARKLE_CELL * SPARKLE_CELL];
    const uint16_t  colours[3] = {clock_rgb565(hue, sat, val), clock_rgb565(UI_BG), clock_rgb565(UI_FG)};

    for (uint8_t j = 0; j < SPARKLE_CELL; j++) {
        for (uint8_t i = 0; i < SPARKLE_CELL; i++) {
            px[j * SPARKLE_CELL + i] = colours[clock_at(x + i, y + j)];
        }
    }
    qp_viewport(display, x, y, x + SPARKLE_CELL - 1, y + SPARKLE_CELL - 1);
    qp_pixdata(display, px, ARRAY_SIZE(px));
}

// one glyph at character position pos, opaque on the background: for a panel that's plain background under the clock
// (bongocat's top band, or any panel just cleared). each band of identical rows goes as runs of fg and bg, so every
// pixel is written once in its final colour. about 20-50 small rects per glyph
static void clock_glyph(uint8_t pos) {
    const clock_glyph_row_t *rows = clock_glyphs[clock_index[pos] - 1];
    const uint16_t           x0   = CLOCK_X + clock_char_x(pos);
    const uint8_t            w    = clock_char_w(pos);

    for (uint8_t y = 0; y < CLOCK_GLYPH_H;) {
        uint8_t ye = y + 1;
        while (ye < CLOCK_GLYPH_H && rows[ye] == rows[y]) ye++;
        for (uint8_t x = 0; x < w;) {
            const bool lit = clock_pixel(rows[y], x);
            uint8_t    xe  = x + 1;
            while (xe < w && clock_pixel(rows[y], xe) == lit) xe++;
            if (lit) {
                fill(x0 + x, CLOCK_Y + y, xe - x, ye - y, UI_FG);
            } else {
                fill(x0 + x, CLOCK_Y + y, xe - x, ye - y, UI_BG);
            }
            x = xe;
        }
        y = ye;
    }
}

static void sparkle_paint(uint16_t cell, bool glint);

// slave: hh:mm (24h) from this half's rtc, "--:--" until the rtc has been set; only the characters that changed are
// redrawn, so usually one a minute. over sparkle, a changed character's cells are repainted (in fresh colours) with the
// new glyph on them; anywhere else, or on a freshly cleared panel, the glyph is drawn opaque. reading the rtc every
// frame costs a few register reads
static void clock_overlay_task(bool enter) {
    uint8_t hour, minute;
    char    text[8] = "--:--"; // room for any uint8_t, which the compiler insists on

    if (is_keyboard_master()) {
        return;
    }
    if (enter) {
        memset(drawn.clock, 0xFF, sizeof(drawn.clock));
    }
    if (ui_state.panel_mode != UI_PANEL_SPARKLE) {
        return;
    }
    if (clock_get(&hour, &minute)) {
        snprintf(text, sizeof(text), "%02u:%02u", hour, minute);
    }
    for (uint8_t i = 0; i < CLOCK_CHARS; i++) {
        if (drawn.clock[i] == text[i]) {
            continue;
        }
        const char *found = strchr(CLOCK_GLYPHS, text[i]);
        drawn.clock[i]    = text[i];
        clock_index[i]    = (found ? found : strchr(CLOCK_GLYPHS, '-')) - CLOCK_GLYPHS + 1;
        clock_mask_build(i);
        if (enter) {
            clock_glyph(i);
            continue;
        }
        const uint16_t x0 = CLOCK_X + clock_char_x(i) - CLOCK_OUTLINE, x1 = x0 + clock_char_w(i) + 2 * CLOCK_OUTLINE;
        const uint16_t y0 = CLOCK_Y - CLOCK_OUTLINE - PANEL_Y, y1 = y0 + CLOCK_GLYPH_H + 2 * CLOCK_OUTLINE;
        for (uint16_t row = y0 / SPARKLE_CELL; row <= (y1 - 1) / SPARKLE_CELL; row++) {
            for (uint16_t col = x0 / SPARKLE_CELL; col <= (x1 - 1) / SPARKLE_CELL; col++) {
                sparkle_paint(row * SPARKLE_COLS + col, false);
            }
        }
    }
}
#endif

static void labels_task(void) {
    // leaves out the mouse layer, like the layer fin: the mouse fin shows that
    const uint8_t  layer      = get_highest_layer((layer_state | default_layer_state) & ~((layer_state_t)1 << _MOUSE));
    const bool     dragscroll = kb_get_pointer_dragscroll_enabled();
    const uint32_t scans      = get_matrix_scan_rate();

    const char *layer_name = layer_label(layer);
    if (drawn.layers_generation != layers_generation()) { // the label may have changed though the layer hasn't
        drawn.layers_generation = layers_generation();
        drawn.layer             = UINT8_MAX;
    }
    if (drawn.layer != layer) {
        drawn.layer = layer;
        text_centred_font(layer_font, 0, 0, LCD_WIDTH, ROW_A_H, layer_name, 8, UI_FG, UI_BG);
    }
    if (drawn.mouse_lock != ui_state.mouse_lock) {
        drawn.mouse_lock = ui_state.mouse_lock;
        toggle_cell(0, ROW_B_Y, COL_W, ROW_B_H, "MOUSE LOCK", ui_state.mouse_lock);
    }
    if (drawn.dragscroll != dragscroll) {
        drawn.dragscroll = dragscroll;
        toggle_cell(COL2_X, ROW_B_Y, COL_W, ROW_B_H, "DRAGSCROLL", dragscroll);
    }
    // the slave's row C is one message area (sync_ui.c: SYNCING..., SYNC FAILED, SYNCFAILS n), padded with spaces so a
    // shorter message covers a longer one. the master keeps its scan rate and the appsense cell there.
    // SYNC FAILED fills the row like a lost appsense: the orange pulse while the fins flash, then solid red
    if (!is_keyboard_master()) {
        const char    *message   = sync_ui_message();
        const uint32_t failed_ms = sync_ui_failed_ms();
        uint8_t        bg        = MESSAGE_PLAIN;
        if (failed_ms != UINT32_MAX) bg = failed_ms < SYNC_FAIL_FLASH_MS ? pulse_step(timer_read32()) : APPSENSE_DISCONNECTED;
        if (drawn.message_fill != bg || strncmp(drawn.message, message, sizeof(drawn.message)) != 0) {
            strncpy(drawn.message, message, sizeof(drawn.message) - 1);
            drawn.message[sizeof(drawn.message) - 1] = 0;
            if (bg != MESSAGE_PLAIN) {
                alert_cell(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, message, bg);
            } else {
                // padded text only covers its own width, so clear the rest of a filled row first
                if (drawn.message_fill != MESSAGE_PLAIN) fill(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, UI_BG);
                text_centred(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, message, UI_MESSAGE_PAD, UI_FG, UI_BG);
            }
            drawn.message_fill = bg;
        }
        return;
    }
    if (drawn.scans != scans) {
        char buf[8];
        drawn.scans = scans;
        snprintf(buf, sizeof(buf), "%5lu", scans);
        text_centred(0, ROW_C_Y, SCANS_W, ROW_C_H, buf, 0, UI_FG, UI_BG);
    }
    // connected: solid green. otherwise pulse orange -> dark orange -> dark grey -> black and back for a while,
    // redrawing only when the step changes, then settle on solid red until it reconnects
    static enum { APPSENSE_ON, APPSENSE_PULSING, APPSENSE_OFF } appsense = APPSENSE_ON;
    static uint32_t pulse_start;

    uint8_t appsense_fill = APPSENSE_CONNECTED;
    if (ui_state.heartbeat) {
        appsense = APPSENSE_ON;
    } else if (ui_state.host_inactive) {
        appsense      = APPSENSE_ON; // losing the host from here pulses as losing it from active does
        appsense_fill = APPSENSE_INACTIVE;
    } else if (appsense == APPSENSE_OFF) {
        appsense_fill = APPSENSE_DISCONNECTED;
    } else {
        const uint32_t now = timer_read32();
        if (appsense == APPSENSE_ON) {
            appsense    = APPSENSE_PULSING;
            pulse_start = now;
        }
        if (now - pulse_start >= UI_APPSENSE_PULSE_TIMEOUT_MS) {
            appsense      = APPSENSE_OFF;
            appsense_fill = APPSENSE_DISCONNECTED;
        } else {
            appsense_fill = pulse_step(now);
        }
    }
    if (drawn.appsense_fill != appsense_fill) {
        drawn.appsense_fill = appsense_fill;
        alert_cell(APPSENSE_X, ROW_C_Y, LCD_WIDTH - APPSENSE_X, ROW_C_H, appsense_fill == APPSENSE_INACTIVE ? "INACTIVE" : "APPSENSE", appsense_fill);
    }
}

// each keystroke brings the other paw down; BONGO_REST_MS after the last one, both go back up.
// the base is only drawn on entering the mode, after that just the paw sprites that changed
static void panel_bongocat(bool enter) {
    static uint8_t  taps;
    static uint32_t last_tap;
    static bool     left_turn, left_down, right_down;
    const uint16_t  x = (LCD_WIDTH - bongo_base->width) / 2;
    const uint16_t  y = PANEL_Y + (PANEL_H - bongo_base->height) / 2;

    if (enter) {
        taps      = ui_state.taps;
        left_down = right_down = false;
        qp_drawimage_recolor(display, x, y, bongo_base, UI_FG, UI_BG);
    }
    if (taps != ui_state.taps) {
        taps      = ui_state.taps;
        last_tap  = timer_read32();
        left_turn = !left_turn;
    }

    const bool tapping = timer_elapsed32(last_tap) < BONGO_REST_MS;
    if (left_down != (tapping && left_turn)) {
        left_down = !left_down;
        qp_drawimage_recolor(display, x + BONGO_LEFT_X, y + BONGO_LEFT_Y, bongo_left[left_down], UI_FG, UI_BG);
    }
    if (right_down != (tapping && !left_turn)) {
        right_down = !right_down;
        qp_drawimage_recolor(display, x + BONGO_RIGHT_X, y + BONGO_RIGHT_Y, bongo_right[right_down], UI_FG, UI_BG);
    }
}

typedef struct {
    uint8_t hue, sat; // the brightness is random per cell
} sparkle_colour_t;

typedef struct {
    const sparkle_colour_t *colours; // NULL: the drifting base hue instead
    uint8_t                 count;
    uint8_t                 spread; // cells vary this much either side of their colour's hue
} sparkle_palette_t;

static const sparkle_colour_t sparkle_blue_purple_red[] = {{170, 255}, {191, 255}, {213, 255}, {234, 255}, {0, 255}};
static const sparkle_colour_t sparkle_red_green_blue[]  = {{0, 255}, {85, 255}, {170, 255}};
static const sparkle_colour_t sparkle_red_white_blue[]  = {{0, 255}, {0, 0}, {170, 255}};
static const sparkle_colour_t sparkle_reds[]            = {{0, 255}};
static const sparkle_colour_t sparkle_blues[]           = {{160, 255}};
static const sparkle_colour_t sparkle_greens[]          = {{85, 255}};
// deep blue through steel blue to slate, then a neutral grey (sat 0; the cell's random brightness makes it grey)
static const sparkle_colour_t sparkle_blue_grey[] = {{165, 255}, {155, 150}, {150, 70}, {0, 0}};

#define SPARKLE_PALETTE(colours, spread) {colours, ARRAY_SIZE(colours), spread}
static const sparkle_palette_t sparkle_palettes[UI_SPARKLE_COUNT] = {
    [UI_SPARKLE_RAINBOW]         = {NULL, 0, SPARKLE_HUE_SPREAD},
    [UI_SPARKLE_BLUE_PURPLE_RED] = SPARKLE_PALETTE(sparkle_blue_purple_red, 10),
    [UI_SPARKLE_RED_GREEN_BLUE]  = SPARKLE_PALETTE(sparkle_red_green_blue, 6),
    [UI_SPARKLE_RED_WHITE_BLUE]  = SPARKLE_PALETTE(sparkle_red_white_blue, 6),
    [UI_SPARKLE_REDS]            = SPARKLE_PALETTE(sparkle_reds, 8),
    [UI_SPARKLE_BLUES]           = SPARKLE_PALETTE(sparkle_blues, 14),
    [UI_SPARKLE_GREENS]          = SPARKLE_PALETTE(sparkle_greens, 12),
    [UI_SPARKLE_BLUE_GREY]       = SPARKLE_PALETTE(sparkle_blue_grey, 6),
};
_Static_assert(UI_SPARKLE_PALETTE < UI_SPARKLE_COUNT, "UI_SPARKLE_PALETTE must be one of the UI_SPARKLE_* palettes");

// one colour from the current palette, and a step towards the next base hue. shared by the panel's cells and the
// sleeping fin leds (rgb_ledmaps.c), so both drift together
static sparkle_colour_t sparkle_pick(void) {
    static uint8_t           hue, picked;
    const sparkle_palette_t *palette = &sparkle_palettes[ui_state.sparkle_palette];

    sparkle_colour_t colour = {hue, 255};
    if (palette->colours) {
        // the lead colour steps through the palette as the base hue goes round once
        const uint8_t lead = random8_max(SPARKLE_LEAD_CHANCE) == 0 ? (uint16_t)hue * palette->count / 256 : random8_max(palette->count);
        colour             = palette->colours[lead];
    }
    colour.hue += random8_max(2 * palette->spread + 1) - palette->spread;
    if (++picked >= SPARKLE_HUE_CELLS) {
        picked = 0;
        hue++;
    }
    return colour;
}

static void sparkle_paint(uint16_t cell, bool glint) {
    const uint16_t x = (cell % SPARKLE_COLS) * SPARKLE_CELL;
    const uint16_t y = PANEL_Y + (cell / SPARKLE_COLS) * SPARKLE_CELL;

    sparkle_colour_t colour = {0, 0};
    uint8_t          val    = 255; // a glint is white
    if (!glint) {
        colour = sparkle_pick();
        val    = random8_min_max(40, 220);
    }
#if defined(CLOCK_ENABLE)
    if (clock_over(x, y, SPARKLE_CELL, SPARKLE_CELL)) {
        clock_cell(x, y, colour.hue, colour.sat, val);
        return;
    }
#endif
    fill(x, y, SPARKLE_CELL, SPARKLE_CELL, colour.hue, colour.sat, val);
}

hsv_t ui_sparkle_colour(void) {
    const sparkle_colour_t colour = sparkle_pick();
    return (hsv_t){colour.hue, colour.sat, 0};
}

// step 0..steps-1 of the current palette as a gradient, first colour to last. hues blend the short way round, and white
// (sat 0) takes its neighbour's hue so red to white only desaturates. rainbow goes once round the wheel, and a
// one-colour palette steps across its spread
hsv_t ui_palette_step(uint8_t step, uint8_t steps) {
    const sparkle_palette_t *palette = &sparkle_palettes[ui_state.sparkle_palette];
    const uint8_t            last    = steps > 1 ? steps - 1 : 1;

    if (!palette->colours) {
        return (hsv_t){(uint16_t)step * 256 / steps, 255, 0};
    }
    if (palette->count == 1) {
        const sparkle_colour_t c = palette->colours[0];
        return (hsv_t){c.hue - palette->spread + 2 * palette->spread * step / last, c.sat, 0};
    }
    // position along the palette in 1/256ths of a colour
    const uint16_t pos = (uint32_t)step * (palette->count - 1) * 256 / last;
    const uint8_t  i   = pos >> 8;
    if (i >= palette->count - 1) {
        const sparkle_colour_t c = palette->colours[palette->count - 1];
        return (hsv_t){c.hue, c.sat, 0};
    }
    const uint8_t          frac = pos & 0xFF;
    const sparkle_colour_t a    = palette->colours[i], b = palette->colours[i + 1];
    const uint8_t          ah = a.sat ? a.hue : b.hue, bh = b.sat ? b.hue : a.hue;
    const int8_t           dh = (int8_t)(bh - ah);
    return (hsv_t){ah + dh * frac / 256, a.sat + ((int16_t)b.sat - a.sat) * frac / 256, 0};
}

bool ui_palette_rainbow(void) {
    return !sparkle_palettes[ui_state.sparkle_palette].colours;
}

uint8_t ui_palette(void) {
    return ui_state.sparkle_palette;
}

bool ui_bootloader(void) {
    return ui_state.bootloader;
}

bool ui_startup_showing(uint16_t *progress, uint16_t *fade) {
    if (!startup_up) {
        return false;
    }
    *progress = startup_begun ? MIN(timer_elapsed32(startup_at) * 1000 / MAX(UI_STARTUP_SCREEN_MS, 1), 1000) : 0;
    *fade     = startup_fade;
    return true;
}

uint16_t ui_startup_in(void) {
    if (!startup_timed) {
        return UI_STARTUP_UNKNOWN;
    }
    if (startup_begun) {
        return 0;
    }
    const int32_t in = (int32_t)(startup_at - timer_read32());
    return in > 0 ? MIN(in, UI_STARTUP_UNKNOWN - 1) : 0;
}

// either half: starts the startup sequence once its start time comes, or alone if none has been set in time (the
// master hasn't reached the slave, or the slave hasn't heard from the master). costs nothing once begun
static void startup_task(void) {
    if (startup_begun) {
        return;
    }
    const uint32_t now = timer_read32();
    if (!startup_timed) {
        if (TIMER_DIFF_32(now, startup_booted) < (is_keyboard_master() ? UI_STARTUP_WAIT_MS : UI_STARTUP_SLAVE_WAIT_MS)) {
            return;
        }
        startup_at    = now;
        startup_timed = true;
        startup_alone = is_keyboard_master();
    }
    if ((int32_t)(now - startup_at) >= 0) {
        startup_begun = true;
    }
}

bool ui_startup_alone(void) {
    return startup_alone && startup_begun;
}

// repaints a few random cells per frame in shades of the palette (by default, around a slowly drifting hue), so the
// colour changes by sparkling over rather than wiping. some flash white for a few frames first. faster typing repaints
// more cells per frame, and so does switching palettes for a moment
static void panel_sparkle(void) {
    static uint16_t glints[SPARKLE_GLINT_FRAMES][SPARKLE_MAX];
    static uint8_t  glint_count[SPARKLE_GLINT_FRAMES];
    static uint8_t  slot;
    static uint8_t  palette = UI_SPARKLE_COUNT; // none yet
    static uint32_t switched;
    static bool     switching;

    if (palette != ui_state.sparkle_palette) {
        switching = palette != UI_SPARKLE_COUNT; // the first palette fills in at the normal rate
        switched  = timer_read32();
        palette   = ui_state.sparkle_palette;
    }
    if (switching && timer_elapsed32(switched) >= SPARKLE_SWITCH_MS) {
        switching = false;
    }
    const uint8_t count = switching ? SPARKLE_MAX : MIN(SPARKLE_MIN + get_current_wpm() / SPARKLE_WPM_DIV, SPARKLE_MAX);

    // the glints from SPARKLE_GLINT_FRAMES frames ago settle into a colour, and this frame's reuse their slot
    slot = (slot + 1) % SPARKLE_GLINT_FRAMES;
    for (uint8_t i = 0; i < glint_count[slot]; i++) {
        sparkle_paint(glints[slot][i], false);
    }
    glint_count[slot] = 0;

    for (uint8_t i = 0; i < count; i++) {
        const uint16_t cell  = random8_max(SPARKLE_COLS) + random8_max(PANEL_H / SPARKLE_CELL) * SPARKLE_COLS;
        const bool     glint = random8_max(SPARKLE_GLINT_CHANCE) == 0;
        sparkle_paint(cell, glint);
        if (glint) {
            glints[slot][glint_count[slot]++] = cell;
        }
    }
}

#define PANEL_FLASH_RUN 0xFE // drawn.panel_mode while the stripes show (0xff is nothing drawn)

// rgb565 as the st7789 takes it, high byte first, converted the way quantum painter does it
static uint16_t panel_rgb565(uint8_t hue, uint8_t sat, uint8_t val) {
    const rgb_t rgb = hsv_to_rgb_nocie((hsv_t){hue, sat, val});
    return __builtin_bswap16((uint16_t)(rgb.r >> 3) << 11 | (uint16_t)(rgb.g >> 2) << 5 | (rgb.b >> 3));
}

// while a flash runs: diagonal yellow and black stripes over the whole panel, like construction tape. they go up a few
// rows a frame, top to bottom, each row the one above shifted a pixel and sent as one block of pixels; then nothing is
// drawn until the run ends
static void panel_flash_stripes(bool enter) {
    static uint16_t row = PANEL_H; // the next row to draw; PANEL_H once they're all up
    static uint16_t px[LCD_WIDTH];

    if (enter) {
        row = 0;
    }
    const uint16_t yellow = panel_rgb565(UI_FLASH_STRIPE_COLOUR), black = panel_rgb565(HSV_BLACK);
    for (uint8_t n = 0; n < UI_FLASH_STRIPE_ROWS && row < PANEL_H; n++, row++) {
        for (uint16_t x = 0; x < LCD_WIDTH; x++) {
            px[x] = ((x + row) / UI_FLASH_STRIPE_W) % 2 ? black : yellow;
        }
        qp_viewport(display, 0, PANEL_Y + row, LCD_WIDTH - 1, PANEL_Y + row);
        qp_pixdata(display, px, LCD_WIDTH);
    }
}

static void panel_task(void) {
    const uint8_t mode  = ui_state.flash_run ? PANEL_FLASH_RUN : ui_state.panel_mode;
    const bool    enter = drawn.panel_mode != mode;

    if (enter) {
        if (mode == PANEL_FLASH_RUN && drawn.panel_mode != 0xFF) glitches.flash_run++; // from a live panel, not after a banner or a screen change
        drawn.panel_mode = mode;
        if (mode != PANEL_FLASH_RUN) {
            fill(0, PANEL_Y, LCD_WIDTH, PANEL_H, UI_BG); // the stripes cover every pixel themselves
        }
    }
    if (mode == PANEL_FLASH_RUN) {
        panel_flash_stripes(enter); // the clock stays off until the run ends, and comes back with the panel
        return;
    }
    switch (ui_state.panel_mode) {
        case UI_PANEL_BONGOCAT:
            panel_bongocat(enter);
            break;
        case UI_PANEL_SPARKLE:
            panel_sparkle();
            break;
        default:
            break;
    }
#if defined(CLOCK_ENABLE)
    clock_overlay_task(enter);
#endif
}

// slave: takes the master's state; the first one to arrive also lets the startup screen end, and the first with a
// start time sets when the startup sequence begins
static void ui_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(ui_state)) {
        memcpy(&ui_state, in_data, sizeof(ui_state));
        led_anim_demo_set(ui_state.demo, ui_state.demo_at);
#if defined(VOLUME_LEDS_ENABLE)
        volume_leds_set(ui_state.volume);
#endif
        note_rx(timer_read32());
        link_up = true;
        if (!startup_begun && ui_state.startup_in != UI_STARTUP_UNKNOWN) {
            startup_at    = last_rx + ui_state.startup_in;
            startup_timed = true;
        }
    }
}

static bool sleep_requested;      // UI_SLEEP was released; taken up once its own release has counted as activity
static bool sleep_screensaver;    // the request also starts the mac's screensaver (not for KC_MACLOCK, which locks it instead)

// master: the matrix holds both halves' keys
static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) {
            return true;
        }
    }
    return false;
}

// master: a sleep request waits until every key is up, since letting go of the layer key held to reach it would
// otherwise wake it straight away; it then sleeps from the activity that last release caused, and any input after
// that wakes. runs in housekeeping, after keyboard_task has stamped the release (process_record runs before the stamp,
// so it can't be taken there)
static void sleep_task(void) {
    static uint32_t sleep_since;

    if (sleep_requested) {
        if (any_key_down()) {
            return;
        }
        sleep_requested = false;
        ui_state.sleep  = true;
        sleep_since     = last_input_activity_time();
#if defined(RAW_ENABLE)
        if (sleep_screensaver) {
            send_host_screensaver();
        }
#endif
    } else if (ui_state.sleep && last_input_activity_time() != sleep_since) {
        ui_state.sleep = false;
    }
}

// the display's power save: the keyboard isn't being used. either half; the slave gets UI_SLEEP from the master's sync
// and times out on its own, from the activity timestamps the split transport syncs. starting a demo counts as input
bool ui_asleep(void) {
    return !ui_state.bootloader && (ui_state.sleep || (last_input_activity_elapsed() >= SCREEN_TIMEOUT && !led_anim_demo_awake()));
}

// master: gathers the state and keeps the slave's copy current. the first successful send lets the startup screen
// end and picks the shared start time, which is then resent quickly until the slave has it
static void ui_sync_task(void) {
    static ui_state_t last;
    static uint32_t   last_sync;
    static bool       startup_sent; // the slave has a start time

    if (heartbeat_state && timer_elapsed32(heartbeat_timer) > UI_HEARTBEAT_TIMEOUT) {
        heartbeat_state = false;
    }
    ui_state.heartbeat  = heartbeat_state;
    if (host_inactive_state && timer_elapsed32(host_inactive_timer) > UI_HEARTBEAT_TIMEOUT) {
        host_inactive_state = false;
    }
    ui_state.host_inactive = host_inactive_state && !heartbeat_state;
    ui_state.mouse_lock = get_auto_mouse_toggle();
    ui_state.sync       = sync_ui_state();
    ui_state.flash_run  = firmware_flash_run();
    if (ui_asleep()) led_anim_demo_stop(); // the screen timeout (or UI_SLEEP) ends a demo: the sleep look takes over
    led_anim_demo_task();
    ui_state.demo = led_anim_demo_on(&ui_state.demo_at);
#if defined(MEETING_ENABLE)
    ui_state.meeting = meeting_state();
#endif
#if defined(VOLUME_LEDS_ENABLE)
    ui_state.volume = volume_leds_state();
    volume_leds_set(ui_state.volume);
#endif
#if defined(HAPTIC_ENABLE)
    haptics_get_effects(ui_state.haptic_effects);
#endif
    if (ui_state.config && !layer_state_is(_MGMT)) {
        ui_state.config = false; // any other layer key, or TG(_MGMT) again, takes the config screen with it
    }
    sleep_task();

    const uint32_t resend = startup_timed && !startup_sent ? UI_STARTUP_RETRY_MS : UI_SYNC_MS;
    if (!memcmp(&ui_state, &last, sizeof(ui_state)) && timer_elapsed32(last_sync) < resend) {
        return;
    }
    last      = ui_state;
    last_sync = timer_read32();

    ui_state_t msg = ui_state;
    msg.startup_in = ui_startup_in();
    if (is_transport_connected() && transaction_rpc_send(RPC_ID_USER_UI_SYNC, sizeof(msg), &msg)) {
        note_rx(timer_read32());
        link_up = true;
        if (msg.startup_in != UI_STARTUP_UNKNOWN) {
            startup_sent = true;
        } else if (!startup_timed) {
            // first contact: start a little later on both halves, but not past the wait for starting alone
            const uint32_t waited = TIMER_DIFF_32(last_rx, startup_booted);
            startup_at            = last_rx + MIN(UI_STARTUP_LEAD_MS, waited < UI_STARTUP_WAIT_MS ? UI_STARTUP_WAIT_MS - waited : 0);
            startup_timed         = true;
        }
    }
}

// bound to UI_MODE; runs on the master, and the sync carries the new mode over to the slave
void ui_cycle_panel_mode(void) {
    ui_state.panel_mode = (ui_state.panel_mode + 1) % UI_PANEL_COUNT;
}

// called on every key press (master); only counted while bongocat is up, so other modes don't sync on every key
void ui_keypress(void) {
    if (ui_state.panel_mode == UI_PANEL_BONGOCAT) {
        ui_state.taps++;
    }
}

// bound to UI_CONFIG; the sync carries it over to the slave, which shows its own eeprom. opens on the first tab, with
// the tab strip highlighted. it also closes when _MGMT goes off (ui_sync_task), since the dpad keys that drive it are
// on _MGMT
void ui_toggle_config(void) {
    ui_state.config        = !ui_state.config;
    ui_state.config_tab    = 0;
    ui_state.config_line   = CONFIG_ON_TABS;
    ui_state.config_scroll = config_tabs[0].first;
}

// bound to UI_CFG_UP/DOWN (master): moves the config screen's highlight between the tab strip and the tab's lines,
// stopping at the strip and the last line. the lines scroll only once the highlight would leave them, and then by one
void ui_config_move(int8_t step) {
    if (!ui_state.config) return;
    const uint8_t first = config_tabs[ui_state.config_tab].first, end = config_tabs[ui_state.config_tab].end;
    // the strip counts as the line just above the tab's first
    const int16_t line = (ui_state.config_line == CONFIG_ON_TABS ? first - 1 : ui_state.config_line) + step;
    if (line < first - 1 || line >= end) return;
    if (line < first) {
        ui_state.config_line = CONFIG_ON_TABS;
        return;
    }
    ui_state.config_line = line;
    if (line < ui_state.config_scroll) {
        ui_state.config_scroll = line;
    } else if (line >= ui_state.config_scroll + CONFIG_ROWS) {
        ui_state.config_scroll = line - CONFIG_ROWS + 1;
    }
}

// bound to UI_CFG_LEFT/RIGHT (master): on the tab strip, the tab to either side, stopping at the ends; on a line, steps
// its setting, for the lines that have one. a cpi goes by the sensor's increment and stops at its range; the sparkle
// palette goes round in either direction, and is saved like UI_PALETTE's; a haptic effect goes round the library and
// plays as it changes; right on SELFTEST runs the self-test again, and on INPUTS starts the input test
void ui_config_adjust(int8_t step) {
    if (!ui_state.config) return;
    if (ui_state.config_line == CONFIG_ON_TABS) {
        const int16_t tab = ui_state.config_tab + step;
        if (tab < 0 || tab >= (int16_t)CONFIG_TABS) return;
        ui_state.config_tab    = tab;
        ui_state.config_scroll = config_tabs[tab].first;
        return;
    }
#if defined(HAPTIC_ENABLE)
    if (ui_state.config_line >= CONFIG_HAPTIC && ui_state.config_line <= CONFIG_HAPTIC_LAST) {
        haptics_step_effect(ui_state.config_line - CONFIG_HAPTIC, step);
        return;
    }
#endif
    switch (ui_state.config_line) {
#if defined(POINTING_DEVICE_ENABLE)
        // applied at once, no restart: the master sets its own sensor and qmk's split cpi sync the other
        case CONFIG_RBALL:
            kb_step_cpi(KB_CPI_RIGHT, step);
            break;
        case CONFIG_LBALL:
            kb_step_cpi(KB_CPI_LEFT, step);
            break;
        case CONFIG_DRAGSCRL:
            kb_step_cpi(KB_CPI_DRAGSCROLL, step);
            break;
#endif
        case CONFIG_SPARKLE:
            ui_state.sparkle_palette = (ui_state.sparkle_palette + UI_SPARKLE_COUNT + step) % UI_SPARKLE_COUNT;
            break;
        case CONFIG_SELFTEST:
            if (step > 0) ui_state.selftest_run++; // both halves run it again, the slave through the ui sync
            break;
        case CONFIG_INPUTS:
            if (step > 0) input_test_start(INPUT_TEST_FROM_DIAG); // the slave's map follows over firmware.c's rpc
            break;
        default:
            break;
    }
}

// bound to UI_SLEEP and KC_MACLOCK, on release so the key coming back up doesn't wake it straight away; the sync
// carries it over. screensaver also starts the mac's screensaver. wled's strip sleeps with any sleep (wled_sleep_task)
void ui_sleep(bool screensaver) {
    sleep_requested   = true;
    sleep_screensaver = screensaver;
}

void ui_wake(void) {
    sleep_requested = false;
    ui_state.sleep  = false;
}

// bound to UI_PALETTE; runs on the master, and the sync carries the new palette over to the slave
void ui_cycle_sparkle_palette(void) {
    ui_state.sparkle_palette = (ui_state.sparkle_palette + 1) % UI_SPARKLE_COUNT;
}

// the palette from this half's eeprom (user_eeprom_t). 0, what an eeprom reset (EE_CLR, or a datablock never set up)
// leaves, is the config.h default
static void user_config_load(void) {
    user_eeprom_t eeprom;
    eeconfig_read_user_datablock_field(eeprom, sparkle_palette);
    if (eeprom.sparkle_palette && eeprom.sparkle_palette <= UI_SPARKLE_COUNT) {
        ui_state.sparkle_palette = eeprom.sparkle_palette - 1;
    }
    sparkle_saved = ui_state.sparkle_palette;
}

// both halves keep the palette in their own eeprom, so it's the same whichever half is plugged in next; the slave saves
// what the master's sync brings. done here, not in the sync handler: that runs on the split serial thread, mid-transaction
static void user_config_save_task(void) {
    if (sparkle_saved != ui_state.sparkle_palette) {
        sparkle_saved               = ui_state.sparkle_palette;
        const user_eeprom_t eeprom = {.sparkle_palette = sparkle_saved + 1};
        eeconfig_update_user_datablock_field(eeprom, sparkle_palette);
    }
}

static void ui_post_init(void) {
    user_config_load();
#if defined(HAPTIC_ENABLE)
    haptics_get_effects(ui_state.haptic_effects); // this half's own, so a slave shows and keeps them until the master's arrive
#endif
    transaction_register_rpc(RPC_ID_USER_UI_SYNC, ui_sync_handler);

    display = qp_st7789_make_spi_device(LCD_WIDTH, LCD_HEIGHT, DISPLAY_CS_PIN, DISPLAY_DC_PIN, DISPLAY_RST_PIN, DISPLAY_SPI_DIVISOR, DISPLAY_SPI_MODE);
    qp_set_viewport_offsets(display, 0, 20); // the 280-row panel sits 20 rows into the st7789's 320-row ram

    font           = qp_load_font_mem(font_vt323_24);
    layer_font     = qp_load_font_mem(font_vt323_54);
    logo           = qp_load_image_mem(gfx_qmk_logo_mono);
    bongo_base     = qp_load_image_mem(gfx_bongo_base);
    bongo_left[0]  = qp_load_image_mem(gfx_bongo_left_up);
    bongo_left[1]  = qp_load_image_mem(gfx_bongo_left_down);
    bongo_right[0] = qp_load_image_mem(gfx_bongo_right_up);
    bongo_right[1] = qp_load_image_mem(gfx_bongo_right_down);

    qp_init(display, QP_ROTATION_180);
    draw_startup();
    qp_flush(display);
    startup_booted = timer_read32();
}

// the startup screen stays up until the split link is (unless the master started alone, so a master booted without
// its slave doesn't hold the logo and the charged-up lights forever), and for at least UI_STARTUP_SCREEN_MS from the
// shared start so the logo can be seen; once it's over, this costs nothing per scan
static bool startup_held(void) {
    static bool done;

    if (!done && (link_up || startup_alone) && startup_begun && timer_elapsed32(startup_at) >= UI_STARTUP_SCREEN_MS) {
        done = true;
    }
    return !done;
}

// the input test's map (input-test.md)
#include "input_map.c"

typedef enum { SCREEN_STARTUP, SCREEN_NORMAL, SCREEN_CONFIG, SCREEN_FLASHING, SCREEN_INPUT_TEST } screen_t;

// this half's boot self-test found something (selftest.c): a red band in place of the panel saying how many checks
// failed and where to look. drawn once; it's there until the config screen opens or SELFTEST_BAND_MS from boot
static void draw_selftest_band(uint8_t fails) {
    const uint16_t small = font->line_height, big = layer_font->line_height;
    const uint16_t top   = PANEL_Y + (PANEL_H - (small + big + small)) / 2;
    char           text[16];
    snprintf(text, sizeof(text), "%u FAILED", fails);
    fill(0, PANEL_Y, LCD_WIDTH, PANEL_H, HSV_RED);
    text_centred(0, top, LCD_WIDTH, small, "SELF-TEST", 0, HSV_WHITE, HSV_RED);
    text_centred_font(layer_font, 0, top + small, LCD_WIDTH, big, text, 0, HSV_WHITE, HSV_RED);
    text_centred(0, top + small + big, LCD_WIDTH, small, "CONFIG > DIAG", 0, HSV_WHITE, HSV_RED);
}

// the band's wanted while the boot's results have a failure, until the config screen has been opened or
// SELFTEST_BAND_MS have passed since the screens started. only reads a timer while there's a failure to show
static bool selftest_band(void) {
    static bool over;
    if (over) return false;
    if (ui_state.config) {
        over = true;
        return false;
    }
    if (!selftest_done() || !selftest_fails()) return false;
    if (startup_begun && timer_elapsed32(startup_at) >= SELFTEST_BAND_MS) {
        over = true;
        return false;
    }
    return true;
}

// the note that usb belongs in the right half
#include "usb_side_band.c"

// wanted on the left half while it has usb, until the config screen has been opened or USB_SIDE_BAND_MS have passed
// since the screens started
static bool usb_side_band(void) {
    static bool over;
    if (over || !is_keyboard_master() || !is_keyboard_left()) return false;
    over = ui_state.config || (startup_begun && timer_elapsed32(startup_at) >= USB_SIDE_BAND_MS);
    return !over;
}

// master: rom_link.c is flashing the other half (ui_flashing_begin), or has just finished, for ui_task to redraw
static bool flashing_other, flashed_other;

// the screen the state calls for; the one showing only catches up through a fade
static screen_t wanted_screen(void) {
    if (startup_held()) {
        return SCREEN_STARTUP;
    }
    if (ui_state.bootloader || flashing_other) {
        return SCREEN_FLASHING; // slave: the master's in its bootloader, until it's back; master: flashing the other half
    }
    if (input_test_on()) {
        return SCREEN_INPUT_TEST; // over the config screen it was started from, which comes back after it
    }
    return ui_state.config ? SCREEN_CONFIG : SCREEN_NORMAL;
}

// perceived brightness goes roughly with the square of the duty, so the fades follow a square to look even
static uint16_t backlight_fade(uint32_t elapsed, bool rising) {
    uint32_t x = elapsed >= UI_FADE_MS ? 1000 : elapsed * 1000 / UI_FADE_MS;
    if (!rising) {
        x = 1000 - x;
    }
    return x * x / 1000 * UI_BACKLIGHT_LEVEL / 1000;
}

// screen changes: the backlight fades out over the old screen (still live), the new one is drawn whole while it's dark,
// then it fades back in. returns the backlight level. settled: the screen showing is the wanted one; checked at the start
// of a pass, so in FADE_DARK the full-screen draw is over before the fade in starts. no timer reads while idle
// starts dark: ui_post_init has drawn the startup screen with the backlight off, and it fades in once the startup begins
static enum { FADE_IDLE, FADE_OUT, FADE_DARK, FADE_IN } fade = FADE_DARK;

static uint16_t fade_task(bool settled) {
    static uint32_t fade_since;

    switch (fade) {
        case FADE_IDLE:
            if (!settled) {
                fade       = FADE_OUT;
                fade_since = timer_read32();
            }
            return UI_BACKLIGHT_LEVEL;
        case FADE_OUT: {
            const uint32_t elapsed = timer_elapsed32(fade_since);
            if (elapsed >= UI_FADE_MS) {
                fade = FADE_DARK;
                return 0;
            }
            return backlight_fade(elapsed, false);
        }
        case FADE_DARK:
            if (settled) {
                fade       = FADE_IN;
                fade_since = timer_read32();
            }
            return 0;
        default: { // FADE_IN
            const uint32_t elapsed = timer_elapsed32(fade_since);
            if (elapsed >= UI_FADE_MS) {
                fade = FADE_IDLE;
                return UI_BACKLIGHT_LEVEL;
            }
            return backlight_fade(elapsed, true);
        }
    }
}

// the blocking version, for shutdown_user, where nothing else is left to run
static void fade_blocking(bool rising) {
    for (uint32_t t = 0; t < UI_FADE_MS; t += UI_FRAME_MS) {
        display_backlight_set(backlight_fade(t, rising));
        wait_ms(UI_FRAME_MS);
    }
    display_backlight_set(rising ? UI_BACKLIGHT_LEVEL : 0);
}

// every pass, from keymap.c's housekeeping_task_user
static void ui_task(void) {
    sync_ui_task(); // a host sync's progress (master), for the fins and the slave's message area
    if (!is_keyboard_master()) {
        sync_ui_set(ui_state.sync); // from the ui sync; taken here, not in its handler, which runs on the serial thread
#if defined(MEETING_ENABLE)
        meeting_set(ui_state.meeting); // likewise
#endif
#if defined(HAPTIC_ENABLE)
        haptics_set_effects(ui_state.haptic_effects); // likewise
#endif
    }
    selftest_request(ui_state.selftest_run); // the master's own counter, or the slave's copy from the ui sync
    static screen_t screen = SCREEN_STARTUP;
    static uint32_t last_draw, last_flash;
    static bool     mark_on;
    static enum { BANNER_NONE, BANNER_NO_LINK, BANNER_SAME_SIDE, BANNER_MISMATCH, BANNER_SELFTEST, BANNER_USB_SIDE } banner;
    static fw_match_t banner_match;
    static uint8_t    banner_fails;
    static uint16_t backlight = UINT16_MAX; // last level set, so the pwm is only touched on a change
    if (flashed_other) {
        flashed_other = false;
        screen        = SCREEN_FLASHING; // what the display shows since ui_flashing_begin, so the wanted one is faded back to
        backlight     = UINT16_MAX;      // ui_flashing_begin set it directly
    }
    const bool      screen_on = !ui_asleep();

    if (is_keyboard_master()) {
        ui_sync_task();
#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
        rgb_sleep_task(!screen_on);
#endif
#if defined(RAW_ENABLE)
        wled_sleep_task(!screen_on);
        palette_host_task();
#endif
    }
    user_config_save_task();
    startup_task();

    const screen_t wanted = wanted_screen();
    const uint16_t level  = fade_task(screen == wanted && startup_begun);
    if (screen == SCREEN_STARTUP) {
        // the fins follow the startup screen's fade out (and stay dark once it's done), but not its fade in: they charge up on their own
        const bool leaving = fade == FADE_OUT || (fade == FADE_DARK && screen != wanted);
        startup_fade       = leaving ? (uint32_t)level * 1000 / MAX(UI_BACKLIGHT_LEVEL, 1) : 1000;
    }
    if (backlight != (screen_on ? level : 0)) {
        backlight = screen_on ? level : 0;
        display_backlight_set(backlight);
    }
    if (!screen_on || timer_elapsed32(last_draw) < UI_FRAME_MS) {
        return;
    }
    last_draw = timer_read32();

    if (screen != wanted && fade == FADE_DARK) {
        screen     = wanted;
        startup_up = false; // never returned to
        switch (screen) {
            case SCREEN_FLASHING:
                draw_flashing();
                break;
            case SCREEN_CONFIG:
                draw_config();
                break;
            case SCREEN_NORMAL:
                draw_normal_frame();
                break;
            case SCREEN_INPUT_TEST:
                draw_input_map();
                break;
            default: // SCREEN_STARTUP: never returned to
                break;
        }
    }
    switch (screen) {
        case SCREEN_STARTUP:
            return;
        case SCREEN_FLASHING:
            if (timer_elapsed32(last_flash) >= UI_MISMATCH_BLINK_MS) {
                mark_on    = !mark_on;
                last_flash = timer_read32();
                draw_flashing_word(mark_on);
            }
            break;
        case SCREEN_CONFIG:
            config_live_task();
            break;
        case SCREEN_INPUT_TEST:
            input_map_task();
            break;
        default: // SCREEN_NORMAL
            labels_task();
            // the other half gone quiet shows the no-connection icon; both halves set to the same side, on different
            // firmware, with a failed boot self-test, or with the cable in the left half, a band each, in that order. each takes the panel's place, and the normal panel starts fresh
            // when it's over
            const fw_match_t match = firmware_match();
            const bool       quiet = timer_elapsed32(last_rx) > UI_NO_LINK_TIMEOUT_MS;
            const uint8_t    want  = quiet ? BANNER_NO_LINK : firmware_same_side() ? BANNER_SAME_SIDE : match >= FW_MISMATCH_FLASH_THIS ? BANNER_MISMATCH : selftest_band() ? BANNER_SELFTEST : usb_side_band() ? BANNER_USB_SIDE : BANNER_NONE;
            if (want != banner) {
                if (want == BANNER_NO_LINK) glitches.no_link++;
                if (want == BANNER_MISMATCH) glitches.mismatch++;
                if (want == BANNER_SELFTEST) glitches.selftest++;
            }
            if (want == BANNER_NONE) {
                banner = BANNER_NONE;
                panel_task();
                break;
            }
            if (want == BANNER_SELFTEST) {
                const uint8_t fails = selftest_fails();
                if (banner != want || fails != banner_fails) draw_selftest_band(fails); // still: no blink
                banner           = want;
                banner_fails     = fails;
                drawn.panel_mode = 0xFF;
                break;
            }
            if (want == BANNER_USB_SIDE) {
                if (banner != want) draw_usb_side_band();
                banner           = want;
                drawn.panel_mode = 0xFF;
                break;
            }
            const bool enter = banner != want || (want == BANNER_MISMATCH && match != banner_match);
            if (enter || timer_elapsed32(last_flash) >= (want == BANNER_NO_LINK ? UI_NO_LINK_FLASH_MS : UI_MISMATCH_BLINK_MS)) {
                mark_on    = enter ? true : !mark_on;
                last_flash = timer_read32();
                if (want == BANNER_NO_LINK) {
                    draw_no_link(mark_on, enter);
                } else if (want == BANNER_SAME_SIDE) {
                    draw_same_side(mark_on, enter);
                } else {
                    draw_mismatch(mark_on, enter, match);
                }
            }
            banner           = want;
            banner_match     = match;
            drawn.panel_mode = 0xFF;
            break;
    }
    qp_flush(display);
}

// rom_link.c's flash of the other half, on the master: its main loop is about to block, so the band goes up now, lit.
// afterwards ui_task treats the screen as the flashing one, so the normal screen comes back by the usual fade.
// meanwhile rom_link.c calls ui_flashing_progress from its loop: a bar under the band, what it's doing in the bottom
// row, and the big word blinking as it does on the other half, so a blocked keyboard doesn't look hung
#define FLASH_BAR_X 20
#define FLASH_BAR_H 14
#define FLASH_BAR_Y (ROW_C_Y - BORDER - FLASH_BAR_H - 8)
#define FLASH_BAR_W (LCD_WIDTH - 2 * FLASH_BAR_X)
#define FLASH_BAR_LINE 2

static struct {
    uint32_t drawn_at, blinked_at;
    bool     lit;
    uint8_t  step, percent; // as last drawn: 0xff none yet
    uint16_t fill;          // pixels of the bar filled
} flash_progress;

void ui_flashing_begin(void) {
    flashing_other = true;
    display_backlight_set(UI_BACKLIGHT_LEVEL);
    draw_flashing();
    fill(FLASH_BAR_X, FLASH_BAR_Y, FLASH_BAR_W, FLASH_BAR_H, HSV_WHITE);
    fill(FLASH_BAR_X + FLASH_BAR_LINE, FLASH_BAR_Y + FLASH_BAR_LINE, FLASH_BAR_W - 2 * FLASH_BAR_LINE, FLASH_BAR_H - 2 * FLASH_BAR_LINE, HSV_RED);
    flash_progress = (typeof(flash_progress)){.drawn_at = timer_read32(), .blinked_at = timer_read32(), .lit = true, .step = 0xFF, .percent = 0xFF};
    qp_flush(display);
}

// the whole flash as one bar, in thousandths: checking the image 0-10%, erasing 10-20%, writing 20-97% (most of the
// ~55 s), restarting the rest. the same split as the menu-bar app's band (qmk-hid-host, FlashOtherStatus.fraction)
static uint32_t flash_overall(ui_flash_step_t step, uint32_t done, uint32_t total) {
    const uint32_t part = total ? (uint32_t)((uint64_t)MIN(done, total) * 1000 / total) : 0;
    switch (step) {
        case UI_FLASH_CHECKING: return part / 10;
        case UI_FLASH_ERASING: return 100 + part / 10;
        case UI_FLASH_WRITING: return 200 + part * 77 / 100;
        default: return 1000;
    }
}

void ui_flashing_progress(ui_flash_step_t step, uint32_t done, uint32_t total) {
    const bool new_step = step != flash_progress.step;
    if (!new_step && timer_elapsed32(flash_progress.drawn_at) < UI_FLASH_PROGRESS_MS) return;
    flash_progress.drawn_at = timer_read32();
    if (timer_elapsed32(flash_progress.blinked_at) >= UI_MISMATCH_BLINK_MS) {
        flash_progress.blinked_at = timer_read32();
        flash_progress.lit        = !flash_progress.lit;
        draw_flashing_word(flash_progress.lit);
    }
    const uint8_t  percent = total ? (uint8_t)MIN(100, (uint64_t)done * 100 / total) : 0;
    const uint16_t inner   = FLASH_BAR_W - 2 * FLASH_BAR_LINE;
    const uint16_t want    = (uint16_t)((uint32_t)inner * flash_overall(step, done, total) / 1000);
    if (want > flash_progress.fill) {
        fill(FLASH_BAR_X + FLASH_BAR_LINE + flash_progress.fill, FLASH_BAR_Y + FLASH_BAR_LINE, want - flash_progress.fill, FLASH_BAR_H - 2 * FLASH_BAR_LINE, HSV_WHITE);
        flash_progress.fill = want;
    }
    if (new_step || (step == UI_FLASH_WRITING && percent != flash_progress.percent)) {
        static const char *const names[] = {"Checking image", "Erasing", "Writing", "Restarting"};
        char text[24];
        if (step == UI_FLASH_WRITING) {
            snprintf(text, sizeof(text), "Writing %u%%", percent);
        } else {
            snprintf(text, sizeof(text), "%s", names[MIN(step, UI_FLASH_RESTARTING)]);
        }
        text_centred(0, ROW_C_Y, LCD_WIDTH, ROW_C_H, text, 16, UI_FG, UI_BG);
        flash_progress.step    = step;
        flash_progress.percent = percent;
    }
    qp_flush(display);
}

void ui_flashing_end(void) {
    flashing_other = false;
    flashed_other  = true;
}

// QK_BOOT, on the master. the other half keeps running, so tell it first; it shows the flashing screen for as long as
// the master's away. this half's display goes dark once it resets, so it only shows the screen for a moment
bool shutdown_user(bool jump_to_bootloader) {
    if (jump_to_bootloader) {
        ui_state.bootloader = true;
        if (is_transport_connected()) {
            transaction_rpc_send(RPC_ID_USER_UI_SYNC, sizeof(ui_state), &ui_state);
        }
#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
        rgb_boot_fins_show();
#endif
        if (fade != FADE_DARK) {
            fade_blocking(false); // from full, even if it was mid-fade; close enough for a screen seen once
        }
        draw_flashing();
        qp_flush(display);
        fade_blocking(true);
        wait_ms(UI_FLASH_SCREEN_MS);
    }
    return true;
}
