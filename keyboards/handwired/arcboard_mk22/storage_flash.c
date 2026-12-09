// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the chip shares spi1 with the display and the trackball. spi_start takes the bus lock, so each command here is
// atomic against them. only one caller uses the chip at a time (the self-test, then the file thread), so a write enable
// and the program or erase after it can't be split by another user of the chip

#include "quantum.h"
#include "spi_master.h"
#include "storage_flash.h"

#define CMD_WRITE_ENABLE 0x06
#define CMD_READ_STATUS1 0x05
#define CMD_READ_DATA 0x03
#define CMD_PAGE_PROGRAM 0x02
#define CMD_SECTOR_ERASE 0x20
#define CMD_JEDEC_ID 0x9F
#define STATUS1_BUSY 0x01

// command bytes go out by dma, so they live here rather than on a caller's stack (which may one day be in ccm)
static uint8_t cmd_buf[4];
static uint8_t reply_buf[3];

// one chip-select cycle: send cmd_len bytes of cmd_buf (and any data after them), then read in_len bytes back
static bool transfer(uint16_t cmd_len, const uint8_t *data, uint16_t data_len, uint8_t *in, uint16_t in_len) {
    if (!spi_start(STORAGE_FLASH_CS_PIN, false, 0, STORAGE_FLASH_SPI_DIVISOR)) return false;
    spi_transmit(cmd_buf, cmd_len);
    if (data_len) spi_transmit(data, data_len);
    if (in_len) spi_receive(in, in_len);
    spi_stop();
    return true;
}

static uint16_t address_cmd(uint8_t op, uint32_t addr) {
    cmd_buf[0] = op;
    cmd_buf[1] = addr >> 16;
    cmd_buf[2] = addr >> 8;
    cmd_buf[3] = addr;
    return 4;
}

static bool write_enable(void) {
    cmd_buf[0] = CMD_WRITE_ENABLE;
    return transfer(1, NULL, 0, NULL, 0);
}

bool storage_flash_read_busy(bool *busy) {
    cmd_buf[0] = CMD_READ_STATUS1;
    if (!transfer(1, NULL, 0, reply_buf, 1)) return false;
    *busy = reply_buf[0] & STATUS1_BUSY;
    return true;
}

bool storage_flash_jedec_id(uint32_t *id) {
    cmd_buf[0] = CMD_JEDEC_ID;
    if (!transfer(1, NULL, 0, reply_buf, 3)) return false;
    *id = ((uint32_t)reply_buf[0] << 16) | ((uint32_t)reply_buf[1] << 8) | reply_buf[2];
    return true;
}

bool storage_flash_read(uint32_t addr, uint8_t *buf, uint16_t len) {
    return transfer(address_cmd(CMD_READ_DATA, addr), NULL, 0, buf, len);
}

// a failed write enable or program leaves nothing half done: write enable just stays set until the next program or
// erase, so a retry is safe
bool storage_flash_program(uint32_t addr, const uint8_t *buf, uint16_t len) {
    if (!write_enable()) return false;
    return transfer(address_cmd(CMD_PAGE_PROGRAM, addr), buf, len, NULL, 0);
}

bool storage_flash_erase_sector(uint32_t addr) {
    if (!write_enable()) return false;
    return transfer(address_cmd(CMD_SECTOR_ERASE, addr), NULL, 0, NULL, 0);
}
