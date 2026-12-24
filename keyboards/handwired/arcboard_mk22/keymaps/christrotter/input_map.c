// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the input test's screen (input-test.md, phase 2): this half's keys, thumbs, paddles, dpad, encoder directions and
// ball directions as a map, each an outline until it registers. #included by ui.c, whose display, fonts and drawing
// helpers it uses. the table is the right half as seen from above, inner side to the left, laid out after the app's
// device definition (qmk-hid-host devices/arcboard_mk22.json) but schematic; the left half draws its mirror, as the
// app does. drawn whole on entry (a one-off screen), then only the cells that changed, a few per frame

#ifndef INPUT_TEST_HELD_COLOUR
#    define INPUT_TEST_HELD_COLOUR HSV_WHITE // a key down now
#endif
#ifndef INPUT_TEST_TESTED_COLOUR
#    define INPUT_TEST_TESTED_COLOUR 85, 255, 150 // registered: dim green
#endif
#ifndef INPUT_TEST_SUSPECT_COLOUR
#    define INPUT_TEST_SUSPECT_COLOUR 21, 255, 255 // went down with another key, twice: orange
#endif
#ifndef INPUT_TEST_DONE_COLOUR
#    define INPUT_TEST_DONE_COLOUR 85, 255, 120 // the ALL OK band
#endif

enum { MAP_BOX, MAP_UP, MAP_DOWN, MAP_LEFT, MAP_RIGHT };
typedef struct {
    uint8_t x, y, w, h, shape;
} map_cell_t;

#define MAP_TITLE_Y 0
#define MAP_RULE_Y 26 // under the title, 2 px
#define MAP_FOOTER_Y (LCD_HEIGHT - BOTTOM_MARGIN - 24)
#define MAP_BAND_Y 96 // the ALL OK and link down bands, over the middle of the map
#define MAP_BAND_H 84
#define MAP_BALL_X 192 // the ball's outline, a decoration: its four arrows are the cells
#define MAP_BALL_Y 196
#define MAP_BALL_R 14

// a key: column c (0 outer .. 5 inner) from the right, its row k (0 top) down, the outer columns lower as on the board
#define MAP_KEY(k, c, drop) {92 + (5 - (c)) * 24, 32 + (k) * 24 + (drop), 22, 22, MAP_BOX}
#define MAP_KEY_ROW(k) MAP_KEY(k, 0, 12), MAP_KEY(k, 1, 7), MAP_KEY(k, 2, 2), MAP_KEY(k, 3, 1), MAP_KEY(k, 4, 0), MAP_KEY(k, 5, 0)

static const map_cell_t map_cells[INPUT_TEST_PER_HALF] = {
    MAP_KEY_ROW(0), MAP_KEY_ROW(1), MAP_KEY_ROW(2), MAP_KEY_ROW(3),
    // thumbs 1..5, from beside the keys inward, in an arc
    {112, 162, 22, 28, MAP_BOX}, {86, 176, 22, 28, MAP_BOX}, {60, 190, 22, 28, MAP_BOX}, {34, 196, 22, 28, MAP_BOX}, {8, 172, 22, 28, MAP_BOX},
    // paddles, rows 7..9, under the key columns 3, 2 and 1
    {140, 138, 22, 8, MAP_BOX}, {164, 138, 22, 8, MAP_BOX}, {188, 138, 22, 8, MAP_BOX},
    // dpad by column: left, up, down, right, press
    {3, 70, 16, 16, MAP_BOX}, {21, 52, 16, 16, MAP_BOX}, {21, 88, 16, 16, MAP_BOX}, {39, 70, 16, 16, MAP_BOX}, {21, 70, 16, 16, MAP_BOX},
    // encoders, clockwise then anticlockwise: the lower wheel, the upper wheel (up and down: which way is clockwise on
    // the board isn't checked), the ring under the thumbs
    {62, 84, 24, 18, MAP_UP}, {62, 106, 24, 18, MAP_DOWN}, {62, 34, 24, 18, MAP_UP}, {62, 56, 24, 18, MAP_DOWN},
    {76, 228, 26, 14, MAP_RIGHT}, {40, 228, 26, 14, MAP_LEFT},
    // ball: up, down, left, right, around its outline
    {182, 160, 20, 16, MAP_UP}, {182, 216, 20, 16, MAP_DOWN}, {154, 186, 16, 20, MAP_LEFT}, {214, 186, 16, 20, MAP_RIGHT},
};

