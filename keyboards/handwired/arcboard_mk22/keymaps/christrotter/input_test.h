// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the input test (input-test.md, phase 2): every key, encoder direction and trackball direction lights on its own
// half's screen as it's used, with nothing reaching the mac and nothing on the keyboard acting on input. the master
// sees every input (both halves' keys, encoders and balls come to it), keeps the marks and sends the slave its half's

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "action.h"

// one half's inputs, by index: the order the console counts and the map table (input_map.c) lists them
#define INPUT_TEST_KEYS 0     // 24: the 4 x 6 keys, top row first, outer column first (half-local rows 4..1, columns 0..5)
#define INPUT_TEST_THUMBS 24  // 5: half-local row 0, columns 0..4
#define INPUT_TEST_PADDLES 29 // 3: half-local rows 7..9 (column 4 on the left, 3 on the right)
#define INPUT_TEST_DPAD 32    // 5: half-local row 10, columns 0..4 (left, up, down, right, press)
#define INPUT_TEST_ENCODERS 37 // 6: each encoder clockwise then anticlockwise: the lower wheel, the upper wheel, the ring
#define INPUT_TEST_BALL 43    // 4: up, down, left, right
#define INPUT_TEST_PER_HALF 47
#define INPUT_TEST_TOTAL (2 * INPUT_TEST_PER_HALF)
#define INPUT_TEST_BYTES ((INPUT_TEST_PER_HALF + 7) / 8)

enum { INPUT_TEST_BALL_UP, INPUT_TEST_BALL_DOWN, INPUT_TEST_BALL_LEFT, INPUT_TEST_BALL_RIGHT };

typedef enum {
    INPUT_TEST_OFF,
    INPUT_TEST_ON,     // taking input
    INPUT_TEST_DONE,   // every input on both halves has registered: ALL OK for INPUT_TEST_DONE_MS
    INPUT_TEST_ENDING, // over, still dropping input until every key is up, so no release reaches qmk
} input_test_state_t;

typedef enum {
    INPUT_TEST_NEVER, // not run since boot
    INPUT_TEST_FROM_DIAG,
    INPUT_TEST_FROM_WIPE, // by itself, on the first boot after a factory wipe
    INPUT_TEST_FROM_FIRST_BOOT, // by itself, on a board's first boot (the file system's boot 1: a new or wiped spi flash)
} input_test_reason_t;

// what one half's screen draws: the master's own, or the slave's, sent over RPC_ID_USER_FW_SYNC on change and every
// INPUT_TEST_SYNC_MS while the test is on, told apart from firmware.c's own payloads by its size and tag
typedef struct __attribute__((packed)) {
    uint8_t tag;    // INPUT_TEST_RPC_TAG
    uint8_t state;  // input_test_state_t
    uint8_t reason; // input_test_reason_t
    uint8_t total;  // inputs registered on both halves, of INPUT_TEST_TOTAL
    uint8_t held[INPUT_TEST_BYTES];    // by index: down now
    uint8_t tested[INPUT_TEST_BYTES];  // registered this run
    uint8_t suspect[INPUT_TEST_BYTES]; // went down with another key in the same scan, twice: a short, perhaps
} input_test_view_t;
#define INPUT_TEST_RPC_SIZE 22
#define INPUT_TEST_RPC_TAG 'I'

static inline bool input_test_bit(const uint8_t *bits, uint8_t index) {
    return bits[index / 8] & (1u << (index % 8));
}

// a half's inputs registered: INPUT_TEST_PER_HALF when that half is done
static inline uint8_t input_test_half_count(const input_test_view_t *v) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < INPUT_TEST_PER_HALF; i++) n += input_test_bit(v->tested, i);
    return n;
}

void                     input_test_post_init(void);  // master: starts the test after a factory wipe, or (once mounted) on the first boot
void                     input_test_task(void);       // both halves, every pass; nothing while the test is off
bool                     input_test_record(const keyrecord_t *record); // master, first in pre_process_record_user: true when the test took it
bool                     input_test_ball(uint8_t ball, uint16_t cpi, int16_t x, int16_t y); // master, a kb_ball_t's report: false when the test took it
void                     input_test_start(input_test_reason_t reason); // master
bool                     input_test_on(void);         // this half shows the map
bool                     input_test_lost(void);       // slave: the master's map stopped arriving mid-test (the link's down)
const input_test_view_t *input_test_view(void);       // this half's
uint16_t                 input_test_generation(void); // changes whenever this half's view does
void                     input_test_sound(bool all);  // a success sound on this half: one half done, or all (piezo.c; weak no-op without audio)
bool                     input_test_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data); // slave, firmware.c's handler
