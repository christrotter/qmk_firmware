// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// both halves keep the host's files, so whichever half is plugged into a mac has them. the half with usb compares its
// files with the other half's and copies each one that differs, in whichever direction is newer (the host's mtime,
// which is the same clock on both). newer rather than "from the half with usb": if the halves were swapped before a
// copy finished, the half now plugged in can hold the older file.
//
// both chips speak the file protocol (storage_files.h): this half's through storage_files_handle, the other's over the
// split rpc (storage_split.c). a copy is READ from one and BEGIN / DATA / COMMIT to the other, so it gets the same
// checks, versions and power-cut safety as a write from the host.
//
// first each half gives one checksum for all its files (DIGEST), which it keeps until one changes. only when those differ
// are the files listed and compared one by one, which is thousands of flash reads on both halves
//
// runs on the file thread; host requests that arrive meanwhile are answered between packets (storage_fs_yield)

#include <string.h>
#include "quantum.h"
#include "storage_replicate.h"
#include "storage_files.h"
#include "storage_split.h"
#include "storage_fs.h"

#define PACKET 32
#define NAME_OFFSET 10
#define NAME_FIELD 22
#define MAX_FILES 72  // host files compared per run: a file per layer, app layers too
#define MAX_FORGET 16 // deletions remembered until the other half has them too (ram only)

static storage_replica_t state;
static uint8_t           next_id;
static uint16_t          session_id; // bytes 0-1 of every request: tells this boot's requests from an earlier boot's
static char              forget[MAX_FORGET][NAME_FIELD];
static lfs_t            *local_fs;
static uint8_t           failed_subtype, failed_status; // the last failure, for INFO

// a file that always goes from the half with usb to the other, whatever the mtimes: one describing this half's firmware
// (the keymap's factory layers and names, written from its image). weak
__attribute__((weak)) bool storage_file_from_usb_half_user(const char *name) {
    return false;
}

// a file that's copied after all the others, as it's what puts them in use (the keymap's setup). weak
__attribute__((weak)) bool storage_file_last_user(const char *name) {
    return false;
}

void storage_replica_failure(uint8_t *subtype, uint8_t *status) {
    *subtype = failed_subtype;
    *status  = failed_status;
}

storage_replica_t storage_replica_state(void) {
    return state;
}

void storage_replicate_forget(const char *name) {
    for (uint8_t i = 0; i < MAX_FORGET; i++) {
        if (!forget[i][0] || strcmp(forget[i], name) == 0) {
            strncpy(forget[i], name, NAME_FIELD - 1);
            return;
        }
    }
}

static void start(uint8_t *p, uint8_t subtype, const char *name) {
    memset(p, 0, PACKET);
    p[0] = session_id >> 8;
    p[1] = session_id & 0xFF;
    p[3] = subtype;
    p[4] = ++next_id;
    if (name) memcpy(&p[NAME_OFFSET], name, strnlen(name, NAME_FIELD)); // NUL-padded by the memset; 21 characters at most
}

// one request to this half's chip, or the other's. false if the other half didn't answer. a failed request (no reply,
// or a status that isn't ok or not found) is kept for INFO
static bool ask(bool remote, const uint8_t *req, uint8_t *reply) {
    storage_fs_yield();
    bool answered = true;
    if (remote) {
        answered = storage_split_request(req, reply);
    } else {
        memset(reply, 0, PACKET);
        storage_files_handle(local_fs, true, req, reply);
    }
    // firmware before 6.10.0 doesn't know DIGEST, which isn't a failed copy
    const bool too_old = answered && req[3] == FILES_DIGEST && reply[5] == FILES_BAD_REQUEST;
    if (!answered || (reply[5] != FILES_OK && reply[5] != FILES_NOT_FOUND && !too_old)) {
        failed_subtype = req[3] | (remote ? 0x80 : 0); // high bit: the other half's chip
        failed_status  = answered ? reply[5] : STORAGE_REPLICA_NO_REPLY;
    }
    return answered;
}

static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

typedef struct {
    bool     exists;
    uint32_t size, crc, mtime;
    uint8_t  writer[8];
} meta_t;

static bool meta(bool remote, const char *name, meta_t *m) {
    uint8_t req[PACKET], reply[PACKET];
    start(req, FILES_META, name);
    if (!ask(remote, req, reply)) return false;
    memset(m, 0, sizeof(*m));
    if (reply[5] == FILES_NOT_FOUND) return true;
    if (reply[5] != FILES_OK) return false;
    m->exists = true;
    m->size   = get32(&reply[6]);
    m->crc    = get32(&reply[10]);
    m->mtime  = get32(&reply[14]);
    memcpy(m->writer, &reply[22], sizeof(m->writer));
    return true;
}

