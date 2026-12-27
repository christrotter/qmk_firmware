// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the half with usb's side of the fast loader (rom_loader/protocol.h; build-and-flash.md, "The fast loader"). there's no
// qmk in it: claude-tools/loader-test runs it on a computer against the real loader on a pretend chip

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    ROM_FAST_OK,
    ROM_FAST_NO_HELLO,     // the loader never answered
    ROM_FAST_OTHER_LOADER, // it's another version of it. stats' value is what it said
    ROM_FAST_LOST,         // it stopped answering, at the slow rate too
    ROM_FAST_ERASE,        // the rest: it answers, but its flash doesn't do it. stats has its status and value
    ROM_FAST_WRITE,
    ROM_FAST_READ_BACK,
    ROM_FAST_CRC, // all of it was written, but it isn't the image
} rom_fast_result_t;

typedef enum { ROM_FAST_HELLO, ROM_FAST_BAUD, ROM_FAST_ERASING, ROM_FAST_WRITING, ROM_FAST_CHECKING, ROM_FAST_VECTORS, ROM_FAST_RESTARTING, ROM_FAST_DONE } rom_fast_phase_t;

// what happened, as it does, for the log
typedef enum {
    ROM_FAST_EVENT_RETRY,  // command, status (LOADER_*, or ROM_FAST_SILENT), argument; ms waited for it
    ROM_FAST_EVENT_BAUD,   // argument: the rate from here on; status 0 if it was meant to, else it fell back
    ROM_FAST_EVENT_SECTOR, // argument: the sector; ms it took to erase
    ROM_FAST_EVENT_NO_RESET, // it was told to reset and didn't answer. it may have done it
} rom_fast_event_kind_t;
#define ROM_FAST_SILENT 0xFF // for a status: no answer
#define ROM_FAST_JUNK 0xFE   // bytes came, but no whole answer

typedef struct {
    uint8_t  kind, command, status;
    uint32_t argument;
    uint16_t ms;
} rom_fast_event_t;

typedef struct {
    uint8_t  phase;       // the last one that was begun
    uint8_t  status;      // the loader's last word that wasn't ok
    uint32_t value;       // and what it said with it
    uint8_t  flags;       // LOADER_ON_CRYSTAL, _FAST, _FAULTED
    uint8_t  sectors;     // erased
    bool     has_erased;  // from here on the other half has no firmware
    bool     fell_back;   // to the slow rate
    uint32_t baud;        // the rate at the end
    uint16_t retries;     // requests sent again
    uint16_t silent;      // of those, how many got no answer at all
    uint16_t uart_errors; // as the loader counts them: bytes that came damaged
    uint16_t bad_frames;  // and requests
    uint16_t hello_ms, erase_ms, write_ms, check_ms;
    uint16_t slowest_ms;  // the longest a block took, there and back
    uint32_t done;        // bytes written
} rom_fast_stats_t;

// the serial line and the rest of the world
typedef struct {
    bool (*send)(const uint8_t *p, uint16_t n); // may return before it's all out
    int (*receive)(uint32_t ms);                // a byte, or -1
    void (*set_baud)(uint32_t baud);            // drops what's waiting to be read
    uint32_t (*now)(void);                      // ms
    void (*progress)(rom_fast_phase_t phase, uint32_t done, uint32_t total); // often, also while it waits
    void (*event)(const rom_fast_event_t *event);
    uint32_t fast_baud; // or 0 to stay at the slow rate
} rom_fast_io_t;

// whether a loader is there already, from a flash that failed. the line is at LOADER_BAUD_SLOW, and stays there
bool rom_fast_is_there(const rom_fast_io_t *io);

// with a loader there: erases, writes image to LOADER_FLASH_START, checks all of it, and starts it. the first block has
// the vector table and goes last, once the rest is right, so a half with half an image never tries to run it
rom_fast_result_t rom_fast_flash(const rom_fast_io_t *io, const uint8_t *image, uint32_t length, rom_fast_stats_t *stats);
