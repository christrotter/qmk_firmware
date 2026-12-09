// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// littlefs on the spi flash, run by its own chibios thread so the main loop never waits on the chip.
//
// chibios here doesn't time-slice threads of equal priority (CH_CFG_TIME_QUANTUM 0), and qmk's main loop never
// sleeps, so a thread below it would hardly ever run. this one sits above it instead and is asleep almost all the
// time: it wakes for one short piece of work (one page programmed, one status read), then sleeps again, 1 ms at a time
// while the chip is busy and STORAGE_FS_PAGE_GAP_MS between pages. the main loop only loses those short bursts.
//
// the thread calls nothing from qmk except the spi driver (through storage_flash.c), and talks to the main loop only
// through the volatile status below and the stress flag

#include "quantum.h"
#include <ch.h>
#include "littlefs/lfs.h"
#include "storage_flash.h"
#include "storage_fs.h"

#define FS_READ_SIZE 16  // bytes; nor flash can read and program any size, so keep littlefs's smallest units small
#define FS_PROG_SIZE 16
#define FS_BLOCK_CYCLES 500 // erases before littlefs moves metadata to spread wear; its recommended range is 100-1000
#define BOOTS_PATH "/sys/boots"
#define TEST_PATH "/sys/test"

// all of these are in main ram, not ccm: spi transfers use dma, and littlefs hands these buffers to the driver
static uint8_t read_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t prog_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t lookahead_buffer[STORAGE_FS_LOOKAHEAD_SIZE];
static uint8_t file_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t chunk[STORAGE_FLASH_PAGE_SIZE];
static THD_WORKING_AREA(fs_thread_area, STORAGE_FS_STACK_SIZE);

static lfs_t fs;

static volatile storage_fs_state_t state;
static volatile uint16_t           generation, used_kb, write_ms, rewrites;
static volatile uint32_t           boots;
static volatile int16_t            error;
static volatile storage_fs_step_t  fail_step;
static volatile bool               stress_requested;

storage_fs_state_t storage_fs_state(void) {
    return state;
}
uint16_t storage_fs_generation(void) {
    return generation;
}
uint32_t storage_fs_boots(void) {
    return boots;
}
uint16_t storage_fs_used_kb(void) {
    return used_kb;
}
uint16_t storage_fs_write_ms(void) {
    return write_ms;
}
uint16_t storage_fs_rewrites(void) {
    return rewrites;
}
int16_t storage_fs_error(void) {
    return error;
}
storage_fs_step_t storage_fs_fail_step(void) {
    return fail_step;
}

void storage_fs_stress(void) {
    stress_requested = true;
}

static void set_state(storage_fs_state_t s) {
    state = s;
    generation++;
}

// ---- block device: littlefs's view of the chip. runs on the file thread only

static uint32_t block_addr(lfs_block_t block, lfs_off_t off) {
    return STORAGE_FS_START + block * STORAGE_FLASH_SECTOR_SIZE + off;
}

// sleeps until the chip has finished its program or erase. a status read that can't get the bus counts as busy
static bool wait_ready(uint16_t timeout_ms) {
    for (uint16_t waited = 0;; waited += STORAGE_POLL_MS) {
        bool busy;
        if (storage_flash_read_busy(&busy) && !busy) return true;
        if (waited >= timeout_ms) return false;
        chThdSleepMilliseconds(STORAGE_POLL_MS);
    }
}

// a command only fails if spi_start does, which with the bus lock shouldn't happen; give up after a few tries
#define RETRY(cmd)                                                    \
    for (uint8_t tries = 0; !(cmd); tries++) {                        \
        if (tries >= STORAGE_FS_RETRIES) return LFS_ERR_IO;           \
        chThdSleepMilliseconds(STORAGE_POLL_MS);                      \
    }

