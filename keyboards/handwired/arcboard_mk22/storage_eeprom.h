// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// counters from the settings store on the spi flash (storage_eeprom.c), for the config screen while issue 35 is open.
// diagnostic only: nothing here changes what's stored. RAM, this half, since boot; each counter stops at 255
#pragma once

#include <stdint.h>

typedef struct {
    uint16_t log_entries;  // write-log entries qmk's wear leveling played back at boot (0 after EE_CLR's own boot)
    uint8_t  boot_erases;  // erases during that playback: qmk found a garbled entry and kept only what it read before it
    uint8_t  read_fails;   // reads that gave up (chip busy or bus unavailable through every retry)
    uint8_t  verify_fails; // writes whose read-back didn't match what was sent
} storage_eeprom_stats_t;

const storage_eeprom_stats_t *storage_eeprom_stats(void);
void                          storage_eeprom_boot_done(void); // from keyboard_pre_init_kb: boot playback is over
