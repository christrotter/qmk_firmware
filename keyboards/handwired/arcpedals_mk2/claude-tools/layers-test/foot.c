// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// one foot for test.c: the template and pedal_layers.c, with what they ask of qmk passed on to the test. run.sh builds it
// twice, so each foot has its own memory
#include <string.h>
#include "quantum.h"
#include "foot.h"
#include "hid_functionality.h"
#include "keymap.h"
#include "layers.c"
#include "led_anims.h"

layer_state_t       layer_state;
static foot_t      *foot;

void foot_is(foot_t *is) {
    foot = is;
}

void         layer_state_set(layer_state_t state) { layer_state = state; }
bool         layer_state_is(uint8_t layer) { return layer_state >> layer & 1; }
bool         is_keyboard_master(void) { return foot->master; }
bool         is_keyboard_left(void) { return foot->left; }
matrix_row_t matrix_get_row(uint8_t row) { return foot->down[row]; }
bool         matrix_is_on(uint8_t row, uint8_t col) { return foot->down[row] >> col & 1; }
uint32_t     timer_read32(void) { return *foot->now; }
uint32_t     timer_elapsed32(uint32_t since) { return *foot->now - since; }

void raw_hid_send(uint8_t *data, uint8_t length) { foot->reply(data); }
void transaction_register_rpc(int8_t id, slave_callback_t callback) { foot->listen(callback); }
bool transaction_rpc_exec(int8_t id, uint8_t out_len, const void *out, uint8_t in_len, void *in) { return foot->ask(out_len, out, in_len, in); }

bool eeconfig_is_user_datablock_valid(void) { return true; }
uint32_t eeconfig_read_user_datablock(void *data, uint32_t offset, uint32_t length) {
    memcpy(data, &foot->eeprom[offset], length);
    return length;
}
uint32_t eeconfig_update_user_datablock(const void *data, uint32_t offset, uint32_t length) {
    memcpy(&foot->eeprom[offset], data, length);
    return length;
}

uint16_t keycode_at_keymap_location(uint8_t layer, uint8_t row, uint8_t col) { return keymaps[layer][row][col]; }
bool     ident_from_host(const uint8_t *data) { return data[0] == 0xBA && data[1] == 0xCE; }
bool     ident_host_asked(void) { return true; }
bool     led_anim_valid(const led_anim_t *anim) { return anim->effect >= LED_ANIM_BREATHE && anim->effect < LED_ANIM_EFFECTS && anim->period > 0; }
