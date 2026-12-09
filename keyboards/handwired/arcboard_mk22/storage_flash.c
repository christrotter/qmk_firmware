// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the chip shares spi1 with the display and the trackball. spi_start takes the bus lock, so each transfer here is
// atomic against them. the chip itself can have two users: the file thread, and (with STORAGE_EEPROM) qmk's settings on
// the main loop. a program or erase keeps the chip busy after its command, and a command sent meanwhile is ignored or
// reads garbage, so every command below takes the chip lock, reads the status, and goes ahead only if the chip is idle.
// the lock also keeps a write enable and its program or erase together

#include "quantum.h"
#include "spi_master.h"
#include "storage_flash.h"

#define CMD_WRITE_ENABLE 0x06
#define CMD_READ_STATUS1 0x05
#define CMD_READ_DATA 0x03
#define CMD_PAGE_PROGRAM 0x02
#define CMD_SECTOR_ERASE 0x20
#define CMD_BLOCK_ERASE 0xD8
#define CMD_JEDEC_ID 0x9F
#define STATUS1_BUSY 0x01

// command bytes go out by dma, so they live here rather than on a caller's stack (which may one day be in ccm)
static uint8_t cmd_buf[4];
static uint8_t reply_buf[3];
static MUTEX_DECL(chip);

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

static bool status_busy(bool *busy) {
    cmd_buf[0] = CMD_READ_STATUS1;
    if (!transfer(1, NULL, 0, reply_buf, 1)) return false;
    *busy = reply_buf[0] & STATUS1_BUSY;
    return true;
}

// with the lock held: true if the chip has finished its last program or erase
static bool idle(void) {
    bool busy;
    return status_busy(&busy) && !busy;
}

bool storage_flash_read_busy(bool *busy) {
    chMtxLock(&chip);
    const bool ok = status_busy(busy);
    chMtxUnlock(&chip);
    return ok;
}

bool storage_flash_jedec_id(uint32_t *id) {
    chMtxLock(&chip);
    bool ok = idle();
    if (ok) {
        cmd_buf[0] = CMD_JEDEC_ID;
        ok         = transfer(1, NULL, 0, reply_buf, 3);
        *id        = ((uint32_t)reply_buf[0] << 16) | ((uint32_t)reply_buf[1] << 8) | reply_buf[2];
    }
    chMtxUnlock(&chip);
    return ok;
}

bool storage_flash_read(uint32_t addr, uint8_t *buf, uint16_t len) {
    chMtxLock(&chip);
    const bool ok = idle() && transfer(address_cmd(CMD_READ_DATA, addr), NULL, 0, buf, len);
    chMtxUnlock(&chip);
    return ok;
}

// write enable, then op at addr (with any data), as one locked step on an idle chip. write enable stays set until the
// next program or erase, so a retry after a failed transfer is safe
static bool write_op(uint8_t op, uint32_t addr, const uint8_t *data, uint16_t len) {
    chMtxLock(&chip);
    bool ok = idle() && write_enable();
    if (ok) ok = transfer(address_cmd(op, addr), data, len, NULL, 0);
    chMtxUnlock(&chip);
    return ok;
}

bool storage_flash_program(uint32_t addr, const uint8_t *buf, uint16_t len) {
    return write_op(CMD_PAGE_PROGRAM, addr, buf, len);
}

bool storage_flash_erase_sector(uint32_t addr) {
    return write_op(CMD_SECTOR_ERASE, addr, NULL, 0);
}

bool storage_flash_erase_block(uint32_t addr) {
    return write_op(CMD_BLOCK_ERASE, addr, NULL, 0);
}
