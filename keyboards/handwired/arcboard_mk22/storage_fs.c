// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// littlefs on the spi flash, run by its own chibios thread so the main loop never waits on the chip.
//
// chibios here doesn't time-slice threads of equal priority (CH_CFG_TIME_QUANTUM 0), and qmk's main loop never
// sleeps, so a thread below it would hardly ever run. this one sits above it instead and is asleep almost all the
// time: it wakes for one short piece of work (one page programmed, one status read), then sleeps again, 1 ms at a time
// while the chip is busy and STORAGE_FS_PAGE_GAP_MS between pages. the main loop only loses those short bursts.
//
// the thread calls nothing from qmk except the spi driver (through storage_flash.c). it talks to the main loop through
// the volatile status below and a one-packet mailbox for raw hid file requests: the main loop copies
// a request in and wakes the thread, the thread answers into the reply slot, and the main loop sends it (usb is only
// ever touched from the main loop)

#include "quantum.h"
#include <ch.h>
#include "littlefs/lfs.h"
#include "storage_flash.h"
#include "storage_fs.h"
#include "storage_files.h"
#include "storage_replicate.h"
#include "raw_hid.h"
#include "cpu_stats.h"

volatile storage_stats_t storage_stats;

#define FS_READ_SIZE 16  // bytes; nor flash can read and program any size, so keep littlefs's smallest units small
#define FS_PROG_SIZE 16
#define FS_BLOCK_CYCLES 500 // erases before littlefs moves metadata to spread wear; its recommended range is 100-1000
#define BOOTS_PATH "/sys/boots"
#define TEST_PATH "/sys/test"
#define PACKET_SIZE 32 // raw hid report

// all of these are in main ram, not ccm: spi transfers use dma, and littlefs hands these buffers to the driver
static uint8_t read_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t prog_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t lookahead_buffer[STORAGE_FS_LOOKAHEAD_SIZE];
static uint8_t file_buffer[STORAGE_FS_CACHE_SIZE];
static uint8_t chunk[STORAGE_FLASH_PAGE_SIZE];
static THD_WORKING_AREA(fs_thread_area, STORAGE_FS_STACK_SIZE);

static lfs_t fs;

static volatile storage_fs_state_t state;
static volatile uint16_t           generation, used_kb, write_ms;
static volatile uint32_t           boots;
static volatile int16_t            error;
static volatile storage_fs_step_t  fail_step;
static volatile bool               mounted, thread_started, is_master;
static volatile bool               replicate_due; // a host commit or delete to copy to the other half

// the latest host sync. written by the file thread; storage_sync_get copies it under the lock
static struct {
    storage_sync_t pub;
    bool           active;
    uint32_t       file_base; // bytes counted before the file the host is writing or reading now
} job;

// raw hid mailbox. request_pending: set by the main loop, cleared by the thread once reply is filled in, which sets
// reply_ready for the main loop to send
static uint8_t            request[PACKET_SIZE];
static uint8_t            reply[PACKET_SIZE];
static volatile bool      request_pending, reply_ready;
// the last reply sent. a request repeated with the same first five bytes (source, type, subtype and id: its reply got
// lost) gets this again instead of running twice, which matters for COMMIT and FORMAT
static uint8_t       last_reply[PACKET_SIZE];
static uint8_t       last_head[5], reply_head[5];
static volatile bool have_last_reply;
static binary_semaphore_t wake;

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
int16_t storage_fs_error(void) {
    return error;
}
storage_fs_step_t storage_fs_fail_step(void) {
    return fail_step;
}

// the reply's header: the keyboard as source, the request's type, subtype and id echoed back
static void reply_header(uint8_t *out, const uint8_t *in, uint8_t status) {
    memset(out, 0, PACKET_SIZE);
    out[0] = PRODUCT_ID >> 8;
    out[1] = PRODUCT_ID & 0xFF;
    out[2] = in[2];
    out[3] = in[3];
    out[4] = in[4];
    out[5] = status;
}

