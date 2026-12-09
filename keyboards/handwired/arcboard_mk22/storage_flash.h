// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// W25Q128JV commands, one chip-select cycle each. none of them wait for the chip: program and erase only start the
// operation, and the caller polls storage_flash_read_busy (the boot self-test from the main loop, the file thread by
// sleeping). each returns false if the spi bus couldn't be started, so the caller can retry.
// buffers must be in main ram, not ccm: spi transfers use dma
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STORAGE_FLASH_PAGE_SIZE 256    // a program can't cross a page boundary
#define STORAGE_FLASH_SECTOR_SIZE 4096 // the smallest erase

bool storage_flash_read_busy(bool *busy);
bool storage_flash_jedec_id(uint32_t *id);
bool storage_flash_read(uint32_t addr, uint8_t *buf, uint16_t len);
bool storage_flash_program(uint32_t addr, const uint8_t *buf, uint16_t len); // within one page
bool storage_flash_erase_sector(uint32_t addr);
