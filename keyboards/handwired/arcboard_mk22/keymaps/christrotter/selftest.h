// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the self-test (input-test.md, phase 1): each half checks what can answer back without the user's help (the trackball
// sensor, the haptic driver, the spi flash, the split link, stuck or shorted keys), at boot and when DIAG asks. the
// results show on each half's config screen, as a band at boot when something failed, and on the qmk console (the
// master prints both halves', fetching the slave's over firmware.c's sync rpc)

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// the checks, in the order they're shown and printed. FLASH is last: the config screen already has its own FLASH line,
// so DIAG shows the ones before it (SELFTEST_SHOWN) and only counts FLASH
typedef enum { SELFTEST_BALL, SELFTEST_HAPTIC, SELFTEST_LINK, SELFTEST_KEYS, SELFTEST_FLASH, SELFTEST_COUNT } selftest_check_t;
#define SELFTEST_SHOWN SELFTEST_FLASH

typedef enum {
    SELFTEST_NONE, // not built, or can't be checked on this half
    SELFTEST_WAIT, // not known yet
    SELFTEST_OK,
    SELFTEST_FAIL,
} selftest_status_t;

// what a half's chips say about themselves, for the log only: nothing here fails a check by itself. unknown is 0
typedef struct __attribute__((packed)) {
    int8_t   haptic_i2c;    // i2c_status_t of the first read: 0 fine, the rest is only read then
    uint8_t  haptic_status; // the drv2605l's register 0x00. reading it clears its fault flags, and only this reads it
    uint8_t  haptic_comp;   // 0x18 and 0x19: what its calibration found
    uint8_t  haptic_bemf;
    uint8_t  haptic_supply; // 0x21 and 0x22: only known while something plays, or from the last time
    uint8_t  haptic_period;
    uint8_t  ball_id;       // the sensor's registers 0x00, 0x3f, 0x01 and 0x2a, from boot
    uint8_t  ball_inverse;
    uint8_t  ball_revision;
    uint8_t  ball_firmware;
    uint8_t  flash_id[3];   // the spi flash's jedec id
    uint16_t flash_erase_ms; // of the boot test's sector
} selftest_chips_t;

// one half's results, kept small so the master can fetch the slave's over the split link
typedef struct __attribute__((packed)) {
    uint8_t status[SELFTEST_COUNT]; // selftest_status_t
    // per check: BALL the pointing status; HAPTIC the drv2605l's status register, 0 with no answer; LINK 0 link down,
    // else fw_match_t; KEYS the first stuck position, half-local row << 4 | column; FLASH storage_test_t
    uint8_t detail[SELFTEST_COUNT];
    uint8_t keys_more; // KEYS: stuck positions after the first
    uint8_t run;       // the run these are from: 0 at boot, then ui_state's counter
    selftest_chips_t chips;
} selftest_results_t;

// master to slave over RPC_ID_USER_FW_SYNC, told apart from firmware.c's own payloads by its size and tag
typedef struct __attribute__((packed)) {
    uint8_t tag; // SELFTEST_RPC_TAG
    uint8_t run;
} selftest_rpc_t;
#define SELFTEST_RPC_SIZE 2
#define SELFTEST_RPC_TAG 'S'

void                      selftest_post_init(void);
void                      selftest_task(void);            // both halves, every pass; does its work every SELFTEST_TASK_PASSES
void                      selftest_request(uint8_t run);  // both halves: run again when the counter changes (ui sync)
const selftest_results_t *selftest_results(void);         // this half's
uint16_t                  selftest_generation(void);      // changes whenever this half's results do
uint8_t                   selftest_fails(void);           // this half's checks that failed
bool                      selftest_done(void);            // nothing left waiting on this half
const char               *selftest_name(uint8_t check);   // "BALL", ...
void                      selftest_describe(const selftest_results_t *r, uint8_t check, char *buf, size_t len); // "ok", "FAIL R3C2 +1", ...
bool                      selftest_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data); // slave, firmware.c's handler
