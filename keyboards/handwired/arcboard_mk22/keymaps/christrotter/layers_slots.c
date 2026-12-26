// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "layers_slots.h"
#include <stddef.h>

#define CELLS_PER_PACKET 4

typedef struct {
    enum { SLOT_FREE, SLOT_FILLING, SLOT_WAITING } state;
    uint8_t  number, layer;
    bool     unknown; // a cell that this firmware hasn't got
    uint32_t sum;
    uint32_t at; // when it was last heard of, so one that was given up goes first
    layer_t  cells;
} slot_t;
static slot_t slots[LAYERS_SLOTS];

static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static slot_t *slot_of(uint8_t number) {
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state != SLOT_FREE && slots[i].number == number) return &slots[i];
    }
    return NULL;
}

// the slot for a new layer: one that already has this layer, which is now older; a free one; or the one that was given
// up the longest ago. NULL when every one is waiting for keys
static slot_t *slot_for(uint8_t number, uint8_t layer, uint32_t now) {
    slot_t *best = slot_of(number);
    for (uint8_t i = 0; !best && i < LAYERS_SLOTS; i++) {
        if (slots[i].state != SLOT_FREE && slots[i].layer == layer) best = &slots[i];
    }
    for (uint8_t i = 0; !best && i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_FREE) best = &slots[i];
    }
    if (best) return best;
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_FILLING && (!best || now - slots[i].at > now - best->at)) best = &slots[i];
    }
    return best;
}

uint8_t layers_slots_set(const uint8_t *packet, uint32_t now, uint32_t layout_id, uint8_t layers) {
    const uint8_t number = packet[6], layer = packet[7];
    if (get32(&packet[12]) != layout_id || layer >= layers) return SET_OTHER_FIRMWARE;
    slot_t *slot = slot_for(number, layer, now);
    if (!slot) return SET_BUSY;
    slot->state   = SLOT_FILLING;
    slot->number  = number;
    slot->layer   = layer;
    slot->unknown = false;
    slot->sum     = get32(&packet[8]);
    slot->at      = now;
    layer_empty(&slot->cells);
    return SET_IN_USE;
}

void layers_slots_cells(const uint8_t *packet, uint32_t now) {
    slot_t *slot = slot_of(packet[6]);
    if (!slot || slot->state != SLOT_FILLING) return;
    slot->at = now;
    for (uint8_t i = 0; i < packet[7] && i < CELLS_PER_PACKET; i++) {
        const uint8_t *cell = &packet[8 + i * LAYER_CELL];
        if (cell[0] != slot->layer || !layer_take(&slot->cells, cell)) slot->unknown = true;
    }
}

uint8_t layers_slots_done(const uint8_t *packet, layers_may_fn may) {
    slot_t *slot = slot_of(packet[6]);
    if (!slot) return SET_INCOMPLETE;
    if (slot->state == SLOT_WAITING) return SET_WAITING; // asked again
    if (slot->unknown) {
        slot->state = SLOT_FREE;
        return SET_UNKNOWN_CELL;
    }
    if (layer_sum(&slot->cells, slot->layer, false) != slot->sum) return SET_INCOMPLETE; // the slot stays open for the rest
    if (!may(slot->layer, &slot->cells)) {
        slot->state = SLOT_FREE;
        return SET_REFUSED;
    }
    slot->state = SLOT_WAITING;
    return SET_WAITING;
}

bool layers_slots_waiting(void) {
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_WAITING) return true;
    }
    return false;
}

bool layers_slots_number_waits(uint8_t number) {
    const slot_t *slot = slot_of(number);
    return slot && slot->state == SLOT_WAITING;
}

bool layers_slots_layer_waits(uint8_t layer) {
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state == SLOT_WAITING && slots[i].layer == layer) return true;
    }
    return false;
}

const layer_t *layers_slots_take(uint8_t *layer) {
    for (uint8_t i = 0; i < LAYERS_SLOTS; i++) {
        if (slots[i].state != SLOT_WAITING) continue;
        slots[i].state = SLOT_FREE;
        *layer         = slots[i].layer;
        return &slots[i].cells;
    }
    return NULL;
}
