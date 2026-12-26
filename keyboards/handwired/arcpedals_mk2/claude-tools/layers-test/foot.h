// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what the test gives a foot in place of qmk
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "transactions.h"

typedef struct {
    bool            master, left;
    uint8_t         down[2]; // the matrix
    uint8_t         eeprom[2048];
    const uint32_t *now;
    void (*reply)(const uint8_t *data);
    void (*listen)(slave_callback_t callback);
    bool (*ask)(uint8_t out_len, const void *out, uint8_t in_len, void *in);
} foot_t;

void foot_is(foot_t *foot);
