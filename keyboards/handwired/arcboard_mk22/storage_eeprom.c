// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// settings (qmk's eeprom) on the spi flash instead of the mcu's last flash sector: phase 7 of keyboard-files.md, built
// only with STORAGE_EEPROM = yes (keyboard rules.mk, storage_eeprom.mk). qmk's wear leveling does the work; this is its
// backing store (WEAR_LEVELING_DRIVER = custom), on storage_flash.c, modelled on qmk's own
// drivers/wear_leveling/wear_leveling_flash_spi.c. that one can't be used as is: it brings qmk's spi flash driver, which
// has no lock, and the file thread uses the chip too.
//
// why: erasing the internal sector when the wear-leveling log fills stops the whole mcu for ~1-2 s (single-bank f407,
// estimated); a 64 KB block erase here takes ~150 ms (datasheet typical, from memory) and only waits the main loop.
//
// these run on the main loop (qmk reads settings at boot and writes them when they change). storage_flash.c's lock and
// idle check keep this and the file thread apart, and each function waits, 1 ms at a time, until the chip is idle again
// before it returns, so the main loop never leaves an operation running behind it

#include "quantum.h"
#include "spi_master.h"
#include "wear_leveling.h"
#include "wear_leveling_internal.h"
#include "storage_flash.h"
#include "storage_eeprom.h"
#include "storage_wipe.h"

_Static_assert(STORAGE_EEPROM_ADDR >= STORAGE_FS_START + STORAGE_FS_BLOCKS * (uint32_t)STORAGE_FLASH_SECTOR_SIZE, "the settings block overlaps littlefs");
_Static_assert(STORAGE_EEPROM_ADDR + WEAR_LEVELING_BACKING_SIZE <= STORAGE_TEST_SECTOR, "the settings block overlaps the self-test sector");
_Static_assert(WEAR_LEVELING_BACKING_SIZE == 65536, "the settings store is erased as one 64 KB block");

#define READ_CHUNK 4096 // bytes per read command (spi_receive takes a 16-bit length)
#define WRITE_BULK 32   // values complemented and written per step

// issue 35 diagnostics (storage_eeprom.h). booting is set from backing_store_init until keyboard_pre_init_kb, which
// covers qmk's whole log playback (eeprom_driver_init runs first in keyboard_setup) and nothing else
static storage_eeprom_stats_t stats;
static bool                   booting;

#define COUNT(field) \
    if (stats.field < UINT8_MAX) stats.field++

const storage_eeprom_stats_t *storage_eeprom_stats(void) {
    return &stats;
}

void storage_eeprom_boot_done(void) {
    booting = false;
}

// the chip's idle, or timeout_ms has passed
static bool wait_idle(uint16_t timeout_ms) {
    for (uint16_t waited = 0;; waited++) {
        bool busy;
        if (storage_flash_read_busy(&busy) && !busy) return true;
        if (waited >= timeout_ms) return false;
        wait_ms(1);
    }
}

// a command that found the chip busy (the file thread's work) waits for it and tries again
#define TRY(cmd)                                                                                                   \
    for (uint8_t tries = 0; !(cmd); tries++) {                                                                     \
        if (tries >= STORAGE_FS_RETRIES || !wait_idle(STORAGE_ERASE_BLOCK_TIMEOUT_MS)) return false;               \
    }

static bool read_range(uint32_t addr, uint8_t *out, size_t len) {
    while (len) {
        const uint16_t n = len > READ_CHUNK ? READ_CHUNK : len;
        for (uint8_t tries = 0; !storage_flash_read(addr, out, n); tries++) {
            if (tries >= STORAGE_FS_RETRIES || !wait_idle(STORAGE_ERASE_BLOCK_TIMEOUT_MS)) {
                COUNT(read_fails);
                return false;
            }
        }
        addr += n;
        out += n;
        len -= n;
    }
    return true;
}

