// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what a layer can set besides keycodes and colours, and the values each field takes. plain c with no qmk in it, so
// layer_store.c can be tested on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>

// ---- animations (led-animations.md)

enum { LED_ANIM_BREATHE = 1, LED_ANIM_PULSE = 2, LED_ANIM_BLINK = 3, LED_ANIM_CONSTRUCTION = 4, LED_ANIM_RAINBOW = 5, LED_ANIM_VOLUME = 6, LED_ANIM_EFFECTS };
// a led_anim_t's flags
enum { LED_ANIM_STAGGER = 1, LED_ANIM_COLOUR = 2, LED_ANIM_COLOUR2 = 4 };
// what a layer's own animation (R2) runs on: the leds that fall through it to a lower layer, its fin, WLED's layer segment
enum { LED_ANIM_TARGET_LEDS = 1, LED_ANIM_TARGET_FIN = 2, LED_ANIM_TARGET_WLED = 4, LED_ANIM_TARGETS = 7 };
// an encoder's turn style (R4): the side it heads towards lights (as before 5.33.0), or a meter
enum { LED_ANIM_TURN_SIDES = 1, LED_ANIM_TURN_METER = 2 };
#define LED_ANIM_NONE 255 // a map's cell with no animation
#define LED_ANIMS_MAX 32  // a layer's table entries; gen-layers.py's ANIM_TABLE_MAX and arc-host's say the same

// one animation, resolved: its effect, how far towards colour2 (or dark) it goes (0-100), one cycle in ms, its colour
// (over the led's own, with LED_ANIM_COLOUR) and colour2 (black without LED_ANIM_COLOUR2), and LED_ANIM_STAGGER to
// offset each led's phase by its x. LED_ANIM_VOLUME (6.7.0) is a vu meter of the computer's volume, on an encoder
// that changes it (volume_leds.h): colour, colour2 and a third colour from quiet to loud, bright up to the volume and dim
// after it. it has no cycle and always has its colours, so the period holds the third colour (hue and saturation, never
// both 0), the depth its brightness in %, and the flags what the leds after
// the volume show: 0-100 is their own colours at that % of it, and 101-201 is one colour, h4 and s4, at 0-100% (6.8.0)
typedef struct {
    uint8_t  effect;
    uint8_t  depth;
    uint16_t period;
    uint8_t  h, s, h2, s2;
    uint8_t  flags;
    uint8_t  h4, s4; // LED_ANIM_VOLUME's only
} led_anim_t;
#define LED_ANIM_VOLUME_H3(anim) ((anim)->period >> 8)
#define LED_ANIM_VOLUME_S3(anim) ((anim)->period & 0xFF)
#define LED_ANIM_VOLUME_BRIGHT(anim) ((anim)->depth)
#define LED_ANIM_VOLUME_REST(anim) ((anim)->flags)
#define LED_ANIM_VOLUME_REST_COLOUR 101 // from here on it's one colour
#define LED_ANIM_VOLUME_REST_MAX 201

// ---- the trackballs (trackball-and-haptics.md, T1)

// a field's number: a trackball cell's index * TB_BALL_FIELDS + sub. the balls' first (index 0 right, 1 left), then the
// automouse's (index 2)
enum {
    TB_MODE,    // TB_MODE_*
    TB_CPI,     // in 100 cpi steps (the pmw3360's), 1-120. its speed as a pointer, and without TB_SCROLL_CPI in scroll mode too
    TB_DIVISOR, // sensor counts per scroll step, 1-64
    TB_INVERT_X,
    TB_INVERT_Y,
    TB_SWAP,
    TB_SCROLL_CPI, // as TB_CPI, while the ball scrolls: in scroll mode, or the right one by DRG_TOG (6.15.0)
    TB_BALL_FIELDS,
};
enum { TB_AUTOMOUSE_ON, TB_AUTOMOUSE_TIMEOUT, TB_AUTOMOUSE_FIELDS }; // the timeout in ms, 100-10000
enum { TB_RIGHT, TB_LEFT, TB_AUTOMOUSE, TB_INDEXES };
enum { TB_MODE_POINTER, TB_MODE_SCROLL, TB_MODE_OFF, TB_MODES };
#define TB_FIELDS (2 * TB_BALL_FIELDS + TB_AUTOMOUSE_FIELDS)
#define TB_FIELD(index, sub) ((index) * TB_BALL_FIELDS + (sub))
#define TB_UNSET 0xFFFF

// whether a field's value is in range
static inline bool tb_valid(uint8_t field, uint16_t value) {
    if (value == TB_UNSET) return true;
    if (field >= TB_FIELD(TB_AUTOMOUSE, 0)) {
        return field == TB_FIELD(TB_AUTOMOUSE, TB_AUTOMOUSE_ON) ? value <= 1 : value >= 100 && value <= 10000;
    }
    switch (field % TB_BALL_FIELDS) {
        case TB_MODE:
            return value < TB_MODES;
        case TB_CPI:
        case TB_SCROLL_CPI:
            return value >= 1 && value <= 120;
        case TB_DIVISOR:
            return value >= 1 && value <= 64;
        default:
            return value <= 1;
    }
}

// ---- haptics (trackball-and-haptics.md, T2)

// when keys buzz: HAPTIC_DEFAULT_FEEDBACK's numbers
enum { HAPTIC_WHEN_PRESS, HAPTIC_WHEN_BOTH, HAPTIC_WHEN_RELEASE, HAPTIC_WHENS };
// a key's cell: its effect, then its when
enum { HAPTIC_CELL_EFFECT, HAPTIC_CELL_WHEN, HAPTIC_CELL_FIELDS };
// no value: the layer below's. an effect of 0 (CLEAR_SEQUENCE) is off
#define HAPTIC_NONE 0xFF

// ---- leds

// an encoder's three colours, in this order wherever they're set
enum { ENCODER_LED_OWN, ENCODER_LED_CCW, ENCODER_LED_CW, ENCODER_LEDS };
// the wing's led panel: each half's logo and the logo's surround, left half first
enum { PANEL_LOGO = 0, PANEL_SURROUND = 1, PANEL_PARTS = 2 };
