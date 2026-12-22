// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the factory wipe (bootloader.md): this half's settings and littlefs erased on the boot after the request, so the boot
// finds them as a factory-new chip has them. built only with STORAGE_EEPROM, since it runs from its backing_store_init
#pragma once

typedef enum {
    STORAGE_WIPE_NONE,   // this boot wasn't asked to wipe
    STORAGE_WIPE_DONE,   // the settings block and littlefs's superblocks were erased before qmk read the settings
    STORAGE_WIPE_FAILED, // an erase didn't finish, or the request's marker couldn't be cleared (so nothing was erased)
} storage_wipe_t;

void           storage_wipe_request(void); // the next reset (not a power cut) wipes this half; the caller resets
void           storage_wipe_boot(void);    // from backing_store_init, before qmk reads the settings
storage_wipe_t storage_wipe_result(void);