static bool write_range(uint32_t addr, const uint8_t *in, size_t len) {
    while (len) {
        const uint16_t to_page = STORAGE_FLASH_PAGE_SIZE - (addr % STORAGE_FLASH_PAGE_SIZE);
        const uint16_t n       = len < to_page ? len : to_page;
        TRY(storage_flash_program(addr, in, n));
        if (!wait_idle(STORAGE_ERASE_BLOCK_TIMEOUT_MS)) return false;
        // read back, to catch a program the chip ignored (issue 35). counted only: what qmk does next is unchanged
        static uint8_t check[STORAGE_FLASH_PAGE_SIZE]; // main ram: spi transfers use dma
        if (!read_range(addr, check, n) || memcmp(check, in, n) != 0) COUNT(verify_fails);
        addr += n;
        in += n;
        len -= n;
    }
    return true;
}

bool backing_store_init(void) {
    booting = true;
    spi_init();
    gpio_set_pin_output(STORAGE_FLASH_CS_PIN);
    gpio_write_pin_high(STORAGE_FLASH_CS_PIN);
    // issue 35: qmk reads the settings here, in keyboard_setup, long before the trackball and display drivers set up
    // their chip selects. neither has a pull-up on the mainboard or loom and the trackball shares spi1's miso with the
    // flash, so a floating select could let it answer over the boot read. deselect both first; their drivers set the
    // same pins up again later
#if defined(PMW33XX_CS_PIN)
    gpio_set_pin_output(PMW33XX_CS_PIN);
    gpio_write_pin_high(PMW33XX_CS_PIN);
#endif
#if defined(DISPLAY_CS_PIN)
    gpio_set_pin_output(DISPLAY_CS_PIN);
    gpio_write_pin_high(DISPLAY_CS_PIN);
#endif
    storage_wipe_boot(); // a factory wipe asked for before this reset erases the settings before qmk reads them
    return true;
}

bool backing_store_unlock(void) {
    return true;
}

bool backing_store_lock(void) {
    return true;
}

bool backing_store_erase(void) {
    if (booting) COUNT(boot_erases);
    TRY(storage_flash_erase_block(STORAGE_EEPROM_ADDR));
    return wait_idle(STORAGE_ERASE_BLOCK_TIMEOUT_MS);
}

// stored complemented, as qmk's spi driver does: erased flash reads 0xff, which the wear leveling wants to read as 0
bool backing_store_read_bulk(uint32_t address, backing_store_int_t *values, size_t item_count) {
    if (!read_range(STORAGE_EEPROM_ADDR + address, (uint8_t *)values, item_count * sizeof(backing_store_int_t))) return false;
    for (size_t i = 0; i < item_count; i++) values[i] = ~values[i];
    return true;
}

bool backing_store_read(uint32_t address, backing_store_int_t *value) {
    if (!backing_store_read_bulk(address, value, 1)) return false;
    // at boot, single reads past the consolidated data and its hash are qmk playing back the log; it stops at the first 0
    if (booting && *value && address >= WEAR_LEVELING_LOGICAL_SIZE + sizeof(backing_store_int_t) && stats.log_entries < UINT16_MAX) stats.log_entries++;
    return true;
}

bool backing_store_write_bulk(uint32_t address, backing_store_int_t *values, size_t item_count) {
    static backing_store_int_t temp[WRITE_BULK]; // main ram: spi transfers use dma
    while (item_count) {
        const size_t n = MIN(item_count, (size_t)WRITE_BULK);
        for (size_t i = 0; i < n; i++) temp[i] = ~values[i];
        if (!write_range(STORAGE_EEPROM_ADDR + address, (const uint8_t *)temp, n * sizeof(backing_store_int_t))) return false;
        address += n * sizeof(backing_store_int_t);
        values += n;
        item_count -= n;
    }
    return true;
}

bool backing_store_write(uint32_t address, backing_store_int_t value) {
    return backing_store_write_bulk(address, &value, 1);
}