static int bd_read(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, void *buffer, lfs_size_t size) {
    uint8_t *out = buffer;
    while (size) {
        // spi_receive takes a 16-bit length
        const uint16_t len = size > STORAGE_FLASH_SECTOR_SIZE ? STORAGE_FLASH_SECTOR_SIZE : size;
        RETRY(storage_flash_read(block_addr(block, off), out, len));
        out += len;
        off += len;
        size -= len;
    }
    return LFS_ERR_OK;
}

// one page at a time, with a rest after each: this is what spreads a write out so the main loop barely notices
static int bd_prog(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, const void *buffer, lfs_size_t size) {
    const uint8_t *in = buffer;
    while (size) {
        const uint32_t addr     = block_addr(block, off);
        const uint16_t to_page  = STORAGE_FLASH_PAGE_SIZE - (addr % STORAGE_FLASH_PAGE_SIZE);
        const uint16_t len      = size < to_page ? size : to_page;
        RETRY(storage_flash_program(addr, in, len));
        if (!wait_ready(STORAGE_PROGRAM_TIMEOUT_MS)) return LFS_ERR_IO;
        if (STORAGE_FS_PAGE_GAP_MS) chThdSleepMilliseconds(STORAGE_FS_PAGE_GAP_MS);
        in += len;
        off += len;
        size -= len;
    }
    return LFS_ERR_OK;
}

static int bd_erase(const struct lfs_config *c, lfs_block_t block) {
    RETRY(storage_flash_erase_sector(block_addr(block, 0)));
    return wait_ready(STORAGE_ERASE_TIMEOUT_MS) ? LFS_ERR_OK : LFS_ERR_IO;
}

static int bd_sync(const struct lfs_config *c) {
    return LFS_ERR_OK; // every program has finished by the time bd_prog returns
}

static const struct lfs_config fs_config = {
    .read             = bd_read,
    .prog             = bd_prog,
    .erase            = bd_erase,
    .sync             = bd_sync,
    .read_size        = FS_READ_SIZE,
    .prog_size        = FS_PROG_SIZE,
    .block_size       = STORAGE_FLASH_SECTOR_SIZE,
    .block_count      = STORAGE_FS_BLOCKS,
    .block_cycles     = FS_BLOCK_CYCLES,
    .cache_size       = STORAGE_FS_CACHE_SIZE,
    .lookahead_size   = STORAGE_FS_LOOKAHEAD_SIZE,
    .read_buffer      = read_buffer,
    .prog_buffer      = prog_buffer,
    .lookahead_buffer = lookahead_buffer,
};

// ---- the thread's jobs

static bool fail(storage_fs_step_t step, int err) {
    error     = err;
    fail_step = step;
    set_state(STORAGE_FS_FAILED);
    return false;
}

static int open_file(lfs_file_t *file, const char *path, int flags) {
    static struct lfs_file_config file_config = {.buffer = file_buffer}; // one file open at a time
    return lfs_file_opencfg(&fs, file, path, flags, &file_config);
}

static bool mount(void) {
    int err = lfs_mount(&fs, &fs_config);
    if (err) {
        // a blank chip, or one that never held littlefs. anything that was there is lost; for now there's nothing
        // worth keeping, but once the host's files live here this wants a second thought
        err = lfs_format(&fs, &fs_config);
        if (!err) err = lfs_mount(&fs, &fs_config);
    }
    if (err) return fail(STORAGE_FS_STEP_MOUNT, err);
    err = lfs_mkdir(&fs, "/sys");
    if (err && err != LFS_ERR_EXIST) return fail(STORAGE_FS_STEP_MOUNT, err);
    return true;
}

static bool count_boot(void) {
    lfs_file_t file;
    uint32_t   count = 0;
    int        err   = open_file(&file, BOOTS_PATH, LFS_O_RDWR | LFS_O_CREAT);
    if (err) return fail(STORAGE_FS_STEP_BOOTS, err);
    const lfs_ssize_t got = lfs_file_read(&fs, &file, &count, sizeof(count));
    if (got != sizeof(count)) count = 0; // new file (or a short one): start again
    count++;
    lfs_ssize_t put = lfs_file_rewind(&fs, &file);
    if (put >= 0) put = lfs_file_write(&fs, &file, &count, sizeof(count));
    err = lfs_file_close(&fs, &file);
    if (put < 0) return fail(STORAGE_FS_STEP_BOOTS, put);
    if (err) return fail(STORAGE_FS_STEP_BOOTS, err);
    boots = count;
    return true;
}

