// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "keymap.h"
#include "hid_functionality.h"
#include "meeting.h"
#include "rgb_ledmaps.h"
#include "lib/lib8tion/lib8tion.h" // cos8, scale8 for the breath

#define MEETING_TOGGLE_MIC 0x01 // keyboard to host
#define MEETING_TOGGLE_CAM 0x02
#define MEETING_STATE 0x00      // host to keyboard: payload [mic][cam][app]
#define MEETING_TASK_PASSES 64  // housekeeping passes between the master's timeout checks, so it reads the timer rarely

static meeting_state_t state;
static uint32_t        state_at; // master: when the host last sent the state

// each key's matrix position on _QWERTY and its led, found once; the led follows the keycode, so moving the key moves
// its led
static keypos_t mic_pos, cam_pos;
static uint16_t mic_led, cam_led;
static bool     mic_found, cam_found;

// keyboard.json gives its leds no matrix positions (g_led_config.matrix_co is all NO_LED), so a key's led is found the
// way the ledmaps find it: the keyboard's LAYOUT gives each matrix position its LAYOUT argument (+1; 0 is no key), and
// LEDMAP, whose arguments are LAYOUT's first five rows, puts those arguments in chain order. both are the macros
// themselves, so a layout change that moved the mapping fails to compile here rather than lighting the wrong led
static const uint8_t layout_arg[MATRIX_ROWS][MATRIX_COLS] = LAYOUT(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74);
static const uint8_t ledmap_arg[] = LEDMAP(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57);

// a matrix position's led, the same one set_rgb_ledmap colours, or NO_LED if it has none
static uint16_t key_led_index(keypos_t pos) {
    const uint8_t arg = layout_arg[pos.row][pos.col];
    if (arg == 0) {
        return NO_LED;
    }
    for (uint16_t entry = 0; entry < ARRAY_SIZE(ledmap_arg); entry++) {
        if (ledmap_arg[entry] == arg - 1) {
            // ledmaps[] holds the left half's entries, then the right half's, as in set_rgb_ledmap
            return entry < RGB_LEDMAP_PER_HALF ? RGB_KEYS_START + entry : RGB_LEDS_PER_HALF + RGB_KEYS_START + entry - RGB_LEDMAP_PER_HALF;
        }
    }
    return NO_LED;
}

void meeting_post_init(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            const keypos_t pos     = {.row = row, .col = col};
            const uint16_t keycode = keymap_key_to_keycode(_QWERTY, pos);
            if (keycode == MTG_MIC && !mic_found) {
                mic_pos   = pos;
                mic_led   = key_led_index(pos);
                mic_found = mic_led != NO_LED;
            } else if (keycode == MTG_CAM && !cam_found) {
                cam_pos   = pos;
                cam_led   = key_led_index(pos);
                cam_found = cam_led != NO_LED;
            }
        }
    }
}

void meeting_task(void) {
    static uint8_t passes;
    if (++passes < MEETING_TASK_PASSES) {
        return;
    }
    passes = 0;
    if ((state.mic || state.cam) && timer_elapsed32(state_at) > MEETING_STATE_TIMEOUT_MS) {
        state = (meeting_state_t){0}; // the host stopped answering: don't leave a stale colour up
    }
}

void meeting_toggle(bool camera) {
    uint8_t data[32] = {0};
    data[0]          = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
    data[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    data[2]          = _MEETING;
    data[3]          = camera ? MEETING_TOGGLE_CAM : MEETING_TOGGLE_MIC;
    raw_hid_send(data, 32);
}

void meeting_receive(const uint8_t *data) {
    const hid_msg_t *msg = (const hid_msg_t *)data;
    if (msg->type_id != MEETING_STATE) {
        return;
    }
    state.mic = msg->payload[0] <= MEETING_LIVE ? msg->payload[0] : MEETING_UNKNOWN;
    state.cam = msg->payload[1] <= MEETING_LIVE ? msg->payload[1] : MEETING_UNKNOWN;
    state_at  = timer_read32();
}

meeting_state_t meeting_state(void) {
    return state;
}

void meeting_set(meeting_state_t s) {
    state = s;
}

// a key's led in the state's colour, if the key is on this half and still MTG_* on the layers showing now
static void key_led(bool found, keypos_t pos, uint16_t led, uint16_t keycode, uint8_t key_state, uint16_t base, uint16_t count, uint8_t val) {
    if (!found) {
        return;
    }
    if (led < base || led >= base + count) {
        return;
    }
    if (keymap_key_to_keycode(layer_switch_get_layer(pos), pos) != keycode) {
        return; // a layer above has something else there
    }
    hsv_t hsv;
    if (key_state == MEETING_UNKNOWN) {
        hsv   = (hsv_t){MEETING_IDLE_COLOUR};
        hsv.v = MEETING_IDLE_BRIGHTNESS;
    } else {
        hsv   = key_state == MEETING_LIVE ? (hsv_t){MEETING_LIVE_COLOUR} : (hsv_t){MEETING_OFF_COLOUR};
        hsv.v = val;
    }
    const rgb_t rgb = hsv_to_rgb(hsv);
    rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
}

// in a meeting the red and green breathe, dipping MEETING_PULSE_DEPTH percent and back, so a glance tells a live
// meeting's state from a stale one. timed off the rgb frame's own timestamp, so it costs no timer read
static uint8_t breathe(uint8_t val) {
    const uint8_t phase = (g_rgb_timer % MEETING_PULSE_MS) * 256 / MEETING_PULSE_MS;
    const uint8_t dip   = scale8(255 - cos8(phase), MEETING_PULSE_DEPTH * 255 / 100); // raised cosine: 0 at the ends
    return scale8(val, 255 - dip);
}

void meeting_leds(uint16_t base, uint16_t count, uint8_t val) {
    if (state.mic != MEETING_UNKNOWN || state.cam != MEETING_UNKNOWN) {
        val = breathe(val); // idle white ignores val, so it stays steady
    }
    key_led(mic_found, mic_pos, mic_led, MTG_MIC, state.mic, base, count, val);
    key_led(cam_found, cam_pos, cam_led, MTG_CAM, state.cam, base, count, val);
}