// the left half's mirror keeps an arrow's meaning: the ball's left arrow points left and sits left of the ball, and
// the ring's arrows keep their turn, so these take their partner's place, mirrored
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
    c.x          = LCD_WIDTH - c.x - c.w;
    if (c.shape == MAP_LEFT) {
        c.shape = MAP_RIGHT;
    } else if (c.shape == MAP_RIGHT) {
        c.shape = MAP_LEFT;
    }
    return c;
}

// a triangle filling its box, pointing its way: filled a line at a time, or its outline
static void map_triangle(const map_cell_t *c, bool filled, uint8_t hue, uint8_t sat, uint8_t val) {
    const bool     vertical = c->shape == MAP_UP || c->shape == MAP_DOWN;
    const uint16_t len      = vertical ? c->h : c->w;  // apex to base
    const uint16_t span     = vertical ? c->w : c->h;  // the base's length
    const uint16_t x0 = c->x, y0 = c->y, x1 = c->x + c->w - 1, y1 = c->y + c->h - 1;
    if (!filled) {
        switch (c->shape) {
            case MAP_UP:
                qp_line(display, x0, y1, x1, y1, hue, sat, val);
                qp_line(display, x0, y1, x0 + c->w / 2, y0, hue, sat, val);
                qp_line(display, x1, y1, x0 + c->w / 2, y0, hue, sat, val);
                break;
            case MAP_DOWN:
                qp_line(display, x0, y0, x1, y0, hue, sat, val);
                qp_line(display, x0, y0, x0 + c->w / 2, y1, hue, sat, val);
                qp_line(display, x1, y0, x0 + c->w / 2, y1, hue, sat, val);
                break;
            case MAP_LEFT:
                qp_line(display, x1, y0, x1, y1, hue, sat, val);
                qp_line(display, x1, y0, x0, y0 + c->h / 2, hue, sat, val);
                qp_line(display, x1, y1, x0, y0 + c->h / 2, hue, sat, val);
                break;
            default: // MAP_RIGHT
                qp_line(display, x0, y0, x0, y1, hue, sat, val);
                qp_line(display, x0, y0, x1, y0 + c->h / 2, hue, sat, val);
                qp_line(display, x0, y1, x1, y0 + c->h / 2, hue, sat, val);
                break;
        }
        return;
    }
    for (uint16_t d = 0; d < len; d++) {
        const uint16_t half = (uint32_t)(span / 2) * d / MAX(len - 1, 1); // half the width, d from the apex
        const uint16_t mid  = vertical ? x0 + c->w / 2 : y0 + c->h / 2;
        switch (c->shape) {
            case MAP_UP:
                qp_line(display, mid - half, y0 + d, MIN(mid + half, x1), y0 + d, hue, sat, val);
                break;
            case MAP_DOWN:
                qp_line(display, mid - half, y1 - d, MIN(mid + half, x1), y1 - d, hue, sat, val);
                break;
            case MAP_LEFT:
                qp_line(display, x0 + d, mid - half, x0 + d, MIN(mid + half, y1), hue, sat, val);
                break;
            default: // MAP_RIGHT
                qp_line(display, x1 - d, mid - half, x1 - d, MIN(mid + half, y1), hue, sat, val);
                break;
        }
    }
}

enum { MAP_UNTESTED, MAP_TESTED, MAP_SUSPECT, MAP_HELD, MAP_UNDRAWN = 0xFF };

static uint8_t map_drawn[INPUT_TEST_PER_HALF]; // each cell's look on screen
static struct {
    uint8_t state, reason, total, link, lost; // 0xFF: not drawn yet
    bool    band;                             // a band is up over the map
} map_shown;

static uint8_t map_look(const input_test_view_t *v, uint8_t i) {
    if (input_test_bit(v->held, i)) return MAP_HELD;
    if (input_test_bit(v->suspect, i)) return MAP_SUSPECT;
    return input_test_bit(v->tested, i) ? MAP_TESTED : MAP_UNTESTED;
}

static void map_draw_cell(uint8_t i, uint8_t look) {
    const map_cell_t c = map_cell(i);
    uint8_t          h, s, v;
    switch (look) {
        case MAP_HELD: {
            const uint8_t k[3] = {INPUT_TEST_HELD_COLOUR};
            h = k[0], s = k[1], v = k[2];
            break;
        }
        case MAP_SUSPECT: {
            const uint8_t k[3] = {INPUT_TEST_SUSPECT_COLOUR};
            h = k[0], s = k[1], v = k[2];
            break;
        }
        case MAP_TESTED: {
            const uint8_t k[3] = {INPUT_TEST_TESTED_COLOUR};
            h = k[0], s = k[1], v = k[2];
            break;
        }
        default: {
            const uint8_t k[3] = {UI_FG};
            h = k[0], s = k[1], v = k[2];
            break;
        }
    }
    const bool filled = look != MAP_UNTESTED;
    fill(c.x, c.y, c.w, c.h, UI_BG);
    if (c.shape == MAP_BOX) {
        qp_rect(display, c.x, c.y, c.x + c.w - 1, c.y + c.h - 1, h, s, v, filled);
    } else {
        map_triangle(&c, filled, h, s, v);
    }
}

