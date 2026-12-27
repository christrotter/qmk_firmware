// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include <string.h>
#include "rom_fast.h"
#include "rom_loader/protocol.h"

#define TRIES 5
#define HELLO_WORK_MS 30
#define TEST_BLOCKS 8 // as long as real ones, before anything is erased: ~0.1 s
#define WRITE_WORK_MS 80   // 256 words, 16 us each and 100 us at most, and reading them back
#define CHECK_WORK_MS 2000 // 448 KB, at the chip's own clock too
#define ERASE_WORK_MS 9000 // longer than the loader itself waits for it
#define SLICE_MS 50        // a long wait goes in pieces, for the display
#define QUIET_MS 25        // longer than the loader's LOADER_GAP_MS, so that it has given up on a damaged request

typedef struct {
    uint8_t  status, flags;
    uint32_t value;
    uint16_t ms;
} reply_t;

static const rom_fast_io_t *io;
static rom_fast_stats_t    *stats;
static uint32_t             baud, total;
static uint8_t              number;
static uint8_t              frame[LOADER_REQUEST_HEAD + LOADER_DATA_MAX + 4];

static uint32_t crc_of(uint32_t crc, const uint8_t *p, uint32_t n) {
    static const uint32_t table[16] = {0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
    while (n--) {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 15];
        crc = (crc >> 4) ^ table[crc & 15];
    }
    return crc;
}

static void put32(uint8_t *p, uint32_t v) {
    for (uint8_t i = 0; i < 4; i++) p[i] = v >> 8 * i;
}

static uint16_t get16(const uint8_t *p) {
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p) {
    return get16(p) | (uint32_t)get16(p + 2) << 16;
}

static uint16_t clip(uint32_t v) {
    return v > UINT16_MAX ? UINT16_MAX : v;
}

static void show(void) {
    io->progress(stats->phase, stats->done, total);
}

static void tell(uint8_t kind, uint8_t command, uint8_t status, uint32_t argument, uint32_t ms) {
    io->event(&(rom_fast_event_t){.kind = kind, .command = command, .status = status, .argument = argument, .ms = clip(ms)});
}

static void change_baud(uint32_t to) {
    baud = to;
    io->set_baud(to);
}

// until nothing has come for this long
static void quiet(uint32_t ms) {
    const uint32_t since = io->now();
    while (io->receive(ms) >= 0 && io->now() - since < 10 * ms) {
    }
}

// the reply to this request: its status, ROM_FAST_SILENT or ROM_FAST_JUNK
static uint8_t listen(uint8_t command, uint32_t wait, reply_t *reply) {
    const uint32_t since = io->now();
    uint8_t        in[LOADER_REPLY_SIZE], at = 0;
    bool           heard = false;
    while (io->now() - since < wait) {
        const uint32_t left = wait - (io->now() - since);
        const int      c    = io->receive(left < SLICE_MS ? left : SLICE_MS);
        if (c < 0) {
            show();
            continue;
        }
        heard    = true;
        in[at++] = c;
        // its two letters, wherever they come
        if (at == 1 && in[0] != 'R') at = 0;
        if (at == 2 && in[1] != 'A') at = in[1] == 'R' ? 1 : 0;
        if (at < sizeof(in)) continue;
        at = 0;
        if (get32(&in[16]) != ~crc_of(0xFFFFFFFF, &in[2], 14)) return ROM_FAST_JUNK;
        // it can't tell the command or the number of a request that came damaged
        if (in[4] != LOADER_BAD_FRAME && (in[2] != command || in[3] != number)) continue;
        *reply             = (reply_t){.status = in[4], .flags = in[5], .value = get32(&in[10]), .ms = get16(&in[14])};
        stats->flags       = reply->flags;
        stats->uart_errors = get16(&in[6]);
        stats->bad_frames  = get16(&in[8]);
        return reply->status;
    }
    return heard ? ROM_FAST_JUNK : ROM_FAST_SILENT;
}

