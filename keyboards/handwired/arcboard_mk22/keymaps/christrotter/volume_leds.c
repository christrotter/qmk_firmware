// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "hid_functionality.h"
#include "layers_run.h"
#include "volume_leds.h"

enum { VOLUME_UNKNOWN, VOLUME_KNOWN }; // _VOLUME's type_id; its payload is [level][muted]

static volume_leds_t shown; // both halves: what's drawn
// master: the last from the computer
static bool     known;
static uint8_t  level;
static uint32_t level_at;

void volume_leds_receive(const uint8_t *data) {
    const hid_msg_t *msg = (const hid_msg_t *)data;
    known                = msg->type_id == VOLUME_KNOWN;
    level                = msg->payload[1] ? 0 : msg->payload[0];
    level_at             = timer_read32();
}

// volume up or down, with or without modifiers (option and shift make the mac's steps smaller)
static bool is_volume(uint16_t keycode) {
    if (keycode > QK_MODS_MAX) return false;
    switch (keycode & 0xFF) {
        case KC_AUDIO_VOL_UP:
        case KC_AUDIO_VOL_DOWN:
        case KC_KB_VOLUME_UP:
        case KC_KB_VOLUME_DOWN:
            return true;
        default:
            return false;
    }
}

// the encoders that change the volume on the layers that are on. a layer that gives the encoder something else to do
// hides the volume without having to say so
static uint8_t find_encoders(layer_state_t layers) {
    uint8_t found = 0;
    for (uint8_t i = 0; i < LAYER_ENCODERS; i++) {
        uint16_t turns[2] = {KC_TRNS, KC_TRNS};
        for (int8_t n = get_highest_layer(layers); n >= 0; n--) {
            if (n && !(layers & ((layer_state_t)1 << n))) continue;
            const layer_t *layer = layer_at(n);
            for (uint8_t t = 0; t < 2; t++) {
                if (turns[t] == KC_TRNS) turns[t] = layer->encoders[i][t];
            }
        }
        if (is_volume(turns[0]) || is_volume(turns[1])) found |= 1 << i;
    }
    return found;
}

volume_leds_t volume_leds_state(void) {
    // the walk only when a layer went on or off, or changed: this runs every pass
    static bool          walked;
    static layer_state_t layers;
    static uint16_t      generation;
    static uint8_t       encoders;
    const layer_state_t  now = layer_state | default_layer_state;
    if (!walked || now != layers || generation != layers_generation()) {
        walked     = true;
        layers     = now;
        generation = layers_generation();
        encoders   = find_encoders(now);
    }
    // the computer has gone, or stopped saying: the encoders look as they do without this
    if (known && timer_elapsed32(level_at) > VOLUME_TIMEOUT_MS) known = false;
    return (volume_leds_t){.level = known ? level : 0, .encoders = known ? encoders : 0};
}

void volume_leds_set(volume_leds_t s) {
    shown = s;
}

bool volume_leds_shown(uint8_t encoder, uint8_t *out) {
    *out = shown.level;
    return shown.encoders & (1 << encoder);
}
