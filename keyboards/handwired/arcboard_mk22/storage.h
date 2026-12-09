// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// spi flash storage (W25Q128JV). phase 1 of keyboard-files.md: a self-test a few seconds after boot, on each half's own
// chip, with the result for the config page
#pragma once

#include <stdint.h>

typedef enum {
    STORAGE_TEST_PENDING,         // waiting for STORAGE_TEST_DELAY_MS after boot
    STORAGE_TEST_RUNNING,
    STORAGE_TEST_OK,
    STORAGE_TEST_NO_CHIP,         // jedec id wasn't STORAGE_FLASH_JEDEC_ID; storage_jedec_id() has what came back
    STORAGE_TEST_BUSY_TIMEOUT,    // the chip was still busy from before boot and never finished
    STORAGE_TEST_ERASE_TIMEOUT,
    STORAGE_TEST_NOT_BLANK,       // the erased sector didn't read back as all 0xff
    STORAGE_TEST_PROGRAM_TIMEOUT,
    STORAGE_TEST_VERIFY_FAIL,     // the written pattern didn't read back
} storage_test_t;

void           storage_task(void); // from housekeeping_task_kb; returns straight away once the test is done
storage_test_t storage_test_result(void);
uint32_t       storage_jedec_id(void);
uint16_t       storage_erase_ms(void); // how long the test sector's erase took, to the nearest STORAGE_POLL_MS
