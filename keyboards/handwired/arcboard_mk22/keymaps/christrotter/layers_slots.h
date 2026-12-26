// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a layer as the computer sends it, in _LAYERS packets (layer-files.md, "Packets"): SET, its CELLS in any order, DONE.
// several can be on their way at once, each in a slot. the keyboard and the pedals both take layers with this. plain c
// with no qmk in it: claude-tools/layers-test runs it on a computer
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "layer_store.h"

#ifndef LAYERS_SLOTS
#    define LAYERS_SLOTS 3 // layers that can be on their way at once
#endif
#define LAYERS_FORMAT 2 // what LAYERS_INFO says: 1 was the layers overlay's (before 6.0.0)

// requests (data[3]) of the _LAYERS packets
enum { LAYERS_INFO = 0x01, LAYERS_NAME = 0x02, LAYERS_KEYCODE = 0x06, LAYERS_STATE = 0x07, LAYERS_SET = 0x08, LAYERS_CELLS = 0x09, LAYERS_DONE = 0x0A };
// a SET's or DONE's results
enum { SET_IN_USE, SET_WAITING, SET_INCOMPLETE, SET_UNKNOWN_CELL, SET_REFUSED, SET_OTHER_FIRMWARE, SET_BUSY };
// where a layer is from, in LAYERS_STATE's reply
enum { FROM_TEMPLATE, FROM_FILE, FROM_COMPUTER };

// the three packets, whole, as they came. each gives its result, but for CELLS, which has no reply
uint8_t layers_slots_set(const uint8_t *packet, uint32_t now, uint32_t layout_id, uint8_t layers);
void    layers_slots_cells(const uint8_t *packet, uint32_t now);
// SET_WAITING once the layer is whole and may says yes to it: layers_slots_take has it from then on
typedef bool (*layers_may_fn)(uint8_t layer, const layer_t *cells);
uint8_t layers_slots_done(const uint8_t *packet, layers_may_fn may);

// a whole layer that hasn't been taken yet: any, one by its packets' number, one for this layer
bool layers_slots_waiting(void);
bool layers_slots_number_waits(uint8_t number);
bool layers_slots_layer_waits(uint8_t layer);
// the next of those, and which layer it is; NULL for none. it's good until the next packet
const layer_t *layers_slots_take(uint8_t *layer);