// the pattern depends on the pass, so each rewrite has to really land to read back right
static void fill_chunk(uint32_t pass, uint16_t index) {
    for (uint16_t i = 0; i < sizeof(chunk); i++) chunk[i] = (uint8_t)(i * 31 + index * 7 + pass * 13);
}

static bool test_file(void) {
    static uint32_t pass;
    const uint16_t  chunks = STORAGE_FS_TEST_SIZE / sizeof(chunk);
    lfs_file_t      file;
    pass++;

    const systime_t started = chVTGetSystemTimeX();
    int             err     = open_file(&file, TEST_PATH, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC);
    if (err) return fail(STORAGE_FS_STEP_WRITE, err);
    for (uint16_t n = 0; n < chunks; n++) {
        fill_chunk(pass, n);
        const lfs_ssize_t put = lfs_file_write(&fs, &file, chunk, sizeof(chunk));
        if (put != sizeof(chunk)) {
            lfs_file_close(&fs, &file);
            return fail(STORAGE_FS_STEP_WRITE, put < 0 ? put : LFS_ERR_NOSPC);
        }
    }
    err = lfs_file_close(&fs, &file); // the data is only safe once this returns
    if (err) return fail(STORAGE_FS_STEP_WRITE, err);
    write_ms = TIME_I2MS(chVTTimeElapsedSinceX(started));

    err = open_file(&file, TEST_PATH, LFS_O_RDONLY);
    if (err) return fail(STORAGE_FS_STEP_READ, err);
    for (uint16_t n = 0; n < chunks; n++) {
        const lfs_ssize_t got = lfs_file_read(&fs, &file, chunk, sizeof(chunk));
        if (got != sizeof(chunk)) {
            lfs_file_close(&fs, &file);
            return fail(STORAGE_FS_STEP_READ, got < 0 ? got : LFS_ERR_CORRUPT);
        }
        for (uint16_t i = 0; i < sizeof(chunk); i++) {
            if (chunk[i] != (uint8_t)(i * 31 + n * 7 + pass * 13)) {
                lfs_file_close(&fs, &file);
                return fail(STORAGE_FS_STEP_VERIFY, LFS_ERR_CORRUPT);
            }
        }
    }
    lfs_file_close(&fs, &file);

    rewrites++;
    const lfs_ssize_t blocks = lfs_fs_size(&fs);
    if (blocks >= 0) used_kb = blocks * (STORAGE_FLASH_SECTOR_SIZE / 1024);
    generation++;
    return true;
}

static THD_FUNCTION(fs_thread, arg) {
    chRegSetThreadName("storage");
    set_state(STORAGE_FS_MOUNTING);
    if (!mount() || !count_boot()) return;
    set_state(STORAGE_FS_TESTING);
    if (!test_file()) return;
    set_state(STORAGE_FS_READY);

    while (true) {
        chThdSleepMilliseconds(STORAGE_FS_IDLE_MS);
        if (!stress_requested) continue;
        stress_requested = false;
        set_state(STORAGE_FS_STRESSING);
        const systime_t started = chVTGetSystemTimeX();
        while (TIME_I2MS(chVTTimeElapsedSinceX(started)) < STORAGE_FS_STRESS_MS) {
            if (!test_file()) return;
        }
        set_state(STORAGE_FS_READY);
    }
}

void storage_fs_start(void) {
    static bool started;
    if (started) return;
    started = true;
    // above the main loop (NORMALPRIO), so it runs when it wakes; see the top of this file
    chThdCreateStatic(fs_thread_area, sizeof(fs_thread_area), NORMALPRIO + 1, fs_thread, NULL);
}