// sends a request until it's answered. work: how long it takes at most, in ms
static uint8_t ask_here(uint8_t command, uint32_t argument, const uint8_t *data, uint16_t length, uint32_t work, uint8_t tries, reply_t *reply) {
    frame[0] = 'A';
    frame[1] = 'R';
    frame[2] = command;
    frame[3] = ++number;
    put32(&frame[4], argument);
    frame[8] = length;
    frame[9] = length >> 8;
    if (length) memcpy(&frame[LOADER_REQUEST_HEAD], data, length);
    const uint16_t size = LOADER_REQUEST_HEAD + length;
    put32(&frame[size], ~crc_of(0xFFFFFFFF, &frame[2], size - 2));
    // both ways, a start bit, 8 bits, parity and a stop bit for each
    const uint32_t wire = (size + 4u + LOADER_REPLY_SIZE) * 11000u / baud + 2;

    uint8_t status = ROM_FAST_SILENT;
    for (uint8_t i = 0; i < tries; i++) {
        const uint32_t since = io->now();
        if (io->send(frame, size + 4)) {
            status = listen(command, wire + work, reply);
            if (status != LOADER_BAD_FRAME && status < ROM_FAST_JUNK) return status;
        }
        if (stats->retries < UINT16_MAX) stats->retries++;
        if (status == ROM_FAST_SILENT && stats->silent < UINT16_MAX) stats->silent++;
        tell(ROM_FAST_EVENT_RETRY, command, status, argument, io->now() - since);
        quiet(QUIET_MS);
    }
    return ROM_FAST_SILENT;
}

static bool hello(uint8_t tries, reply_t *reply) {
    return ask_here(LOADER_HELLO, 0, NULL, 0, HELLO_WORK_MS, tries, reply) == LOADER_OK;
}

// to where the loader goes by itself when it hears nothing that's right
static bool fall_back(void) {
    const uint32_t since = io->now();
    while (io->now() - since < LOADER_REVERT_MS + 300) {
        io->receive(SLICE_MS);
        show();
    }
    change_baud(LOADER_BAUD_SLOW);
    stats->fell_back = true;
    tell(ROM_FAST_EVENT_BAUD, LOADER_BAUD, 1, baud, io->now() - since);
    reply_t reply;
    return hello(TRIES, &reply);
}

static uint8_t ask(uint8_t command, uint32_t argument, const uint8_t *data, uint16_t length, uint32_t work, reply_t *reply) {
    const uint8_t tries  = work >= ERASE_WORK_MS ? 2 : TRIES;
    uint8_t       status = ask_here(command, argument, data, length, work, tries, reply);
    if (status == ROM_FAST_SILENT && baud != LOADER_BAUD_SLOW && fall_back()) {
        status = ask_here(command, argument, data, length, work, tries, reply);
    }
    if (status != LOADER_OK) {
        stats->status = status;
        stats->value  = status == ROM_FAST_SILENT ? 0 : reply->value;
    }
    return status;
}

// whether blocks come over at this rate, now that a bad line costs nothing. one of them may need a second try
static bool line_is_good(void) {
    static uint8_t block[LOADER_DATA_MAX];
    const uint16_t before = stats->retries;
    for (uint8_t i = 0; i < TEST_BLOCKS; i++) {
        // every byte value, and long runs of each level too
        for (uint16_t at = 0; at < sizeof(block); at++) block[at] = at < 256 ? 0x00 : at < 512 ? 0xFF : at < 768 ? 0x55 : at * 7 + i;
        reply_t reply;
        if (ask_here(LOADER_TEST, i, block, sizeof(block), HELLO_WORK_MS, 2, &reply) != LOADER_OK) return false;
    }
    return stats->retries - before <= 1;
}

static void speed_up(void) {
    if (!io->fast_baud || io->fast_baud == LOADER_BAUD_SLOW) return;
    for (uint8_t i = 0; i < 2; i++) {
        reply_t        reply;
        const uint32_t since  = io->now();
        const uint8_t  status = ask_here(LOADER_BAUD, io->fast_baud, NULL, 0, HELLO_WORK_MS, 1, &reply);
        if (status == LOADER_OK) {
            change_baud(io->fast_baud);
            quiet(2);
            if (hello(3, &reply) && line_is_good()) {
                stats->fell_back = false;
                tell(ROM_FAST_EVENT_BAUD, LOADER_BAUD, 0, baud, io->now() - since);
                return;
            }
        } else if (status != ROM_FAST_SILENT) {
            return; // it won't: it's fine as it is
        }
        // without an answer it may have changed or not. it's back at the slow rate either way, after a while. if that
        // didn't help, the next request finds out
        fall_back();
    }
}

static uint8_t write_block(const uint8_t *image, uint32_t length, uint32_t at) {
    static uint8_t block[LOADER_DATA_MAX];
    const uint32_t n      = length - at < sizeof(block) ? length - at : sizeof(block);
    const uint16_t padded = (n + 3) & ~3u; // whole words; the rest of the last one stays as it's erased
    memcpy(block, image + at, n);
    memset(block + n, 0xFF, padded - n);
    reply_t        reply;
    const uint32_t since  = io->now();
    const uint8_t  status = ask(LOADER_WRITE, LOADER_FLASH_START + at, block, padded, WRITE_WORK_MS, &reply);
    const uint16_t ms     = clip(io->now() - since);
    if (ms > stats->slowest_ms) stats->slowest_ms = ms;
    if (status == LOADER_OK) stats->done += n;
    show();
    return status;
}

