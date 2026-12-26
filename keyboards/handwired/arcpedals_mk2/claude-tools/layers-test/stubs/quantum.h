// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what pedal_layers.c and the headers it uses need of qmk, for a computer (../run.sh)
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "quantum_keycodes.h"

#define MATRIX_ROWS 2
#define MATRIX_COLS 4
#define PRODUCT_ID 0xF001
#define RPC_M2S_BUFFER_SIZE 32
#define RPC_S2M_BUFFER_SIZE 32
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define PACKED __attribute__((packed))
#define PROGMEM
#define dprintf(...) fprintf(stderr, __VA_ARGS__)
#define LAYOUT(a, b, c, d, e, f, g, h) {{a, b, c, d}, {e, f, g, h}}
#define _______ KC_TRNS

typedef uint8_t  matrix_row_t;
typedef uint32_t layer_state_t;
typedef struct { uint8_t col, row; } keypos_t;
typedef struct { uint8_t h, s, v; } hsv_t;
typedef struct { uint8_t r, g, b; } rgb_t;
typedef struct { int unused; } keyrecord_t;
enum { RPC_ID_USER_LAYERS };

extern layer_state_t layer_state;
void                 layer_state_set(layer_state_t state);
bool                 layer_state_is(uint8_t layer);
bool                 is_keyboard_master(void);
bool                 is_keyboard_left(void);
matrix_row_t         matrix_get_row(uint8_t row);
bool                 matrix_is_on(uint8_t row, uint8_t col);
uint32_t             timer_read32(void);
uint32_t             timer_elapsed32(uint32_t since);
#include "layers.h"
