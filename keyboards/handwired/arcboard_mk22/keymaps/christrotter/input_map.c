// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the input test's screen (input-test.md, phase 2): this half's keys, thumbs, paddles, dpad, encoder directions and
// ball directions as a map, each an outline until it registers. #included by ui.c, whose display, fonts and drawing
// helpers it uses (claude-tools/render-screen renders it on the mac). the table is the right half as seen from
// above, inner side to the left, laid out after the app's device definition (qmk-hid-host devices/arcboard_mk22.json)
// but schematic; the left half draws its mirror, as the app does. drawn whole on entry (a one-off screen), then only
// the cells that changed, a few per frame

#include <math.h>

#ifndef INPUT_TEST_HELD_COLOUR
#    define INPUT_TEST_HELD_COLOUR HSV_WHITE // a key down now
#endif
#ifndef INPUT_TEST_TESTED_COLOUR
#    define INPUT_TEST_TESTED_COLOUR 85, 255, 150 // registered: dim green
#endif
#ifndef INPUT_TEST_SUSPECT_COLOUR
#    define INPUT_TEST_SUSPECT_COLOUR 21, 255, 255 // went down with another key, twice: orange
#endif
#ifndef INPUT_TEST_HALF_COLOUR
#    define INPUT_TEST_HALF_COLOUR 85, 255, 110 // the THIS HALF band
#endif
#ifndef INPUT_TEST_DONE_COLOUR
#    define INPUT_TEST_DONE_COLOUR 85, 255, 170 // the ALL band
#endif

// a box, or a thick arc: the ring of radii w..h about (x, y), from angle a0 to a1 (degrees clockwise from 3 o'clock,
// less than 180 apart)
enum { MAP_BOX, MAP_ARC };
typedef struct {
    uint8_t shape;
    int16_t x, y, w, h, a0, a1;
} map_cell_t;

#define MAP_RULE_Y 26 // under the title, 2 px
#define MAP_FOOTER_Y (LCD_HEIGHT - BOTTOM_MARGIN - 24)
#define MAP_BAND_Y 96 // the success and link down bands, over the middle of the map
#define MAP_BAND_H 84
#define MAP_BALL_X 68 // the ball: an outline with its four arcs inside, the thumbs around it and the ring below
#define MAP_BALL_Y 152
#define MAP_BALL_R 24
#define MAP_BALL_IN 14 // the ball's four arcs, inside its outline
#define MAP_BALL_OUT 20
#define MAP_RING_IN 72
#define MAP_RING_OUT 80
#define MAP_WHEEL_X 91 // the top wheels' arcs, a "(" each, about a point beside the keys
#define MAP_WHEEL_IN 20
#define MAP_WHEEL_OUT 27

// a key: column c (0 outer .. 5 inner) from the right, its row k (0 top) down, the outer columns lower as on the board
#define MAP_KEY(k, c, drop) {MAP_BOX, 92 + (5 - (c)) * 24, 32 + (k) * 24 + (drop), 22, 22, 0, 0}
#define MAP_KEY_ROW(k) MAP_KEY(k, 0, 12), MAP_KEY(k, 1, 7), MAP_KEY(k, 2, 2), MAP_KEY(k, 3, 1), MAP_KEY(k, 4, 0), MAP_KEY(k, 5, 0)
#define MAP_RECT(x, y, w, h) {MAP_BOX, x, y, w, h, 0, 0}
#define MAP_WHEEL(y, a0, a1) {MAP_ARC, MAP_WHEEL_X, y, MAP_WHEEL_IN, MAP_WHEEL_OUT, a0, a1}
#define MAP_RING(a0, a1) {MAP_ARC, MAP_BALL_X, MAP_BALL_Y, MAP_RING_IN, MAP_RING_OUT, a0, a1}
#define MAP_BALL_ARC(a0, a1) {MAP_ARC, MAP_BALL_X, MAP_BALL_Y, MAP_BALL_IN, MAP_BALL_OUT, a0, a1}

