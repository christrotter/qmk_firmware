// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the host's files in /host, and the raw hid file protocol that reads and writes them (phase 3 of keyboard-files.md,
// "Raw HID file protocol"). everything here runs on the file thread; storage_fs.c hands it each request packet and
// sends the reply it builds from the main loop
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "littlefs/lfs.h"

#define STORAGE_FILES_PROTOCOL 1
#define STORAGE_FILES_NAME_MAX 21 // characters; the name field is 22 bytes, NUL-padded
#define STORAGE_FILES_VERSIONS 5  // older versions kept per file, as name~1 (newest) to name~5
// files named with this are this half's own, never copied to the other half: the firmware image the host stages for
// flashing the other half over the split link (rom_link.c), ~180 KB that would take minutes to copy and isn't wanted there
#define STORAGE_FILES_LOCAL_PREFIX "fw-"

// request subtype, byte 3. INFO and FORMAT are about the whole file system, so storage_fs.c answers them
enum {
    FILES_INFO   = 0x01,
    FILES_LIST   = 0x02,
    FILES_META   = 0x03,
    FILES_BEGIN  = 0x04,
    FILES_DATA   = 0x05,
    FILES_COMMIT = 0x06,
    FILES_ABORT  = 0x07,
    FILES_READ   = 0x08,
    FILES_DELETE = 0x09,
    FILES_FORMAT = 0x0A,
    FILES_SYNC_BEGIN = 0x0B, // a host sync starts: 6-9 bytes it will push, 10-13 bytes it will pull (for the fins)
    FILES_SYNC_END   = 0x0C, // it's over: 6 is 0 if it worked
    FILES_DIGEST     = 0x0D, // one checksum for every file this half shares with the other, and how many there are
};
#define FILES_FORMAT_MAGIC 0x57495045 // "WIPE", bytes 6-9 of FORMAT, so it can't be sent by accident
#define FILES_DATA_MAX 22             // bytes of file data per DATA or READ packet

// reply status, byte 5
enum {
    FILES_OK,
    FILES_NOT_FOUND,
    FILES_BUSY,        // the previous request hasn't been answered yet (sent by the main loop)
    FILES_BAD_REQUEST, // unknown subtype, bad name, version or length
    FILES_IO_ERROR,
    FILES_NO_STORAGE,  // no chip, or the file system isn't mounted
    FILES_BAD_CRC,     // commit: the checksum didn't match what arrived, or what was read back from flash
    FILES_BAD_SIZE,    // commit: the size didn't match what arrived
    FILES_OUT_OF_ORDER, // data or commit without a write open, or at the wrong offset; bytes 6-8 say where to resume
    FILES_NO_SPACE,
};

void storage_files_mounted(lfs_t *fs);                                     // after each mount: repair, then ready
void storage_files_handle(lfs_t *fs, bool mounted, const uint8_t *request, uint8_t *reply); // one 32-byte packet
void storage_files_idle(lfs_t *fs);                                        // drops a write or read left open too long
void storage_files_reset(void);                                            // forget open files (before a format)
// file thread: a host file was committed or deleted (name), or the file system was just mounted (NULL: any may have
// changed). weak; the keymap reads its layer files again from it
void storage_file_changed_user(lfs_t *fs, const char *name);
// file thread, each time the thread wakes (storage_files_idle). weak; the keymap writes the marker for a reset from it
void storage_files_idle_user(lfs_t *fs);

// the firmware's own host files (layers-on-keyboard.md: the template's layers and their names, compiled into
// the image). file thread only
#define STORAGE_FILES_FIRMWARE_WRITER "firmware" // the writer a META reply gives them: 8 characters, no NUL
// writes name as a host commit would, with the same checks and versions; false if it failed (the old version stays)
bool storage_files_put(lfs_t *fs, const char *name, const void *data, uint32_t len);
// the current version's crc-32, as META reports it; false if there's no such file
bool storage_files_crc(lfs_t *fs, const char *name, uint32_t *crc);
// the path of the version of name, the newest or an older one, whose crc-32 is *crc (any with crc NULL); false if there's none
#define STORAGE_FILES_PATH_MAX 32 // "/host/" + 21 + "~5" + NUL
bool storage_files_find(lfs_t *fs, const char *name, const uint32_t *crc, char path[STORAGE_FILES_PATH_MAX]);