static void map_text(uint16_t y, const char *text) {
    char buf[CONFIG_CHARS + 1];
    snprintf(buf, sizeof(buf), "%-*.*s", CONFIG_CHARS, CONFIG_CHARS, text);
    qp_drawtext_recolor(display, CONFIG_X, y, font, buf, UI_FG, UI_BG);
}

static void map_band(const char *big, const char *small, uint8_t h, uint8_t s, uint8_t v) {
    const uint16_t top = MAP_BAND_Y + (MAP_BAND_H - (layer_font->line_height + font->line_height)) / 2;
    fill(0, MAP_BAND_Y, LCD_WIDTH, MAP_BAND_H, h, s, v);
    text_centred_font(layer_font, 0, top, LCD_WIDTH, layer_font->line_height, big, 0, HSV_WHITE, h, s, v);
    text_centred(0, top + layer_font->line_height, LCD_WIDTH, font->line_height, small, 0, HSV_WHITE, h, s, v);
}

// the whole screen, on entry
static void draw_input_map(void) {
    fill(0, 0, LCD_WIDTH, LCD_HEIGHT, UI_BG);
    fill(0, MAP_RULE_Y, LCD_WIDTH, 2, UI_FG);
    memset(map_drawn, MAP_UNDRAWN, sizeof(map_drawn));
    memset(&map_shown, 0xFF, sizeof(map_shown));
    map_shown.band = false;
    const uint16_t bx = is_keyboard_left() ? LCD_WIDTH - MAP_BALL_X : MAP_BALL_X;
    qp_circle(display, bx, MAP_BALL_Y, MAP_BALL_R, UI_FG, false);
}

// each frame on the input test's screen: the title, the footer, a band, and the cells that changed
static void input_map_task(void) {
    const input_test_view_t *view = input_test_view();
    const bool               lost = input_test_lost();
    const uint8_t            link = is_keyboard_master() ? firmware_other_connected() : 1;
    const bool               band = lost || view->state == INPUT_TEST_DONE;
    if (map_shown.band && !band) draw_input_map(); // the band's gone: the map again, whole
    if (band && !map_shown.band) {
        if (lost) {
            map_band("NO LINK", "can't test this half", HSV_RED);
        } else {
            char text[16];
            snprintf(text, sizeof(text), "ALL %u OK", INPUT_TEST_TOTAL);
            map_band(text, "keyboard back soon", INPUT_TEST_DONE_COLOUR);
        }
    }
    map_shown.band = band;
    if (map_shown.reason != view->reason) {
        map_shown.reason = view->reason;
        map_text(MAP_TITLE_Y, view->reason == INPUT_TEST_FROM_WIPE ? "AFTER WIPE: TEST INPUTS" : "INPUT TEST    keys off");
    }
    if (map_shown.state != view->state || map_shown.total != view->total || map_shown.link != link || map_shown.lost != lost) {
        map_shown.state = view->state;
        map_shown.total = view->total;
        map_shown.link  = link;
        map_shown.lost  = lost;
        char text[CONFIG_CHARS + 1];
        if (view->state == INPUT_TEST_ENDING) {
            snprintf(text, sizeof(text), "%u/%u  let go of keys", view->total, INPUT_TEST_TOTAL);
        } else if (!link) {
            snprintf(text, sizeof(text), "%u/%u  other: no link", view->total, INPUT_TEST_TOTAL);
        } else {
            snprintf(text, sizeof(text), "%u/%u  hold %us: quit", view->total, INPUT_TEST_TOTAL, INPUT_TEST_EXIT_HOLD_MS / 1000);
        }
        map_text(MAP_FOOTER_Y, text);
    }
    uint8_t budget = INPUT_TEST_CELLS_PER_FRAME;
    for (uint8_t i = 0; i < INPUT_TEST_PER_HALF && budget; i++) {
        const uint8_t look = map_look(view, i);
        if (look == map_drawn[i]) continue;
        const map_cell_t c = map_cell(i);
        if (band && c.y + c.h > MAP_BAND_Y && c.y < MAP_BAND_Y + MAP_BAND_H) continue; // under the band: drawn when it goes
        map_drawn[i] = look;
        map_draw_cell(i, look);
        budget--;
    }
}