static const map_cell_t map_cells[INPUT_TEST_PER_HALF] = {
    MAP_KEY_ROW(0), MAP_KEY_ROW(1), MAP_KEY_ROW(2), MAP_KEY_ROW(3),
    // thumbs 1..5, round the ball from beside the keys, at 20, 55, 90, 125 and 160 degrees
    MAP_RECT(108, 160, 22, 22), MAP_RECT(88, 185, 22, 22), MAP_RECT(57, 195, 22, 22), MAP_RECT(26, 185, 22, 22), MAP_RECT(6, 160, 22, 22),
    // paddles, rows 7..9, under the key columns 3, 2 and 1
    MAP_RECT(140, 138, 22, 16), MAP_RECT(164, 138, 22, 16), MAP_RECT(188, 138, 22, 16),
    // dpad by column: left, up, down, right, press
    MAP_RECT(3, 70, 16, 16), MAP_RECT(21, 52, 16, 16), MAP_RECT(21, 88, 16, 16), MAP_RECT(39, 70, 16, 16), MAP_RECT(21, 70, 16, 16),
    // encoders, clockwise then anticlockwise: the lower wheel, the upper wheel (their upper half clockwise, which isn't
    // checked on the board: the map only needs both to light), the ring under the thumbs, split at the bottom (its left
    // half clockwise, as the bottom of a ring turned clockwise moves left)
    MAP_WHEEL(101, 183, 231), MAP_WHEEL(101, 129, 177), MAP_WHEEL(55, 183, 231), MAP_WHEEL(55, 129, 177),
    MAP_RING(93, 145), MAP_RING(35, 87),
    // ball: up, down, left, right, as thick arcs inside its outline, a gap between each
    MAP_BALL_ARC(230, 310), MAP_BALL_ARC(50, 130), MAP_BALL_ARC(140, 220), MAP_BALL_ARC(-40, 40),
};

// the left half's mirror keeps a direction's meaning: the ball's left arc stays on the left, and the ring's halves keep
// their turn, so these take their partner's place, mirrored
static uint8_t map_partner(uint8_t i) {
    switch (i) {
        case INPUT_TEST_BALL + INPUT_TEST_BALL_LEFT:
            return INPUT_TEST_BALL + INPUT_TEST_BALL_RIGHT;
        case INPUT_TEST_BALL + INPUT_TEST_BALL_RIGHT:
            return INPUT_TEST_BALL + INPUT_TEST_BALL_LEFT;
        case INPUT_TEST_ENCODERS + 4:
            return INPUT_TEST_ENCODERS + 5;
        case INPUT_TEST_ENCODERS + 5:
            return INPUT_TEST_ENCODERS + 4;
        default:
            return i;
    }
}

static map_cell_t map_cell(uint8_t i) {
    if (!is_keyboard_left()) return map_cells[i];
    map_cell_t c = map_cells[map_partner(i)];
    if (c.shape == MAP_BOX) {
        c.x = LCD_WIDTH - c.x - c.w;
    } else {
        const int16_t a0 = c.a0;
        c.x              = LCD_WIDTH - 1 - c.x;
        c.a0             = 180 - c.a1;
        c.a1             = 180 - a0;
    }
    return c;
}

// an arc cell's pixels: inside its ring, and between its two angles (by cross products with their directions)
typedef struct {
    const map_cell_t *c;
    float             c0, s0, c1, s1;
} map_arc_t;

static bool map_arc_in(const map_arc_t *a, int16_t x, int16_t y) {
    const int32_t dx = x - a->c->x, dy = y - a->c->y, d2 = dx * dx + dy * dy;
    if (d2 < (int32_t)a->c->w * a->c->w || d2 > (int32_t)a->c->h * a->c->h) return false;
    return a->c0 * dy - a->s0 * dx >= 0 && dx * a->s1 - dy * a->c1 >= 0;
}

// an arc cell's bounding box: both ends at both radii, and the outer radius at any compass point it passes
static void map_arc_bounds(const map_cell_t *c, int16_t *left, int16_t *top, int16_t *right, int16_t *bottom) {
    const float d  = (float)M_PI / 180;
    float       x0 = LCD_WIDTH, x1 = -1, y0 = LCD_HEIGHT, y1 = -1; // the centre isn't part of it
    for (int16_t deg = c->a0; deg <= c->a1; deg++) {
        if (deg != c->a0 && deg != c->a1 && (deg % 90 + 90) % 90) continue;
        for (uint8_t r = 0; r < 2; r++) {
            const float rad = r ? c->h : c->w;
            const float px = c->x + rad * cosf(deg * d), py = c->y + rad * sinf(deg * d);
            x0 = MIN(x0, px), x1 = MAX(x1, px), y0 = MIN(y0, py), y1 = MAX(y1, py);
        }
    }
    *left   = MAX((int16_t)x0 - 1, 0);
    *right  = MIN((int16_t)x1 + 1, LCD_WIDTH - 1);
    *top    = MAX((int16_t)y0 - 1, 0);
    *bottom = MIN((int16_t)y1 + 1, LCD_HEIGHT - 1);
}