// adds one side's file names to names[], skipping ones already there. false if that side didn't answer
static bool list(bool remote, char names[][NAME_FIELD], uint8_t *count) {
    uint8_t req[PACKET], reply[PACKET];
    for (uint8_t index = 0;; index++) {
        start(req, FILES_LIST, NULL);
        req[6] = index;
        if (!ask(remote, req, reply) || reply[5] != FILES_OK) return false;
        if (index >= reply[7] || !reply[NAME_OFFSET]) return true;
        char name[NAME_FIELD] = {0};
        memcpy(name, &reply[NAME_OFFSET], NAME_FIELD - 1);
        bool known = false;
        for (uint8_t i = 0; i < *count; i++) known |= strcmp(names[i], name) == 0;
        if (!known && *count < MAX_FILES) strcpy(names[(*count)++], name);
    }
}

// copies one file to the other side, keeping its checksum, mtime and writer
static bool copy(bool to_remote, const char *name, const meta_t *m) {
    uint8_t req[PACKET], reply[PACKET], data[PACKET];
    start(req, FILES_BEGIN, name);
    req[6] = m->size >> 24;
    req[7] = m->size >> 16;
    req[8] = m->size >> 8;
    req[9] = m->size;
    if (!ask(to_remote, req, reply) || reply[5] != FILES_OK) return false;

    uint32_t offset = 0;
    while (true) {
        start(req, FILES_READ, name);
        req[6] = offset >> 16;
        req[7] = offset >> 8;
        req[8] = offset;
        if (!ask(!to_remote, req, data) || data[5] != FILES_OK) return false;
        const uint8_t len = data[9];
        if (len == 0) break;
        start(req, FILES_DATA, NULL);
        req[6] = offset >> 16;
        req[7] = offset >> 8;
        req[8] = offset;
        req[9] = len;
        memcpy(&req[NAME_OFFSET], &data[NAME_OFFSET], len);
        if (!ask(to_remote, req, reply) || reply[5] != FILES_OK) return false;
        offset += len;
    }

    start(req, FILES_COMMIT, NULL);
    for (uint8_t i = 0; i < 4; i++) {
        req[6 + i]  = m->size >> (24 - 8 * i);
        req[10 + i] = m->crc >> (24 - 8 * i);
        req[14 + i] = m->mtime >> (24 - 8 * i);
    }
    memcpy(&req[18], m->writer, sizeof(m->writer));
    return ask(to_remote, req, reply) && reply[5] == FILES_OK;
}

void storage_replicate(lfs_t *fs, uint16_t session) {
    local_fs   = fs;
    session_id = session;
    uint8_t req[PACKET], reply[PACKET];

    // deletions first, so a file deleted here isn't copied back from there
    for (uint8_t i = 0; i < MAX_FORGET; i++) {
        if (!forget[i][0]) continue;
        start(req, FILES_DELETE, forget[i]);
        if (!ask(true, req, reply)) {
            state = STORAGE_REPLICA_FAILED;
            return;
        }
        forget[i][0] = 0; // done, or it wasn't there
    }

    // the same checksum and number of files on both: nothing to do. a half that can't say has its files compared below
    uint8_t here_all[PACKET];
    start(req, FILES_DIGEST, NULL);
    ask(false, req, here_all);
    start(req, FILES_DIGEST, NULL);
    if (!ask(true, req, reply)) {
        state = STORAGE_REPLICA_FAILED;
        return;
    }
    if (here_all[5] == FILES_OK && reply[5] == FILES_OK && memcmp(&here_all[6], &reply[6], 5) == 0) {
        state = STORAGE_REPLICA_SAME;
        return;
    }

    static char names[MAX_FILES][NAME_FIELD];
    uint8_t     count = 0;
    if (!list(false, names, &count) || !list(true, names, &count)) {
        state = STORAGE_REPLICA_FAILED;
        return;
    }
    for (uint8_t i = 0; i + 1 < count; i++) {
        if (!storage_file_last_user(names[i])) continue;
        char last[NAME_FIELD];
        memcpy(last, names[i], NAME_FIELD);
        memcpy(names[i], names[count - 1], NAME_FIELD);
        memcpy(names[count - 1], last, NAME_FIELD);
        break;
    }
    bool copied = false;
    for (uint8_t i = 0; i < count; i++) {
        if (strncmp(names[i], STORAGE_FILES_LOCAL_PREFIX, sizeof(STORAGE_FILES_LOCAL_PREFIX) - 1) == 0) continue; // this half's own
        meta_t here, there;
        if (!meta(false, names[i], &here) || !meta(true, names[i], &there)) {
            state = STORAGE_REPLICA_FAILED;
            return;
        }
        if (here.exists && there.exists && here.crc == there.crc) continue;
        // the newer mtime wins; a tie goes to this half, and so does a file about this half's firmware
        const bool to_remote = here.exists && (!there.exists || here.mtime >= there.mtime || storage_file_from_usb_half_user(names[i]));
        state                = STORAGE_REPLICA_COPYING;
        storage_fs_changed();
        if (!copy(to_remote, names[i], to_remote ? &here : &there)) {
            state = STORAGE_REPLICA_FAILED;
            return;
        }
        copied = true;
    }
    state = STORAGE_REPLICA_SAME;
    if (copied) storage_fs_changed();
}
