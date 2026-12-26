// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "layers_split.h"
#include <string.h>

#ifndef LAYERS_SPLIT_GAP_MS
#    define LAYERS_SPLIT_GAP_MS 2 // between messages; each blocks the main loop for part of a millisecond
#endif
#ifndef LAYERS_SPLIT_ASK_MS
#    define LAYERS_SPLIT_ASK_MS 125 // between checks of a layer, each in turn: all eight in a second
#endif
#ifndef LAYERS_SPLIT_RETRY_MS
#    define LAYERS_SPLIT_RETRY_MS 100 // after no answer, as each try can block a scan for the rpc's timeout
#endif

static const layer_t    *all;
static uint8_t           layer_count;
static volatile uint32_t sums[LAYERS_SPLIT_MAX]; // of what each layer shows, as it's in use on this half

// the transfer under way: filled from the layer on the master, and from the messages on the slave
static uint8_t  cells[LAYERS_SPLIT_MAX_CELLS][LAYER_CELL];
static uint8_t  moving_layer;
static uint16_t moving_count;
static uint32_t moving_sum;

// master
static uint8_t  dirty; // a bit per layer
static uint8_t  number;
static bool     sending, begun;
static uint16_t sent;
static uint8_t  asking;
static uint32_t next_at, ask_at;

// slave
static uint8_t           in_number; // serial thread
static volatile uint16_t in_have;   // serial thread
static volatile bool     in_whole;  // set on the serial thread, cleared on the main loop, which has the cells meanwhile

_Static_assert(LAYERS_SPLIT_MAX <= 8, "dirty is a byte");

void layers_split_init(const layer_t *layers, uint8_t count) {
    all         = layers;
    layer_count = count < LAYERS_SPLIT_MAX ? count : LAYERS_SPLIT_MAX;
    for (uint8_t i = 0; i < layer_count; i++) sums[i] = layer_sum(&layers[i], i, LAYERS_SPLIT_SHOWN);
    dirty     = 0;
    sending   = false;
    in_number = 0;
    in_have   = 0;
    in_whole  = false;
    next_at   = 0;
    ask_at    = 0;
}

// ---- master

void layers_split_changed(uint8_t layer) {
    if (layer >= layer_count) return;
    sums[layer] = layer_sum(&all[layer], layer, LAYERS_SPLIT_SHOWN);
    dirty |= 1U << layer;
    if (sending && moving_layer == layer) sending = false; // half of an old one is no use
}

static void add_cell(void *context, const uint8_t *cell) {
    memcpy(cells[moving_count++], cell, LAYER_CELL);
}

static void start(uint8_t layer) {
    dirty &= ~(1U << layer);
    moving_layer = layer;
    moving_count = 0;
    layer_each(&all[layer], layer, LAYERS_SPLIT_SHOWN, add_cell, NULL);
    moving_sum = sums[layer];
    if (++number == 0) number = 1;
    sending = true;
    begun   = false;
    sent    = 0;
}

static bool due(uint32_t now, uint32_t at) {
    return (int32_t)(now - at) >= 0;
}

void layers_split_task(uint32_t now, layers_split_send_fn send) {
    if (!due(now, next_at)) return;
    if (!sending && dirty) {
        uint8_t layer = 0;
        while (!(dirty & (1U << layer))) layer++;
        start(layer);
    }

    layers_split_message_t message = {0};
    layers_split_reply_t   reply   = {0};
    if (!sending) {
        if (!due(now, ask_at) || !layer_count) return;
        ask_at        = now + LAYERS_SPLIT_ASK_MS;
        asking        = (asking + 1) % layer_count;
        message.what  = LAYERS_SPLIT_ASK;
        message.layer = asking;
        if (!send(&message, &reply)) {
            next_at = now + LAYERS_SPLIT_RETRY_MS;
        } else if (!reply.busy && reply.sum != sums[asking]) {
            dirty |= 1U << asking;
        }
        return;
    }

    message.number = number;
    if (!begun) {
        message.what  = LAYERS_SPLIT_BEGIN;
        message.layer = moving_layer;
        message.count = moving_count;
        message.sum   = moving_sum;
    } else {
        message.what    = LAYERS_SPLIT_PART;
        message.first   = sent;
        const uint8_t n = moving_count - sent < LAYERS_SPLIT_CELLS ? moving_count - sent : LAYERS_SPLIT_CELLS;
        memcpy(message.cells, cells[sent], n * LAYER_CELL);
    }
    if (!send(&message, &reply)) {
        next_at = now + LAYERS_SPLIT_RETRY_MS;
        return;
    }
    next_at = now + LAYERS_SPLIT_GAP_MS;
    if (reply.number != number || reply.have > moving_count) {
        begun = false; // it restarted, or was still putting the last one in use: from the start
        return;
    }
    begun   = true;
    sent    = reply.have;
    sending = sent < moving_count;
}

// ---- slave

void layers_split_receive(const layers_split_message_t *message, layers_split_reply_t *reply) {
    memset(reply, 0, sizeof(*reply));
    if (message->what != LAYERS_SPLIT_PART && message->layer < layer_count) reply->sum = sums[message->layer];
    if (in_whole) {
        reply->busy = true;
        // the answer to the last part may have been lost: this one says that it has them all
        if (message->number == in_number) {
            reply->number = in_number;
            reply->have   = in_have;
        }
        return;
    }
    if (message->what == LAYERS_SPLIT_BEGIN && message->layer < layer_count && message->count <= LAYERS_SPLIT_MAX_CELLS) {
        in_number    = message->number;
        in_have      = 0;
        moving_layer = message->layer;
        moving_count = message->count;
        moving_sum   = message->sum;
        in_whole     = moving_count == 0;
    } else if (message->what == LAYERS_SPLIT_PART && message->number == in_number && message->first == in_have && in_have < moving_count) {
        const uint8_t n = moving_count - in_have < LAYERS_SPLIT_CELLS ? moving_count - in_have : LAYERS_SPLIT_CELLS;
        memcpy(cells[in_have], message->cells, n * LAYER_CELL);
        in_have += n;
        in_whole = in_have == moving_count;
    }
    reply->number = in_number;
    reply->have   = in_have;
}

int8_t layers_split_take(layer_t *layers) {
    if (!in_whole) return -1;
    int8_t taken = -1;
    if (layer_crc(0, cells, moving_count * LAYER_CELL) == moving_sum) {
        // straight into the one in use: nothing draws before this returns. a cell that this half's firmware hasn't got
        // is left out, which the sums then show
        layer_t *layer = &layers[moving_layer];
        layer_empty(layer);
        for (uint16_t i = 0; i < moving_count; i++) layer_take(layer, cells[i]);
        sums[moving_layer] = layer_sum(layer, moving_layer, LAYERS_SPLIT_SHOWN);
        taken              = moving_layer;
    }
    in_whole = false;
    return taken;
}