// filled, a line per run of pixels in each row; else its outline, the rest of it cleared
static void map_arc(const map_cell_t *c, bool filled, uint8_t hue, uint8_t sat, uint8_t val) {
    const float     d = (float)M_PI / 180;
    const map_arc_t a = {c, cosf(c->a0 * d), sinf(c->a0 * d), cosf(c->a1 * d), sinf(c->a1 * d)};
    int16_t         left, top, right, bottom;
    map_arc_bounds(c, &left, &top, &right, &bottom);
    for (int16_t y = top; y <= bottom; y++) {
        int16_t run = -1;
        bool    run_edge = false;
        for (int16_t x = left; x <= right + 1; x++) {
            const bool in   = x <= right && map_arc_in(&a, x, y);
            const bool edge = in && !filled && (!map_arc_in(&a, x - 1, y) || !map_arc_in(&a, x + 1, y) || !map_arc_in(&a, x, y - 1) || !map_arc_in(&a, x, y + 1));
            if (run >= 0 && (!in || edge != run_edge)) {
                if (filled || run_edge) {
                    qp_line(display, run, y, x - 1, y, hue, sat, val);
                } else {
                    qp_line(display, run, y, x - 1, y, UI_BG);
                }
                run = -1;
            }
            if (in && run < 0) {
                run      = x;
                run_edge = edge;
            }
        }
    }
}

enum { MAP_UNTESTED, MAP_TESTED, MAP_SUSPECT, MAP_HELD, MAP_UNDRAWN = 0xFF };
enum { MAP_BAND_NONE, MAP_BAND_HALF, MAP_BAND_ALL, MAP_BAND_LOST };

static uint8_t map_drawn[INPUT_TEST_PER_HALF]; // each cell's look on screen
static struct {
    uint8_t state, reason, link, band; // 0xFF: not drawn yet; band: MAP_BAND_*
} map_shown;

static uint8_t map_look(const input_test_view_t *v, uint8_t i) {
    if (input_test_bit(v->held, i)) return MAP_HELD;
    if (input_test_bit(v->suspect, i)) return MAP_SUSPECT;
    return input_test_bit(v->tested, i) ? MAP_TESTED : MAP_UNTESTED;
}

static void map_draw_cell(const map_cell_t *c, uint8_t look) {
    uint8_t k[3];
    switch (look) {
        case MAP_HELD:
            memcpy(k, (const uint8_t[3]){INPUT_TEST_HELD_COLOUR}, 3);
            break;
        case MAP_SUSPECT:
            memcpy(k, (const uint8_t[3]){INPUT_TEST_SUSPECT_COLOUR}, 3);
            break;
        case MAP_TESTED:
            memcpy(k, (const uint8_t[3]){INPUT_TEST_TESTED_COLOUR}, 3);
            break;
        default:
            memcpy(k, (const uint8_t[3]){UI_FG}, 3);
            break;
    }
    const bool filled = look != MAP_UNTESTED;
    if (c->shape == MAP_BOX) {
        if (!filled) fill(c->x, c->y, c->w, c->h, UI_BG);
        qp_rect(display, c->x, c->y, c->x + c->w - 1, c->y + c->h - 1, k[0], k[1], k[2], filled);
    } else {
        map_arc(c, filled, k[0], k[1], k[2]);
    }
}

// a cell reaching into the band, so it waits for the band to go
static bool map_under_band(const map_cell_t *c) {
    int16_t left, top = c->y, right, bottom = c->y + c->h;
    if (c->shape == MAP_ARC) map_arc_bounds(c, &left, &top, &right, &bottom);
    return bottom > MAP_BAND_Y && top < MAP_BAND_Y + MAP_BAND_H;
}

