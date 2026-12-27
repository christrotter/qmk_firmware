// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what rom_fast.c (the half with usb) and loader.c (in the other half's ram) say to each other over the split pins, 8e1.
// build-and-flash.md, "The fast loader"
//
// request: 'A' 'R', command, number, argument (4), data length (2), the data, crc (4)
// reply:   'R' 'A', command, number, status, flags, uart errors (2), bad frames (2), value (4), ms (2), crc (4)
// all little-endian. a crc is zlib's crc-32 of everything between the two letters and itself. a request with the same
// number is the same one again, as its reply got lost: each does no harm when it's done twice
//
// the loader starts at LOADER_BAUD_SLOW. LOADER_BAUD takes it to another rate, and LOADER_REVERT_MS without a good
// request there brings it back, so the two always meet again at the slow one

#pragma once

#include <stdint.h>

#define LOADER_VERSION 1
#define LOADER_BAUD_SLOW 115200
#define LOADER_REVERT_MS 1000
#define LOADER_DATA_MAX 1024
#define LOADER_REQUEST_HEAD 10 // up to the data
#define LOADER_REPLY_SIZE 20
#define LOADER_GAP_MS 20       // a request that stops for this long was cut off

// where a build goes: never below it, as that's tinyuf2
#define LOADER_FLASH_START 0x08010000u
#define LOADER_FLASH_END 0x08080000u
#define LOADER_FIRST_SECTOR 4
#define LOADER_LAST_SECTOR 7

enum {
    LOADER_HELLO = 1, // value: LOADER_VERSION, and the chip's id from bit 16
    LOADER_BAUD,      // argument: the rate. it answers at the old one, then changes
    LOADER_ERASE,     // argument: the sector. ms: how long it took, 0 if it was empty
    LOADER_WRITE,     // argument: the address. ms: programming it and reading it back
    LOADER_CRC,       // argument: the address, data: the length (4). value: the crc
    LOADER_RESET,     // argument: LOADER_RESET_KEY
    LOADER_TEST,      // any data, which only has to come over whole
};
#define LOADER_RESET_KEY 0x54455352u

enum {
    LOADER_OK = 0,
    LOADER_BAD_FRAME, // it came over damaged: again
    LOADER_BAD_REQUEST,
    LOADER_LOCKED,        // the flash doesn't unlock
    LOADER_ERASE_FAILED,  // value: the flash's status register
    LOADER_NOT_EMPTY,     // value: the first address that isn't, after an erase or before a write
    LOADER_WRITE_FAILED,  // value: the flash's status register
    LOADER_READ_BACK,     // value: the first address that reads back differently
};

#define LOADER_ON_CRYSTAL 0x01 // flags: its clock is the crystal's. otherwise it's the chip's own, which is less exact
#define LOADER_FAST 0x02       // it isn't at LOADER_BAUD_SLOW
#define LOADER_FAULTED 0x04    // it crashed and started again since it was put there
