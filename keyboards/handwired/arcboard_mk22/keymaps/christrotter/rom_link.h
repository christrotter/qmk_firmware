// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// flashing the other half over the split link, through its stm32 rom bootloader (build-and-flash.md, "Flashing the
// other half over the split link"): the probe (5.13.0) and the flash (5.14.0)

#pragma once

#include <stdint.h>

// firmware.c's _FIRMWARE requests that come here
enum { FW_ROM_PROBE = 0x07, FW_FLASH_OTHER = 0x08 };

// the staged image on this half's spi flash: a 16-byte header (ARFW, address, length, crc-32, big-endian), then the bytes
#define ROM_IMAGE_FILE STORAGE_FILES_LOCAL_PREFIX "other.bin"

void rom_link_task(void);                         // every pass, both halves
void rom_link_command(const uint8_t command[4]); // slave: firmware.c's sync handler passes on the master's command
void rom_link_request(const uint8_t *data);      // master: FW_ROM_PROBE or FW_FLASH_OTHER, its key already checked
