// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what each layer shows, from the half with usb (the master) to the other. every reply says what the other half has, so
// a lost packet, a restart or a change half way is put right by the next one. plain c with no qmk in it:
// claude-tools/layers-test runs both halves on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "layer_store.h"

#define LAYERS_SPLIT_MAX 8 // layers
#define LAYERS_SPLIT_CELLS 4 // per message
#ifndef LAYERS_SPLIT_SHOWN
#    define LAYERS_SPLIT_SHOWN true // only what shows. false on the pedals, whose halves have no other way to share the rest
#endif
// a layer's cells that don't show, at most: keycodes, trackballs, haptics
#define LAYERS_SPLIT_REST (LAYER_KEYS * (1 + HAPTIC_CELL_FIELDS) + LAYER_ENCODERS * 4 + TB_FIELDS + LAYER_HAPTIC_FIELDS)
// a layer's cells that are sent, at most: those that show are its leds, colour, label, panel, animations and their table, turn styles
#define LAYERS_SPLIT_MAX_CELLS                                                                                            \
    (LAYER_KEY_LEDS + LAYER_DPAD_LEDS + LAYER_ENCODERS * ENCODER_LEDS + 1 + LAYER_LABEL_LEN / 2 + LAYER_PANEL_LEDS + LAYER_KEY_LEDS + LAYER_DPAD_LEDS + \
     LAYER_ENCODERS + LED_ANIMS_MAX * ANIM_FIELDS + 1 + LAYER_ENCODERS + (LAYERS_SPLIT_SHOWN ? 0 : LAYERS_SPLIT_REST))

enum { LAYERS_SPLIT_BEGIN = 1, LAYERS_SPLIT_PART = 2, LAYERS_SPLIT_ASK = 3 };

typedef struct __attribute__((packed)) {
    uint8_t what;
    uint8_t number; // of this transfer, 1-255
    union {
        struct __attribute__((packed)) { // BEGIN, and ASK (layer only)
            uint8_t  layer;
            uint16_t count;
            uint32_t sum;
        };
        struct __attribute__((packed)) { // PART
            uint16_t first;
            uint8_t  cells[LAYERS_SPLIT_CELLS][LAYER_CELL];
        };
    };
} layers_split_message_t;

typedef struct __attribute__((packed)) {
    uint8_t  number; // the transfer it's on, 0 for none
    uint8_t  busy;   // it has all of one and hasn't put it in use yet
    uint16_t have;   // cells of it
    uint32_t sum;    // of the layer that BEGIN or ASK named, as it's in use there
} layers_split_reply_t;

// both halves: starts with what each layer shows now
void layers_split_init(const layer_t *layers, uint8_t count);

// master: the layer changed
void layers_split_changed(uint8_t layer);
// master, every few passes of the main loop: sends at most one message. send is false if the other half didn't answer
typedef bool (*layers_split_send_fn)(const layers_split_message_t *message, layers_split_reply_t *reply);
void layers_split_task(uint32_t now, layers_split_send_fn send);

// slave, on the serial thread mid-transaction: only copies
void layers_split_receive(const layers_split_message_t *message, layers_split_reply_t *reply);
// slave, main loop: a layer that's come in whole is put in layers; its number, or -1 for none
int8_t layers_split_take(layer_t *layers);
