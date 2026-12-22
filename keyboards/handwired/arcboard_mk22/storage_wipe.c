// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the factory wipe (bootloader.md). the request only leaves a marker in ccm ram and the caller resets; the next boot
// erases before anything reads the chip, from backing_store_init (qmk's settings, in keyboard_setup), so nothing is
// running that could be mid-write, and the boot carries on down the factory-new path: qmk finds no settings and writes
// its defaults, and storage_fs.c finds no superblock and formats, seeds the layers and counts boot 1.
//
// erased: the settings' 64 KB block, and littlefs's blocks 0 and 1 (its superblock pair; with both gone the mount
// formats). the rest of littlefs's 4 MB keeps its old bytes until reused, unreachable once formatted: erasing it all
// would hold the boot for ~10 s typical (64 block erases, datasheet from memory). the self-test sector, the program
// flash and the other half aren't touched.
//
// it all happens before the matrix scan starts, so it costs no scans: ~0.25 s typical, ~3 s at the datasheet's worst
// (from memory). ccm ram keeps the marker over a reset but not a power cut, and tinyuf2 doesn't touch it (rom_link.c)

#include "quantum.h"
#include "storage_flash.h"
#include "storage_wipe.h"

#define WIPE_MAGIC 0x57495045u // "WIPE"
#define WIPE_MARKER ((volatile uint32_t *)STORAGE_WIPE_MARKER_ADDR)
#define WIPE_FS_SUPERBLOCKS 2 // littlefs keeps its superblock in the metadata pair at blocks 0 and 1

static storage_wipe_t result;

void storage_wipe_request(void) {
    *WIPE_MARKER = WIPE_MAGIC;
}

storage_wipe_t storage_wipe_result(void) {
    return result;
}

// waits up to timeout_ms for the chip to go idle
static bool wait_idle(uint16_t timeout_ms) {
    for (uint16_t waited = 0;; waited++) {
        bool busy;
        if (storage_flash_read_busy(&busy) && !busy) return true;
        if (waited >= timeout_ms) return false;
        wait_ms(1);
    }
}

// starts an erase, waiting out whatever the chip was doing when the half reset, then waits for it to finish
static bool erase(bool block, uint32_t addr, uint16_t timeout_ms) {
    if (!wait_idle(STORAGE_BUSY_TIMEOUT_MS)) return false;
    if (!(block ? storage_flash_erase_block(addr) : storage_flash_erase_sector(addr))) return false;
    return wait_idle(timeout_ms);
}

void storage_wipe_boot(void) {
    if (*WIPE_MARKER != WIPE_MAGIC) return;
    // cleared first and read back, as rom_link.c does: a marker that won't clear would wipe on every boot
    *WIPE_MARKER = 0;
    if (*WIPE_MARKER != 0) {
        result = STORAGE_WIPE_FAILED;
        return;
    }
    bool ok = erase(true, STORAGE_EEPROM_ADDR, STORAGE_ERASE_BLOCK_TIMEOUT_MS);
    for (uint32_t i = 0; i < WIPE_FS_SUPERBLOCKS; i++) {
        ok = erase(false, STORAGE_FS_START + i * STORAGE_FLASH_SECTOR_SIZE, STORAGE_ERASE_TIMEOUT_MS) && ok;
    }
    result = ok ? STORAGE_WIPE_DONE : STORAGE_WIPE_FAILED;
}
