// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// keeps both halves' host files the same (phase 5 of keyboard-files.md). runs on the file thread of the half with usb
#pragma once

#include <stdint.h>
#include "littlefs/lfs.h"

typedef enum {
    STORAGE_REPLICA_UNKNOWN, // not checked yet
    STORAGE_REPLICA_SAME,    // both halves have the same files
    STORAGE_REPLICA_COPYING,
    STORAGE_REPLICA_FAILED,  // the other half didn't answer, or a copy failed; tried again later
} storage_replica_t;

void              storage_replicate(lfs_t *fs, uint16_t session); // compare both halves and copy what differs
void              storage_replicate_forget(const char *name);     // the host deleted it here: delete it there too
storage_replica_t storage_replica_state(void);