static rom_fast_result_t check(const uint8_t *image, uint32_t from, uint32_t length) {
    uint8_t size[4];
    reply_t reply;
    put32(size, length);
    const uint8_t status = ask(LOADER_CRC, LOADER_FLASH_START + from, size, sizeof(size), CHECK_WORK_MS, &reply);
    if (status != LOADER_OK) return status == ROM_FAST_SILENT ? ROM_FAST_LOST : ROM_FAST_CRC;
    stats->value = reply.value;
    return reply.value == ~crc_of(0xFFFFFFFF, image + from, length) ? ROM_FAST_OK : ROM_FAST_CRC;
}

static rom_fast_result_t failed(uint8_t status, rom_fast_result_t what) {
    if (status == ROM_FAST_SILENT) return ROM_FAST_LOST;
    return status == LOADER_READ_BACK ? ROM_FAST_READ_BACK : what;
}

static void begin(const rom_fast_io_t *with, rom_fast_stats_t *into) {
    io     = with;
    stats  = into;
    *stats = (rom_fast_stats_t){.baud = LOADER_BAUD_SLOW};
    baud   = LOADER_BAUD_SLOW;
    total  = 0;
}

bool rom_fast_is_there(const rom_fast_io_t *with) {
    rom_fast_stats_t unused;
    reply_t          reply;
    begin(with, &unused);
    // the first can meet the end of something else on the line
    return hello(2, &reply);
}

static rom_fast_result_t flash(const uint8_t *image, uint32_t length) {
    reply_t        reply;
    const uint32_t start = io->now();
    if (!hello(TRIES, &reply)) return ROM_FAST_NO_HELLO;
    if ((reply.value & 0xFFFF) != LOADER_VERSION) {
        stats->value = reply.value;
        return ROM_FAST_OTHER_LOADER;
    }
    stats->phase = ROM_FAST_BAUD;
    speed_up();
    const uint32_t ready = io->now();
    stats->hello_ms      = clip(ready - start);

    stats->phase         = ROM_FAST_ERASING;
    const uint32_t end   = LOADER_FLASH_START + length - 1;
    const uint8_t  last  = end < 0x08020000u ? 4 : 5 + (end - 0x08020000u) / 0x20000u;
    for (uint8_t sector = LOADER_FIRST_SECTOR; sector <= last; sector++) {
        stats->has_erased    = true;
        const uint8_t status = ask(LOADER_ERASE, sector, NULL, 0, ERASE_WORK_MS, &reply);
        if (status != LOADER_OK) return failed(status, ROM_FAST_ERASE);
        stats->sectors++;
        tell(ROM_FAST_EVENT_SECTOR, LOADER_ERASE, 0, sector, reply.ms);
        show();
    }
    const uint32_t erased = io->now();
    stats->erase_ms       = clip(erased - ready);

    stats->phase = ROM_FAST_WRITING;
    for (uint32_t at = LOADER_DATA_MAX; at < length; at += LOADER_DATA_MAX) {
        const uint8_t status = write_block(image, length, at);
        if (status != LOADER_OK) return failed(status, ROM_FAST_WRITE);
    }
    const uint32_t written = io->now();
    stats->write_ms        = clip(written - erased);

    stats->phase = ROM_FAST_CHECKING;
    if (length > LOADER_DATA_MAX) {
        const rom_fast_result_t rest = check(image, LOADER_DATA_MAX, length - LOADER_DATA_MAX);
        if (rest != ROM_FAST_OK) return rest;
    }
    stats->check_ms = clip(io->now() - written);

    // from here on it starts by itself. this block is read back like the others
    stats->phase         = ROM_FAST_VECTORS;
    const uint8_t status = write_block(image, length, 0);
    if (status != LOADER_OK) return failed(status, ROM_FAST_WRITE);

    stats->phase = ROM_FAST_RESTARTING;
    show();
    if (ask_here(LOADER_RESET, LOADER_RESET_KEY, NULL, 0, HELLO_WORK_MS, 2, &reply) != LOADER_OK) {
        tell(ROM_FAST_EVENT_NO_RESET, LOADER_RESET, ROM_FAST_SILENT, 0, 0);
    }
    stats->phase = ROM_FAST_DONE;
    return ROM_FAST_OK;
}

rom_fast_result_t rom_fast_flash(const rom_fast_io_t *with, const uint8_t *image, uint32_t length, rom_fast_stats_t *into) {
    begin(with, into);
    total                          = length;
    const rom_fast_result_t result = flash(image, length);
    stats->baud                    = baud;
    return result;
}
