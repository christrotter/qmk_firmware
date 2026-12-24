// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what this foot runs, and which foot it is (1.8.0; the mk22's multiple-boards.md phase 4). both feet checksum their
// own image in the background after boot; the master asks the other for its version, checksum, side and chip id over
// RPC_ID_USER_FW_SYNC, and answers the host's _FIRMWARE requests, laid out as the mk22's (its firmware.c):
//
// - INFO: [6] 0 this foot, 1 the other; reply [6] that, [7] flags (1 known, 2 crc ready, 4 master, 8 left),
//   [8..10] version, [11..14] image length, [15..18] image crc. [19..31] (the split fingerprint, qmk's hash, the
//   settings) stay 0. only for a host that has asked _IDENT (ident.c): an older host would take it for the mk22's
// - UID: reply [6] flags (1 the other foot's id is known, 2 this foot is the left), [7..18] this foot's chip id,
//   [19..30] the other's. the rp2040 has no id of its own: it's its flash chip's, 8 bytes, zero-padded, the usb serial
//   qmk sends. answered to any host that asks: a set the host isn't using is never asked _IDENT (its boards.rs)
// - REBOOT, BOOTLOADER: [6..9] key; reply [6] status, and this foot resets FW_ACTION_DELAY_MS later. the keys are the
//   pedals' own: the host sends a request to every device with the feature, so the mk22's keys here would put the
//   pedals in their bootloader when the keyboard is flashed
//
// the image crc is a crc-32 (zlib's) of the flash from __flash1_base__ to __flash1_free__ (the boot2 stage, the code,
// and the .data it's loaded with), exactly what the .uf2 writes, so the app can match a foot to a .uf2

#include QMK_KEYBOARD_H
#include <string.h>
#include "transactions.h"
#include "split_util.h"
#include "raw_hid.h"
#include "hardware_id.h"
#include "hid_functionality.h"
#include "ident.h"
#include "firmware.h"

#if defined(RAW_ENABLE)

#    ifndef FW_CRC_CHUNK
#        define FW_CRC_CHUNK 256 // bytes of the image checksummed per pass; ~62 KB takes ~250 passes
#    endif
#    ifndef FW_SYNC_MS
#        define FW_SYNC_MS 1000 // master: asks the other foot this often until it has its identity and checksum
#    endif
#    ifndef FW_RESYNC_MS
#        define FW_RESYNC_MS 5000 // and this often after that
#    endif
#    define FW_ACTION_DELAY_MS 50 // a reboot or the bootloader waits this long after its reply, so the reply gets out

enum { FW_INFO = 0x01, FW_REBOOT = 0x05, FW_BOOTLOADER = 0x06, FW_UID = 0x0B };
enum { FW_OK = 0, FW_BAD_KEY = 2 };
enum { INFO_KNOWN = 0x01, INFO_CRC_READY = 0x02, INFO_MASTER = 0x04, INFO_LEFT = 0x08 };
enum { UID_OTHER_KNOWN = 0x01, UID_LEFT = 0x02 };
#    define UID_WIRE_LEN 12 // the mk22's chip id length, which the reply is laid out for

static const uint8_t key_reboot[4]     = {'P', 'R', 'B', 'T'};
static const uint8_t key_bootloader[4] = {'P', 'F', 'L', 'S'};

// the linker's bounds of the image in flash (ChibiOS rules_memory.ld; flash1 is the rp2040's xip flash)
extern const uint8_t __flash1_base__[];
extern const uint8_t __flash1_free__[];

enum { FOOT_CRC_READY = 0x01, FOOT_LEFT = 0x02 };
typedef struct PACKED {
    uint8_t  version[3];
    uint8_t  flags;  // FOOT_*
    uint32_t length; // image bytes
    uint32_t crc;    // once FOOT_CRC_READY
    uint8_t  uid[8]; // the flash chip's id; the rest of hardware_id_t is zero
} foot_t;
_Static_assert(sizeof(foot_t) <= RPC_S2M_BUFFER_SIZE, "foot_t doesn't fit the split rpc buffer");

static foot_t self;
static foot_t other;       // master: the other foot's, as it last answered
static bool   other_known; // master: and it has answered since the link came up

static enum { ACTION_NONE, ACTION_REBOOT, ACTION_BOOTLOADER } action;
static uint32_t action_at;

// crc-32 (zlib's: reflected 0x04c11db7), a nibble at a time from a 16-entry table, as the mk22's
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint32_t n) {
    static const uint32_t table[16] = {0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
    while (n--) {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 0x0f];
        crc = (crc >> 4) ^ table[crc & 0x0f];
    }
    return crc;
}

