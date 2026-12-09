// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// spi flash self-test (phase 1 of keyboard-files.md), then the file thread (storage_fs.c) once the chip has passed.
// the chip shares spi1 with the display and the trackball, so each step is one short command and the main loop never
// waits on the chip: while it's busy erasing or programming, the task just reads the status register again every
// STORAGE_POLL_MS. if another device has the bus (a command returns false), the step is tried again on the next pass

#include "quantum.h"
#include "spi_master.h"
#include "storage.h"
#include "storage_flash.h"
#include "storage_fs.h"
#include "storage_split.h"
#ifdef SPLIT_KEYBOARD
#    include "split_util.h"
#endif

#define TEST_LEN STORAGE_FLASH_PAGE_SIZE

static enum { STEP_WAIT_BOOT, STEP_IDLE_CHECK, STEP_ID, STEP_ERASE, STEP_ERASE_WAIT, STEP_BLANK_CHECK, STEP_PROGRAM, STEP_PROGRAM_WAIT, STEP_VERIFY, STEP_DONE } step;
static storage_test_t result = STORAGE_TEST_PENDING;
static uint32_t       jedec_id;
static uint16_t       erase_ms;

// main ram, not ccm: spi transfers use dma
static uint8_t page[TEST_LEN];

storage_test_t storage_test_result(void) {
    return result;
}

uint32_t storage_jedec_id(void) {
    return jedec_id;
}

uint16_t storage_erase_ms(void) {
    return erase_ms;
}

// the pattern changes every boot, so a pass can't come from an earlier boot's data
static uint8_t pattern_byte(uint16_t i, uint8_t seed) {
    return (uint8_t)(i * 7 + seed);
}

static void finish(storage_test_t r) {
    result = r;
    step   = STEP_DONE;
    if (r == STORAGE_TEST_OK) storage_fs_start(); // the file thread owns the chip from here on
}

void storage_task(void) {
    static uint16_t step_start, last_poll;
    static uint8_t  seed;
    bool            busy;

    storage_fs_task(); // replies from the file thread go out from here, the main loop
#ifdef SPLIT_KEYBOARD
    if (is_keyboard_master()) {
        storage_split_task(); // and requests for the other half's chip
        storage_fs_link(is_transport_connected());
    }
#endif
    if (step == STEP_DONE) return;
    const uint16_t now = timer_read();

    switch (step) {
        case STEP_WAIT_BOOT:
            // timer_read() starts at 0 at boot, and this runs well before it wraps
            if (now < STORAGE_TEST_DELAY_MS) return;
            spi_init();
            result     = STORAGE_TEST_RUNNING;
            step_start = now;
            step       = STEP_IDLE_CHECK;
            break;

        case STEP_IDLE_CHECK:
            // a reset mid-erase leaves the chip busy, and it ignores the id command until it's done
            if (!storage_flash_read_busy(&busy)) return;
            if (!busy) {
                step = STEP_ID;
            } else if (timer_elapsed(step_start) > STORAGE_ERASE_TIMEOUT_MS) {
                finish(STORAGE_TEST_BUSY_TIMEOUT);
            }
            break;

        case STEP_ID:
            if (!storage_flash_jedec_id(&jedec_id)) return;
            if (jedec_id != STORAGE_FLASH_JEDEC_ID) {
                finish(STORAGE_TEST_NO_CHIP);
                return;
            }
            step = STEP_ERASE;
            break;

        case STEP_ERASE:
            if (!storage_flash_erase_sector(STORAGE_TEST_SECTOR)) return;
            step_start = last_poll = now;
            step                   = STEP_ERASE_WAIT;
            break;

        case STEP_ERASE_WAIT:
            if (timer_elapsed(last_poll) < STORAGE_POLL_MS) return;
            last_poll = now;
            if (!storage_flash_read_busy(&busy)) return;
            if (!busy) {
                erase_ms = timer_elapsed(step_start);
                step     = STEP_BLANK_CHECK;
            } else if (timer_elapsed(step_start) > STORAGE_ERASE_TIMEOUT_MS) {
                finish(STORAGE_TEST_ERASE_TIMEOUT);
            }
            break;

        case STEP_BLANK_CHECK:
            if (!storage_flash_read(STORAGE_TEST_SECTOR, page, TEST_LEN)) return;
            for (uint16_t i = 0; i < TEST_LEN; i++) {
                if (page[i] != 0xFF) {
                    finish(STORAGE_TEST_NOT_BLANK);
                    return;
                }
            }
            seed = (uint8_t)now;
            for (uint16_t i = 0; i < TEST_LEN; i++) page[i] = pattern_byte(i, seed);
            step = STEP_PROGRAM;
            break;

        case STEP_PROGRAM:
            if (!storage_flash_program(STORAGE_TEST_SECTOR, page, TEST_LEN)) return;
            step_start = last_poll = now;
            step                   = STEP_PROGRAM_WAIT;
            break;

        case STEP_PROGRAM_WAIT:
            if (timer_elapsed(last_poll) < STORAGE_POLL_MS) return;
            last_poll = now;
            if (!storage_flash_read_busy(&busy)) return;
            if (!busy) {
                step = STEP_VERIFY;
            } else if (timer_elapsed(step_start) > STORAGE_PROGRAM_TIMEOUT_MS) {
                finish(STORAGE_TEST_PROGRAM_TIMEOUT);
            }
            break;

        case STEP_VERIFY:
            memset(page, 0, TEST_LEN);
            if (!storage_flash_read(STORAGE_TEST_SECTOR, page, TEST_LEN)) return;
            for (uint16_t i = 0; i < TEST_LEN; i++) {
                if (page[i] != pattern_byte(i, seed)) {
                    finish(STORAGE_TEST_VERIFY_FAIL);
                    return;
                }
            }
            finish(STORAGE_TEST_OK);
            break;

        case STEP_DONE:
            break;
    }
}