// main loop: a _FILES packet from the host. answered straight away if there's no thread to ask or it's still busy
void storage_hid_receive(const uint8_t *data) {
    storage_stats.host_packets++;
    if (have_last_reply && memcmp(data, last_head, sizeof(last_head)) == 0) {
        raw_hid_send(last_reply, PACKET_SIZE);
        return;
    }
    if (!thread_started || request_pending || reply_ready) {
        static uint8_t now[PACKET_SIZE];
        reply_header(now, data, thread_started ? FILES_BUSY : FILES_NO_STORAGE);
        raw_hid_send(now, PACKET_SIZE);
        return;
    }
    memcpy(request, data, PACKET_SIZE);
    __atomic_thread_fence(__ATOMIC_SEQ_CST); // the request is in place before the thread can see the flag
    request_pending = true;
    chBSemSignal(&wake);
}

// main loop, every pass: send the thread's reply once it's ready
void storage_fs_task(void) {
    if (!reply_ready) return;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    raw_hid_send(reply, PACKET_SIZE);
    memcpy(last_reply, reply, PACKET_SIZE);
    memcpy(last_head, reply_head, sizeof(last_head));
    have_last_reply = true;
    reply_ready     = false;
}

// main loop, blocking: one file-protocol request for this firmware's own use (rom_link.c reading a staged image), not
// the host's, through the same mailbox. a host request already waiting goes first, and its reply to the host. its
// reply isn't kept as last_reply, so it can't be mistaken for a host request's. false if there's no thread or it
// didn't answer within timeout_ms
bool storage_fs_local_request(const uint8_t *req, uint8_t *out, uint32_t timeout_ms) {
    const uint32_t since = timer_read32();
    while (request_pending || reply_ready) {
        storage_fs_task();
        if (timer_elapsed32(since) > timeout_ms) return false;
        chThdSleepMicroseconds(50);
    }
    if (!thread_started) return false;
    memcpy(request, req, PACKET_SIZE);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    request_pending = true;
    chBSemSignal(&wake);
    while (!reply_ready) {
        if (timer_elapsed32(since) > timeout_ms) return false; // storage_fs_task sends it on, to no one, when it comes
        chThdSleepMicroseconds(50);
    }
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    memcpy(out, reply, PACKET_SIZE);
    reply_ready = false;
    return true;
}

