// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "keymap.h"
#include "hid_functionality.h"
#include "meeting.h"

#define MEETING_TOGGLE_MIC 0x01 // keyboard to host
#define MEETING_TOGGLE_CAM 0x02
#define MEETING_STATE 0x00      // host to keyboard: payload [mic][cam][app]
#define MEETING_TASK_PASSES 64  // housekeeping passes between the master's timeout checks, so it reads the timer rarely

static meeting_state_t state;
static uint32_t        state_at; // master: when the host last sent the state

// each key's matrix position on _QWERTY, found once; the led follows the keycode, so moving the key moves its led
static keypos_t mic_pos, cam_pos;
static bool     mic_found, cam_found;

void meeting_post_init(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            const keypos_t pos     = {.row = row, .col = col};
            const uint16_t keycode = keymap_key_to_keycode(_QWERTY, pos);
            if (keycode == MTG_MIC && !mic_found) {
                mic_pos   = pos;
                mic_found = true;
            } else if (keycode == MTG_CAM && !cam_found) {
                cam_pos   = pos;
                cam_found = true;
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
static void key_led(bool found, keypos_t pos, uint16_t keycode, uint8_t key_state, uint16_t base, uint16_t count, uint8_t val) {
    if (!found || key_state == MEETING_UNKNOWN) {
        return; // the ledmap colour stays
    }
    const uint8_t led = g_led_config.matrix_co[pos.row][pos.col];
    if (led == NO_LED || led < base || led >= base + count) {
        return;
    }
    if (keymap_key_to_keycode(layer_switch_get_layer(pos), pos) != keycode) {
        return; // a layer above has something else there
    }
    hsv_t hsv = key_state == MEETING_LIVE ? (hsv_t){MEETING_LIVE_COLOUR} : (hsv_t){MEETING_OFF_COLOUR};
    hsv.v     = val;
    const rgb_t rgb = hsv_to_rgb(hsv);
    rgb_matrix_set_color(led, rgb.r, rgb.g, rgb.b);
}

void meeting_leds(uint16_t base, uint16_t count, uint8_t val) {
    key_led(mic_found, mic_pos, MTG_MIC, state.mic, base, count, val);
    key_led(cam_found, cam_pos, MTG_CAM, state.cam, base, count, val);
}