// slave, mid-transaction: answers with this foot's
static void fw_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (out_len == sizeof(self)) memcpy(out_data, &self, sizeof(self));
}

void firmware_post_init(void) {
    self.version[0] = PEDALS_VERSION_MAJOR;
    self.version[1] = PEDALS_VERSION_MINOR;
    self.version[2] = PEDALS_VERSION_PATCH;
    self.flags      = is_keyboard_left() ? FOOT_LEFT : 0;
    self.length     = (uint32_t)(__flash1_free__ - __flash1_base__);
    // reading the flash chip's id takes the flash away from the cpu for the moment it runs, so no interrupt may, since
    // their handlers run from it
    chSysLock();
    const hardware_id_t id = get_hardware_id();
    chSysUnlock();
    memcpy(self.uid, &id, sizeof(self.uid));
    transaction_register_rpc(RPC_ID_USER_FW_SYNC, fw_sync_handler);
}

static void crc_task(void) {
    static uint32_t running = 0xffffffff;
    static uint32_t at;
    if (self.flags & FOOT_CRC_READY) return;
    const uint32_t n = MIN(self.length - at, FW_CRC_CHUNK);
    running          = crc32_update(running, __flash1_base__ + at, n);
    at += n;
    if (at == self.length) {
        // together, so the slave's handler never sends the flag without the crc
        chSysLock();
        self.crc = running ^ 0xffffffff;
        self.flags |= FOOT_CRC_READY;
        chSysUnlock();
    }
}

static void sync_task(void) {
    static uint32_t last;
    if (!is_keyboard_master()) return;
    if (!is_transport_connected()) {
        other_known = false; // when it's back it may be another foot, or the same one on another build
        return;
    }
    const bool settled = other_known && (other.flags & FOOT_CRC_READY);
    if (timer_elapsed32(last) < (settled ? FW_RESYNC_MS : FW_SYNC_MS)) return;
    last = timer_read32();
    foot_t reply;
    if (transaction_rpc_recv(RPC_ID_USER_FW_SYNC, sizeof(reply), &reply)) {
        other       = reply;
        other_known = true;
    }
}

void firmware_task(void) {
    crc_task();
    sync_task();
    if (action != ACTION_NONE && timer_elapsed32(action_at) >= FW_ACTION_DELAY_MS) {
        if (action == ACTION_BOOTLOADER) {
            reset_keyboard(); // as QK_BOOT: the rp2040's rom bootloader, the RPI-RP2 drive
        } else {
            soft_reset_keyboard();
        }
    }
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static void put_info(uint8_t *out, uint8_t which) {
    const foot_t *foot = which == 0 ? &self : &other;
    out[6]             = which;
    if (which && !other_known) return;
    out[7] = INFO_KNOWN | (foot->flags & FOOT_CRC_READY ? INFO_CRC_READY : 0) | (which == 0 ? INFO_MASTER : 0) | (foot->flags & FOOT_LEFT ? INFO_LEFT : 0);
    memcpy(&out[8], foot->version, sizeof(foot->version));
    put32(&out[11], foot->length);
    put32(&out[15], foot->crc);
}

void firmware_receive(const uint8_t *data) {
    if (!ident_from_host(data)) {
        return;
    }
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _FIRMWARE;
    out[3]          = data[3];
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    switch (data[3]) {
        case FW_INFO:
            if (!ident_host_asked()) return;
            put_info(out, data[6] ? 1 : 0);
            break;
        case FW_UID:
            out[6] = (other_known ? UID_OTHER_KNOWN : 0) | (is_keyboard_left() ? UID_LEFT : 0);
            memcpy(&out[7], self.uid, sizeof(self.uid));
            if (other_known) memcpy(&out[7 + UID_WIRE_LEN], other.uid, sizeof(other.uid));
            break;
        case FW_REBOOT:
        case FW_BOOTLOADER: {
            const bool boot = data[3] == FW_BOOTLOADER;
            if (memcmp(&data[6], boot ? key_bootloader : key_reboot, sizeof(key_reboot))) {
                out[6] = FW_BAD_KEY; // the mk22's key: the host's request for the keyboard, which comes here too
                break;
            }
            out[6]    = FW_OK;
            action    = boot ? ACTION_BOOTLOADER : ACTION_REBOOT;
            action_at = timer_read32();
            break;
        }
        default:
            return; // the mk22's
    }
    raw_hid_send(out, sizeof(out));
}

#endif // RAW_ENABLE
