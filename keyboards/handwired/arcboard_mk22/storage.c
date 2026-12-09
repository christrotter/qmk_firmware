// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// spi flash self-test (phase 1 of keyboard-files.md). the chip shares spi1 with the display and the trackball, so each
// step is one short transaction and the main loop never waits on the chip: while it's busy erasing or programming, the
// task just reads the status register again every STORAGE_POLL_MS. if another device has the bus (spi_start fails),
// the step is tried again on the next pass

#include "quantum.h"
#include "spi_master.h"
#include "storage.h"

#define CMD_WRITE_ENABLE 0x06
#define CMD_READ_STATUS1 0x05
#define CMD_READ_DATA 0x03
#define CMD_PAGE_PROGRAM 0x02
#define CMD_SECTOR_ERASE 0x20
#define CMD_JEDEC_ID 0x9F
#define STATUS1_BUSY 0x01
#define PAGE_SIZE 256

static enum { STEP_WAIT_BOOT, STEP_IDLE_CHECK, STEP_ID, STEP_ERASE, STEP_ERASE_WAIT, STEP_BLANK_CHECK, STEP_PROGRAM, STEP_PROGRAM_WAIT, STEP_VERIFY, STEP_DONE } step;
static storage_test_t result = STORAGE_TEST_PENDING;
static uint32_t       jedec_id;
static uint16_t       erase_ms;

// main ram, not ccm: spi transfers use dma
static uint8_t page[PAGE_SIZE];

storage_test_t storage_test_result(void) {
    return result;
}

uint32_t storage_jedec_id(void) {
    return jedec_id;
}

uint16_t storage_erase_ms(void) {
    return erase_ms;
}

// one chip-select cycle: send the command (and any data after it), then read in_len bytes back
static bool transfer(const uint8_t *cmd, uint16_t cmd_len, const uint8_t *data, uint16_t data_len, uint8_t *in, uint16_t in_len) {
    if (!spi_start(STORAGE_FLASH_CS_PIN, false, 0, STORAGE_FLASH_SPI_DIVISOR)) return false;
    spi_transmit(cmd, cmd_len);
    if (data_len) spi_transmit(data, data_len);
    if (in_len) spi_receive(in, in_len);
    spi_stop();
    return true;
}

// true once the status register has been read; *busy says whether the chip is still working
static bool read_busy(bool *busy) {
    static uint8_t cmd = CMD_READ_STATUS1;
    static uint8_t status;
    if (!transfer(&cmd, 1, NULL, 0, &status, 1)) return false;
    *busy = status & STATUS1_BUSY;
    return true;
}

static bool write_enable(void) {
    static uint8_t cmd = CMD_WRITE_ENABLE;
    return transfer(&cmd, 1, NULL, 0, NULL, 0);
}

static void address_cmd(uint8_t *cmd, uint8_t op, uint32_t addr) {
    cmd[0] = op;
    cmd[1] = addr >> 16;
    cmd[2] = addr >> 8;
    cmd[3] = addr;
}

// the pattern changes every boot, so a pass can't come from an earlier boot's data
static uint8_t pattern_byte(uint16_t i, uint8_t seed) {
    return (uint8_t)(i * 7 + seed);
}

static void finish(storage_test_t r) {
    result = r;
    step   = STEP_DONE;
}

void storage_task(void) {
    static uint16_t step_start, last_poll;
    static uint8_t  seed;
    static uint8_t  cmd[4];
    bool            busy;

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
            if (!read_busy(&busy)) return;
            if (!busy) {
                step = STEP_ID;
            } else if (timer_elapsed(step_start) > STORAGE_ERASE_TIMEOUT_MS) {
                finish(STORAGE_TEST_BUSY_TIMEOUT);
            }
            break;

        case STEP_ID: {
            static uint8_t id_cmd = CMD_JEDEC_ID;
            uint8_t       *id     = page;
            if (!transfer(&id_cmd, 1, NULL, 0, id, 3)) return;
            jedec_id = ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
            if (jedec_id != STORAGE_FLASH_JEDEC_ID) {
                finish(STORAGE_TEST_NO_CHIP);
                return;
            }
            step = STEP_ERASE;
            break;
        }

        case STEP_ERASE:
            if (!write_enable()) return;
            address_cmd(cmd, CMD_SECTOR_ERASE, STORAGE_TEST_SECTOR);
            if (!transfer(cmd, 4, NULL, 0, NULL, 0)) return; // write enable is kept until the next erase/program, so retrying is safe
            step_start = last_poll = now;
            step                   = STEP_ERASE_WAIT;
            break;

        case STEP_ERASE_WAIT:
            if (timer_elapsed(last_poll) < STORAGE_POLL_MS) return;
            last_poll = now;
            if (!read_busy(&busy)) return;
            if (!busy) {
                erase_ms = timer_elapsed(step_start);
                step     = STEP_BLANK_CHECK;
            } else if (timer_elapsed(step_start) > STORAGE_ERASE_TIMEOUT_MS) {
                finish(STORAGE_TEST_ERASE_TIMEOUT);
            }
            break;

        case STEP_BLANK_CHECK:
            address_cmd(cmd, CMD_READ_DATA, STORAGE_TEST_SECTOR);
            if (!transfer(cmd, 4, NULL, 0, page, PAGE_SIZE)) return;
            for (uint16_t i = 0; i < PAGE_SIZE; i++) {
                if (page[i] != 0xFF) {
                    finish(STORAGE_TEST_NOT_BLANK);
                    return;
                }
            }
            seed = (uint8_t)now;
            for (uint16_t i = 0; i < PAGE_SIZE; i++) page[i] = pattern_byte(i, seed);
            step = STEP_PROGRAM;
            break;

        case STEP_PROGRAM:
            if (!write_enable()) return;
            address_cmd(cmd, CMD_PAGE_PROGRAM, STORAGE_TEST_SECTOR);
            if (!transfer(cmd, 4, page, PAGE_SIZE, NULL, 0)) return;
            step_start = last_poll = now;
            step                   = STEP_PROGRAM_WAIT;
            break;

        case STEP_PROGRAM_WAIT:
            if (timer_elapsed(last_poll) < STORAGE_POLL_MS) return;
            last_poll = now;
            if (!read_busy(&busy)) return;
            if (!busy) {
                step = STEP_VERIFY;
            } else if (timer_elapsed(step_start) > STORAGE_PROGRAM_TIMEOUT_MS) {
                finish(STORAGE_TEST_PROGRAM_TIMEOUT);
            }
            break;

        case STEP_VERIFY:
            memset(page, 0, PAGE_SIZE);
            address_cmd(cmd, CMD_READ_DATA, STORAGE_TEST_SECTOR);
            if (!transfer(cmd, 4, NULL, 0, page, PAGE_SIZE)) return;
            for (uint16_t i = 0; i < PAGE_SIZE; i++) {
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
