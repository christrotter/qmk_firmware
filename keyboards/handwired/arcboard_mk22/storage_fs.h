// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// littlefs on the spi flash, run by its own thread (keyboard-files.md). it mounts, counts boots, writes and checks a
// test file, and answers the host's raw hid file requests (storage_files.c); the main loop reads the status for the
// config page
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    STORAGE_FS_OFF,       // not started: the chip self-test hasn't passed (yet)
    STORAGE_FS_MOUNTING,
    STORAGE_FS_TESTING,   // writing and checking the test file
    STORAGE_FS_READY,
    STORAGE_FS_STRESSING, // unused since 4.2.0 (the config screen's stress run is gone); kept so INFO's state numbers stay
    STORAGE_FS_FAILED,    // storage_fs_error() and storage_fs_fail_step() say where
} storage_fs_state_t;

typedef enum {
    STORAGE_FS_STEP_NONE,
    STORAGE_FS_STEP_MOUNT,  // mount, or format and mount, failed
    STORAGE_FS_STEP_BOOTS,  // reading or writing the boot count
    STORAGE_FS_STEP_WRITE,  // writing the test file
    STORAGE_FS_STEP_READ,   // reading it back
    STORAGE_FS_STEP_VERIFY, // it read back different
} storage_fs_step_t;

void               storage_fs_start(void);  // from storage.c, once the chip has passed its self-test
void               storage_hid_receive(const uint8_t *data); // main loop: a raw hid _FILES packet (master only)
void               storage_fs_task(void);   // main loop, every pass: sends the file thread's reply when it's ready
bool               storage_fs_local_request(const uint8_t *req, uint8_t *out, uint32_t timeout_ms); // main loop, blocking: a request of the firmware's own (rom_link.c)
void               storage_fs_remote(const uint8_t *data, uint8_t *out); // other half, serial thread: a request over the split
void               storage_fs_yield(void);   // file thread: answers a waiting request in the middle of a long job
void               storage_fs_changed(void); // file thread: something the config page shows changed

// a host sync (SYNC_BEGIN to SYNC_END, plus copying the pushed files to the other half), for the fins and messages
typedef enum {
    STORAGE_SYNC_RUNNING,
    STORAGE_SYNC_OK,
    STORAGE_SYNC_FAILED,
} storage_sync_result_t;

typedef struct {
    uint8_t  id;     // which sync; 0 before the first. a new id is a new sync
    uint8_t  result; // storage_sync_result_t
    uint32_t total;  // bytes it expects to move: pushed + pulled, + pushed again if the other half is connected
    uint32_t done;
} storage_sync_t;

void storage_sync_get(storage_sync_t *out); // main loop: a consistent copy of the latest sync
storage_fs_state_t storage_fs_state(void);
uint16_t           storage_fs_generation(void); // changes whenever anything below does, so the config page knows to redraw
uint32_t           storage_fs_boots(void);      // mounts counted in /sys/boots, this one included
uint16_t           storage_fs_used_kb(void);
uint16_t           storage_fs_write_ms(void);   // how long the last test-file write took
int16_t            storage_fs_error(void);      // littlefs error code (negative), 0 if none
storage_fs_step_t  storage_fs_fail_step(void);

// counts since boot, for the scan telemetry (each wraps at 65536; the telemetry sends what they went up by a second)
typedef struct {
    uint16_t pages;        // flash pages programmed
    uint16_t erases;       // sectors erased
    uint16_t host_packets; // _FILES packets from the host (master)
    uint16_t split_rpcs;   // file protocol rpcs to the other half (master: copying, storage_split.c)
    uint16_t reads;        // spi reads of the chip (littlefs's, after the line cache in storage_fs.c)
    uint32_t read_bytes;   // bytes they read
    uint16_t read_calls;   // littlefs's reads (bd_read), answered from the line cache or the chip
    uint16_t cache_hits;   // the line cache's hits
} storage_stats_t;
extern volatile storage_stats_t storage_stats;