static void map_band(const char *small, const char *big, uint8_t h, uint8_t s, uint8_t v) {
    const uint16_t top = MAP_BAND_Y + (MAP_BAND_H - (font->line_height + layer_font->line_height)) / 2;
    fill(0, MAP_BAND_Y, LCD_WIDTH, MAP_BAND_H, h, s, v);
    text_centred(0, top, LCD_WIDTH, font->line_height, small, 0, HSV_WHITE, h, s, v);
    text_centred_font(layer_font, 0, top + font->line_height, LCD_WIDTH, layer_font->line_height, big, 0, HSV_WHITE, h, s, v);
}

// the whole screen, on entry
static void draw_input_map(void) {
    fill(0, 0, LCD_WIDTH, LCD_HEIGHT, UI_BG);
    fill(0, MAP_RULE_Y, LCD_WIDTH, 2, UI_FG);
    memset(map_drawn, MAP_UNDRAWN, sizeof(map_drawn));
    memset(&map_shown, 0xFF, sizeof(map_shown));
    map_shown.band   = MAP_BAND_NONE;
    const uint16_t x = is_keyboard_left() ? LCD_WIDTH - 1 - MAP_BALL_X : MAP_BALL_X;
    qp_circle(display, x, MAP_BALL_Y, MAP_BALL_R, UI_FG, false);
    qp_circle(display, x, MAP_BALL_Y, MAP_BALL_R - 1, UI_FG, false);
}

// each frame on the input test's screen: the title, the footer, a band, and the cells that changed
static void input_map_task(void) {
    const input_test_view_t *view = input_test_view();
    const uint8_t            link = is_keyboard_master() ? firmware_other_connected() : 1;
    const uint8_t            band = input_test_lost()                                       ? MAP_BAND_LOST
                                    : view->state == INPUT_TEST_DONE                        ? MAP_BAND_ALL
                                    : input_test_half_count(view) == INPUT_TEST_PER_HALF ? MAP_BAND_HALF
                                                                                            : MAP_BAND_NONE;
    if (band != map_shown.band) {
        if (band == MAP_BAND_NONE) {
            draw_input_map(); // the band's gone: the map again, whole
        } else if (band == MAP_BAND_LOST) {
            map_band("can't test this half", "NO LINK", HSV_RED);
        } else if (band == MAP_BAND_ALL) {
            map_band("ALL", "INPUTS OK", INPUT_TEST_DONE_COLOUR);
        } else {
            map_band("THIS HALF", "INPUTS OK", INPUT_TEST_HALF_COLOUR);
        }
        map_shown.band = band;
    }
    if (map_shown.reason != view->reason) {
        map_shown.reason       = view->reason;
        const char *const text = view->reason == INPUT_TEST_FROM_WIPE ? "AFTER WIPE: INPUT TEST" : view->reason == INPUT_TEST_FROM_FIRST_BOOT ? "FIRST BOOT: INPUT TEST" : "INPUT TEST";
        text_centred(0, 0, LCD_WIDTH, MAP_RULE_Y, text, CONFIG_CHARS, UI_FG, UI_BG);
    }
    if (map_shown.state != view->state || map_shown.link != link) {
        map_shown.state        = view->state;
        map_shown.link         = link;
        char text[CONFIG_CHARS + 1];
        if (view->state == INPUT_TEST_ENDING) {
            snprintf(text, sizeof(text), "let go of the keys");
        } else if (!link) {
            snprintf(text, sizeof(text), "other half: no link");
        } else {
            snprintf(text, sizeof(text), "hold any key %us to quit", INPUT_TEST_EXIT_HOLD_MS / 1000);
        }
        text_centred(0, MAP_FOOTER_Y, LCD_WIDTH, font->line_height, text, CONFIG_CHARS, UI_FG, UI_BG);
    }
    uint8_t budget = INPUT_TEST_CELLS_PER_FRAME;
    for (uint8_t i = 0; i < INPUT_TEST_PER_HALF && budget; i++) {
        const uint8_t look = map_look(view, i);
        if (look == map_drawn[i]) continue;
        const map_cell_t c = map_cell(i);
        if (band != MAP_BAND_NONE && map_under_band(&c)) continue; // drawn when the band goes
        map_drawn[i] = look;
        map_draw_cell(&c, look);
        budget--;
    }
}
