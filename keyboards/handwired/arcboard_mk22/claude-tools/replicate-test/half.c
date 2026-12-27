// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// one half: storage_files.c and storage_replicate.c on littlefs, on a flash chip in ram. built as a library that test.c
// loads twice, so that each half has its own memory. chip reads are counted after a line cache like storage_fs.c's
#include "quantum.h"
#include "littlefs/lfs.h"
#include "storage_files.h"
#include "storage_replicate.h"
#include "storage_split.h"
#include "storage_fs.h"

#define BLOCK 4096
#define BLOCKS 1024
#define LINE 256
#define LINES 8

static uint8_t  flash[BLOCK * BLOCKS];
static uint32_t line_at[LINES], line_used[LINES], line_clock;
static lfs_t    fs;
uint32_t        half_reads, half_requests; // chip reads, and requests to the other half
bool (*half_link)(const uint8_t *request, uint8_t *reply);

static int bd_read(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, void *buffer, lfs_size_t size) {
    const uint32_t from = block * BLOCK + off;
    for (uint32_t line = from / LINE; line <= (from + size - 1) / LINE; line++) {
        int slot = 0;
        bool hit = false;
        for (int i = 0; i < LINES && !hit; i++) {
            if (line_used[i] && line_at[i] == line) {
                slot = i;
                hit  = true;
            } else if (line_used[i] < line_used[slot]) {
                slot = i;
            }
        }
        half_reads += !hit;
        line_at[slot]   = line;
        line_used[slot] = ++line_clock;
    }
    memcpy(buffer, &flash[from], size);
    return 0;
}
static int bd_prog(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, const void *buffer, lfs_size_t size) {
    memcpy(&flash[block * BLOCK + off], buffer, size);
    memset(line_used, 0, sizeof(line_used));
    return 0;
}
static int bd_erase(const struct lfs_config *c, lfs_block_t block) {
    memset(&flash[block * BLOCK], 0xFF, BLOCK);
    memset(line_used, 0, sizeof(line_used));
    return 0;
}
static int bd_sync(const struct lfs_config *c) {
    return 0;
}

static uint8_t                 read_buffer[256], prog_buffer[256], lookahead[32];
static const struct lfs_config config = {
    .read = bd_read, .prog = bd_prog, .erase = bd_erase, .sync = bd_sync, .read_size = 16, .prog_size = 16, .block_size = BLOCK, .block_count = BLOCKS, .block_cycles = 500, .cache_size = 256, .lookahead_size = 32, .read_buffer = read_buffer, .prog_buffer = prog_buffer, .lookahead_buffer = lookahead,
};

void storage_fs_yield(void) {}
void storage_fs_changed(void) {}
bool storage_split_request(const uint8_t *request, uint8_t *reply) {
    half_requests++;
    return half_link(request, reply);
}

int half_start(bool wipe) {
    if (wipe) {
        memset(flash, 0xFF, sizeof(flash));
        int err = lfs_format(&fs, &config);
        if (err) return err;
    }
    int err = lfs_mount(&fs, &config);
    if (err) return err;
    lfs_mkdir(&fs, "/sys");
    storage_files_mounted(&fs);
    return 0;
}
void half_request(const uint8_t *request, uint8_t *reply) {
    memset(reply, 0, 32);
    storage_files_handle(&fs, true, request, reply);
}
bool half_put(const char *name, const void *data, uint32_t len) {
    return storage_files_put(&fs, name, data, len);
}
int half_replicate(void) {
    storage_replicate(&fs, 1);
    return storage_replica_state();
}
void half_forget(const char *name) {
    storage_replicate_forget(name);
}