// the other half (storage_split.c), on qmk's serial slave thread, mid-transaction: takes the request for the file
// thread, or answers at once with the last reply (a repeat), "busy" (taken, or still working) or "no storage". the
// master sends the request again until the real reply comes back
void storage_fs_remote(const uint8_t *data, uint8_t *out) {
    chSysLock();
    if (have_last_reply && memcmp(data, last_head, sizeof(last_head)) == 0) {
        memcpy(out, last_reply, PACKET_SIZE);
    } else if (!thread_started) {
        reply_header(out, data, FILES_NO_STORAGE);
    } else if (request_pending) {
        reply_header(out, data, FILES_BUSY);
    } else {
        memcpy(request, data, PACKET_SIZE);
        request_pending = true;
        reply_header(out, data, FILES_BUSY);
        chBSemSignalI(&wake);
        chSchRescheduleS();
    }
    chSysUnlock();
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
// the file thread sits above the main loop, so whatever it does without waiting holds the main loop out. reads from the
// line cache below don't wait on the bus, and a file lookup can be thousands of them: 11-12 ms without a switch, and a
// 12-13 ms main loop pass, with 5.25.0 (scan telemetry). so after STORAGE_FS_RUN_US since it last slept, it rests
static systime_t rested_at;

static void rested(void) {
    rested_at = chVTGetSystemTimeX();
}

static void rest_if_due(void) {
    if (chTimeDiffX(rested_at, chVTGetSystemTimeX()) < TIME_US2I(STORAGE_FS_RUN_US)) return;
    chThdSleepMicroseconds(STORAGE_FS_REST_US);
    rested();
}

static bool wait_ready(uint16_t timeout_ms) {
    for (uint16_t waited = 0;; waited += STORAGE_POLL_MS) {
        bool busy;
        if (storage_flash_read_busy(&busy) && !busy) return true;
        if (waited >= timeout_ms) return false;
        chThdSleepMilliseconds(STORAGE_POLL_MS);
        rested();
    }
}

// a command fails when the chip is still busy (with STORAGE_EEPROM, maybe a settings erase on the main loop, up to
// STORAGE_ERASE_BLOCK_TIMEOUT_MS) or spi_start does: wait for it to go idle and try again, a few times
#define RETRY(cmd)                                                    \
    for (uint8_t tries = 0; !(cmd); tries++) {                        \
        if (tries >= STORAGE_FS_RETRIES) return LFS_ERR_IO;           \
        wait_ready(STORAGE_ERASE_BLOCK_TIMEOUT_MS);                   \
    }

// a few recent 256-byte lines of the chip, under littlefs's own one-page read cache. littlefs reads its file records in
// small pieces (FS_READ_SIZE), and looking a file up alternates between two places in a block (the record walk and the
// name it compares), which keep evicting each other from its single cache: storing one 13.7 kb file took ~165,800 spi
// reads of ~19 bytes (3.2 mb, scan telemetry 2026-12-18), each a transfer on the bus the main loop shares. a read
// smaller than a line is answered from here, filling the line on a miss; a program or erase drops the lines it touches.
// only littlefs writes its part of the chip (the settings are past it), and only from this thread
#define LINE_SIZE 256
#define LINES 8 // 2 kb
_Static_assert(STORAGE_FLASH_SECTOR_SIZE % LINE_SIZE == 0, "a line must not cross a sector");
typedef struct {
    uint32_t addr; // the line's first byte on the chip
    uint32_t used; // when it was last read, for least recently used
    bool     valid;
} line_t;
static line_t  lines[LINES];
static uint8_t line_data[LINES][LINE_SIZE];
static uint32_t line_clock;

static bool chip_read(uint32_t addr, uint8_t *out, uint16_t len) {
    storage_stats.reads++;
    storage_stats.read_bytes += len;
    return storage_flash_read(addr, out, len);
}

static void lines_drop(uint32_t addr, uint32_t len) {
    for (uint8_t i = 0; i < LINES; i++) {
        if (lines[i].valid && lines[i].addr < addr + len && addr < lines[i].addr + LINE_SIZE) lines[i].valid = false;
    }
}

// a read within one line, from the cache
static int line_read(uint32_t addr, uint8_t *out, uint16_t len) {
    const uint32_t start = addr - addr % LINE_SIZE;
    line_t        *line  = NULL;
    for (uint8_t i = 0; i < LINES && !line; i++) {
        if (lines[i].valid && lines[i].addr == start) line = &lines[i];
    }
    if (line) {
        storage_stats.cache_hits++;
    } else {
        line = &lines[0];
        for (uint8_t i = 0; i < LINES; i++) {
            if (!lines[i].valid) {
                line = &lines[i];
                break;
            }
            if (lines[i].used < line->used) line = &lines[i];
        }
        line->valid = false; // stays so if the read fails
        RETRY(chip_read(start, line_data[line - lines], LINE_SIZE));
        line->addr  = start;
        line->valid = true;
    }
    line->used = ++line_clock;
    memcpy(out, &line_data[line - lines][addr - start], len);
    return LFS_ERR_OK;
}

static int bd_read(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, void *buffer, lfs_size_t size) {
    uint8_t *out = buffer;
    storage_stats.read_calls++;
    rest_if_due();
    if (size < LINE_SIZE) {
        // at most two lines; a line never crosses a block (LINE_SIZE divides the sector)
        while (size) {
            const uint32_t addr = block_addr(block, off);
            const uint16_t room = LINE_SIZE - addr % LINE_SIZE;
            const uint16_t len  = size < room ? size : room;
            const int      err  = line_read(addr, out, len);
            if (err) return err;
            out += len;
            off += len;
            size -= len;
        }
        return LFS_ERR_OK;
    }
    while (size) {
        // spi_receive takes a 16-bit length
        const uint16_t len = size > STORAGE_FLASH_SECTOR_SIZE ? STORAGE_FLASH_SECTOR_SIZE : size;
        RETRY(chip_read(block_addr(block, off), out, len));
        out += len;
        off += len;
        size -= len;
    }
    return LFS_ERR_OK;
}

// one page at a time, with a rest after each: this is what spreads a write out so the main loop barely notices
static int bd_prog(const struct lfs_config *c, lfs_block_t block, lfs_off_t off, const void *buffer, lfs_size_t size) {
    const uint8_t *in = buffer;
    lines_drop(block_addr(block, off), size); // before, so a program that fails partway leaves no stale line
    while (size) {
        const uint32_t addr     = block_addr(block, off);
        const uint16_t to_page  = STORAGE_FLASH_PAGE_SIZE - (addr % STORAGE_FLASH_PAGE_SIZE);
        const uint16_t len      = size < to_page ? size : to_page;
        RETRY(storage_flash_program(addr, in, len));
        storage_stats.pages++;
        // the chip may stay busy past this program with a settings erase from the main loop, so allow for that
        if (!wait_ready(STORAGE_BUSY_TIMEOUT_MS)) return LFS_ERR_IO;
        if (STORAGE_FS_PAGE_GAP_MS) {
            chThdSleepMilliseconds(STORAGE_FS_PAGE_GAP_MS);
            rested();
        }
        in += len;
        off += len;
        size -= len;
    }
    return LFS_ERR_OK;
}

static int bd_erase(const struct lfs_config *c, lfs_block_t block) {
    lines_drop(block_addr(block, 0), STORAGE_FLASH_SECTOR_SIZE);
    RETRY(storage_flash_erase_sector(block_addr(block, 0)));
    storage_stats.erases++;
    return wait_ready(STORAGE_BUSY_TIMEOUT_MS) ? LFS_ERR_OK : LFS_ERR_IO;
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

// littlefs writes "littlefs" at offset 8 of whichever of blocks 0 and 1 holds the newer superblock
static bool has_superblock(void) {
    static const char magic[] = "littlefs";
    for (lfs_block_t block = 0; block < 2; block++) {
        if (bd_read(&fs_config, block, 8, chunk, sizeof(magic) - 1) == LFS_ERR_OK && memcmp(chunk, magic, sizeof(magic) - 1) == 0) return true;
    }
    return false;
}

static int format_and_mount(void) {
    int err = lfs_format(&fs, &fs_config);
    if (!err) err = lfs_mount(&fs, &fs_config);
    return err;
}

// a chip with no littlefs on it at all (first use) is formatted. one that has littlefs but won't mount is left alone:
// formatting it would throw the host's files away over what might be a passing read error. it's reported, and only
// an explicit FORMAT from the host wipes it
static bool mount(void) {
    int err = LFS_ERR_OK;
    memset(lines, 0, sizeof(lines));
    for (uint8_t tries = 0; tries < STORAGE_FS_MOUNT_TRIES; tries++) {
        err = lfs_mount(&fs, &fs_config);
        if (!err) break;
        chThdSleepMilliseconds(STORAGE_POLL_MS);
    }
    if (err && !has_superblock()) err = format_and_mount();
    if (err) return fail(STORAGE_FS_STEP_MOUNT, err);
    err = lfs_mkdir(&fs, "/sys");
    if (err && err != LFS_ERR_EXIST) return fail(STORAGE_FS_STEP_MOUNT, err);
    mounted = true;
    storage_files_mounted(&fs);
    return true;
}

static bool     count_boot(void);
static void     sync_finish(storage_sync_result_t result);
static void     sync_account(const uint8_t *req, const uint8_t *rep);
static uint32_t get32(const uint8_t *p);

// INFO and FORMAT are about the whole file system, so they're answered here; the rest go to storage_files.c
static void handle_request(void) {
    reply_header(reply, request, FILES_OK);
    switch (request[3]) {
        case FILES_INFO: {
            reply[6] = STORAGE_FILES_PROTOCOL;
            reply[7] = state;
            const uint32_t b = boots;
            reply[8]         = b >> 24;
            reply[9]         = b >> 16;
            reply[10]        = b >> 8;
            reply[11]        = b;
            reply[12]        = used_kb >> 8;
            reply[13]        = used_kb;
            const uint16_t total = STORAGE_FS_BLOCKS * (STORAGE_FLASH_SECTOR_SIZE / 1024);
            reply[14]            = total >> 8;
            reply[15]            = total & 0xFF;
            reply[16]            = STORAGE_FILES_VERSIONS;
            reply[17]            = STORAGE_FILES_NAME_MAX;
            reply[18]            = fail_step;
            reply[19]            = (uint16_t)error >> 8;
            reply[20]            = (uint16_t)error;
            reply[21]            = is_master ? storage_replica_state() : STORAGE_REPLICA_UNKNOWN;
            storage_replica_failure(&reply[22], &reply[23]);
            break;
        }
        case FILES_SYNC_BEGIN: {
            const uint32_t push = get32(&request[6]), pull = get32(&request[10]);
            chSysLock();
            job.pub.id     = job.pub.id == 255 ? 1 : job.pub.id + 1;
            job.pub.result = STORAGE_SYNC_RUNNING;
            job.pub.total  = push + pull; // the copy to the other half runs afterwards, in the background
            job.pub.done   = 0;
            chSysUnlock();
            job.active    = true;
            job.file_base = 0;
            break;
        }
        case FILES_SYNC_END:
            // a sync is done once the half with usb has the files; the copy to the other half follows on its own
            if (job.active) sync_finish(request[6] != 0 ? STORAGE_SYNC_FAILED : STORAGE_SYNC_OK);
            break;
        case FILES_FORMAT: {
            const uint32_t magic = ((uint32_t)request[6] << 24) | ((uint32_t)request[7] << 16) | ((uint32_t)request[8] << 8) | request[9];
            if (magic != FILES_FORMAT_MAGIC) {
                reply[5] = FILES_BAD_REQUEST;
                break;
            }
            storage_files_reset();
            if (mounted) lfs_unmount(&fs);
            mounted       = false;
            const int err = lfs_format(&fs, &fs_config);
            if (err) {
                fail(STORAGE_FS_STEP_MOUNT, err);
                reply[5] = FILES_IO_ERROR;
                break;
            }
            error     = 0;
            fail_step = STORAGE_FS_STEP_NONE;
            if (!mount() || !count_boot()) {
                reply[5] = FILES_IO_ERROR;
                break;
            }
            const lfs_ssize_t blocks = lfs_fs_size(&fs);
            if (blocks >= 0) used_kb = blocks * (STORAGE_FLASH_SECTOR_SIZE / 1024);
            set_state(STORAGE_FS_READY);
            break;
        }
        default:
            storage_files_handle(&fs, mounted, request, reply);
            if (is_master) sync_account(request, reply);
            // the host changed a file here: copy it to the other half once the host has gone quiet
            if (is_master && reply[5] == FILES_OK && (request[3] == FILES_COMMIT || request[3] == FILES_DELETE)) {
                replicate_due = true;
                if (request[3] == FILES_DELETE) {
                    char name[23] = {0};
                    memcpy(name, &request[10], 22);
                    storage_replicate_forget(name);
                }
            }
            break;
    }
}

static systime_t last_request; // when the file thread last answered one, for STORAGE_SPLIT_SETTLE_MS

static void answer_pending(void) {
    if (!request_pending) return;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    handle_request();
    last_request = chVTGetSystemTimeX();
    if (!is_master) {
        // the other half's reply goes back over the split link, not usb: storage_fs_remote hands it out from here
        chSysLock();
        memcpy(last_reply, reply, PACKET_SIZE);
        memcpy(last_head, request, sizeof(last_head));
        have_last_reply = true;
        request_pending = false;
        chSysUnlock();
        return;
    }
    memcpy(reply_head, request, sizeof(reply_head));
    __atomic_thread_fence(__ATOMIC_SEQ_CST); // the reply is complete before the main loop can see the flag
    request_pending = false;
    reply_ready     = true;
}

void storage_sync_get(storage_sync_t *out) {
    chSysLock();
    *out = job.pub;
    chSysUnlock();
}

static void sync_finish(storage_sync_result_t result) {
    chSysLock();
    job.pub.result = result;
    if (result == STORAGE_SYNC_OK) job.pub.done = job.pub.total;
    chSysUnlock();
    job.active = false;
}

static void sync_progress(uint32_t done) {
    if (!job.active || done <= job.pub.done) return;
    chSysLock();
    job.pub.done = MIN(done, job.pub.total);
    chSysUnlock();
}

static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

// a host request that moved file bytes: how far through the sync that leaves it
static void sync_account(const uint8_t *req, const uint8_t *rep) {
    if (!job.active || rep[5] != FILES_OK) return;
    switch (req[3]) {
        case FILES_BEGIN:
            job.file_base = job.pub.done;
            break;
        case FILES_DATA: // bytes 6-8 of the reply: how much of this file has arrived
            sync_progress(job.file_base + (((uint32_t)rep[6] << 16) | ((uint32_t)rep[7] << 8) | rep[8]));
            break;
        case FILES_READ: { // the host reads each file from offset 0 up
            const uint32_t offset = ((uint32_t)rep[6] << 16) | ((uint32_t)rep[7] << 8) | rep[8];
            if (offset == 0) job.file_base = job.pub.done;
            sync_progress(job.file_base + offset + rep[9]);
            break;
        }
    }
}

// storage_replicate.c, between packets: a host request that came in meanwhile doesn't wait for the whole copy
void storage_fs_yield(void) {
    answer_pending();
}

void storage_fs_changed(void) {
    generation++;
}

// master: copies to or from the other half after a host change, every STORAGE_SPLIT_CHECK_MS, and sooner after a
// failure (the other half may still have been booting). never while the host is busy: a copy into this half would end a
// host write that's still arriving
static void replicate_when_due(void) {
    static systime_t last_run;
    static bool      ran;
    if (!is_master || !mounted || state == STORAGE_FS_FAILED) return;
    const uint32_t since_run = TIME_I2MS(chVTTimeElapsedSinceX(last_run));
    const uint32_t wait      = storage_replica_state() == STORAGE_REPLICA_FAILED ? STORAGE_SPLIT_RETRY_MS : STORAGE_SPLIT_CHECK_MS;
    const bool     settled   = TIME_I2MS(chVTTimeElapsedSinceX(last_request)) >= STORAGE_SPLIT_SETTLE_MS;
    if (!settled || !(replicate_due || !ran || since_run >= wait)) return;
    ran           = true;
    replicate_due = false;
    last_run      = chVTGetSystemTimeX();
    storage_replicate(&fs, (uint16_t)boots); // the boot count tells this boot's requests from the last boot's
    last_run = chVTGetSystemTimeX();
}

// a sync whose host went quiet before SYNC_END failed
static void sync_timeouts(void) {
    if (job.active && TIME_I2MS(chVTTimeElapsedSinceX(last_request)) >= STORAGE_SYNC_TIMEOUT_MS) sync_finish(STORAGE_SYNC_FAILED);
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

    const lfs_ssize_t blocks = lfs_fs_size(&fs);
    if (blocks >= 0) used_kb = blocks * (STORAGE_FLASH_SECTOR_SIZE / 1024);
    generation++;
    return true;
}

// the thread never exits: even when the file system won't mount, it keeps answering requests, so the host can see
// why (INFO) and wipe it (FORMAT)
static THD_FUNCTION(fs_thread, arg) {
    chRegSetThreadName("storage");
    set_state(STORAGE_FS_MOUNTING);
    if (mount() && count_boot()) {
        set_state(STORAGE_FS_TESTING);
        if (test_file()) set_state(STORAGE_FS_READY);
    }

    while (true) {
        chBSemWaitTimeout(&wake, TIME_MS2I(STORAGE_FS_IDLE_MS));
        rested();
        answer_pending();
        if (mounted) storage_files_idle(&fs);
        replicate_when_due();
        sync_timeouts();
    }
}

void storage_fs_start(void) {
    if (thread_started) return;
    is_master    = is_keyboard_master(); // fixed from boot; read here on the main loop for the thread
    last_request = chVTGetSystemTimeX();
    chBSemObjectInit(&wake, true);
    // above the main loop (NORMALPRIO), so it runs when it wakes; see the top of this file
    cpu_stats_watch(chThdCreateStatic(fs_thread_area, sizeof(fs_thread_area), NORMALPRIO + 1, fs_thread, NULL));
    thread_started = true;
}
