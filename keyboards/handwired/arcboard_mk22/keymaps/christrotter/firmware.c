// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what this firmware is (build-and-flash.md). both halves checksum their own image in the background after boot and
// swap version and checksum over RPC_ID_USER_FW_SYNC, so each knows whether the other runs the same build (the ui's
// FW MISMATCH banner). the master answers the host's _FIRMWARE requests: either half's identity, the settings schema,
// reading and writing this half's settings, a reboot, and the bootloader.
//
// the image crc is a standard crc-32 (zlib's) of the program flash from the linker's __flash0_base__ to
// __flash0_free__: the code and the .data it's loaded with, exactly what the .uf2 writes, so the host can match a
// half to a .uf2 without anything baked in at build time. nothing here blocks: the crc goes 1 KB a pass

#include QMK_KEYBOARD_H
#include <string.h>
#include "version.h"
#include "eeprom.h"
#include "transactions.h"
#include "split_util.h"
#include "raw_hid.h"
#include "hid_functionality.h"
#include "settings_schema.h"
#include "firmware.h"
#include "hardware_id.h"
#if defined(LAYERS_OVERLAY_ENABLE)
#    include "layers_overlay.h"
#endif
#include "storage_files.h"
#include "rom_link.h"
#include "selftest.h"
#include "input_test.h"
#if defined(STORAGE_EEPROM)
#    include "storage_wipe.h"
#endif

#ifndef SPLIT_FINGERPRINT
#    error "build_info.py didn't run or failed: run keymaps/christrotter/build_info.py to see why"
#endif

#ifndef FW_CRC_CHUNK
#    define FW_CRC_CHUNK 1024 // bytes of the image checksummed per pass (~0.1 ms)
#endif
#ifndef FW_SYNC_MS
#    define FW_SYNC_MS 1000 // master: swaps identities with the other half this often
#endif
#ifndef FW_OTHER_TIMEOUT_MS
#    define FW_OTHER_TIMEOUT_MS 5000 // the other half's identity is forgotten this long after it last arrived
#endif
#ifndef FW_FLASH_RUN_TIMEOUT_MS
#    define FW_FLASH_RUN_TIMEOUT_MS 10000 // master: a flash run ends this long after the host last said it's on, if it never says off (it resends every 2 s)
#endif
#define FW_FLASH_RUN_STALL_MS 1000 // a gap this long between passes is the main loop blocked (flashing the other half), not the host going quiet
#define FW_ACTION_DELAY_MS 50 // a reboot or the bootloader waits this long after its reply, so the reply gets out

// requests (data[3]) of the host's _FIRMWARE packets; replies echo data[3..5]
enum { FW_INFO = 0x01, FW_SCHEMA = 0x02, FW_SETTINGS_READ = 0x03, FW_SETTINGS_WRITE = 0x04, FW_REBOOT = 0x05, FW_BOOTLOADER = 0x06, FW_FLASH_RUN = 0x09, FW_FACTORY_WIPE = 0x0A, FW_UID = 0x0B }; // and rom_link.h's 0x07, 0x08
enum { FW_OK = 0, FW_BAD_RANGE = 1, FW_BAD_KEY = 2, FW_UNSUPPORTED = 3, FW_OTHER_NO_ANSWER = 4, FW_OTHER_NO_WIPE = 5 };
#define FW_INFO_FORMAT 1
#define FW_READ_MAX 22  // settings bytes in one read reply
#define FW_WRITE_MAX 16 // in one write request
// a stray packet can't write settings, reboot or enter the bootloader: each needs its key
static const uint8_t key_write[4]      = {'S', 'E', 'T', 'W'};
static const uint8_t key_reboot[4]     = {'R', 'B', 'O', 'T'};
static const uint8_t key_bootloader[4] = {'F', 'L', 'S', 'H'};
static const uint8_t key_rom_probe[4]  = {'R', 'O', 'M', 'P'}; // rom_link.c's spike: it resets the other half
static const uint8_t key_flash_other[4] = {'F', 'L', 'O', 'T'}; // rom_link.c's flash of the other half
static const uint8_t key_wipe[4]        = {'W', 'I', 'P', 'E'}; // the factory wipe: both halves' settings and files; also the command to the other half

// the linker's bounds of the image in flash (ChibiOS rules_memory.ld): its first byte, and the first after it
extern const uint8_t __flash0_base__[];
extern const uint8_t __flash0_free__[];

#define FW_CRC_READY 0x01
#define FW_WIPE_ACCEPTED 0x02 // the slave's reply to a sync carrying the wipe command: it took it and resets to wipe
#define FW_WIPED 0x04         // a factory wipe erased this half's settings and files this boot (storage_wipe.c)
#define FW_WIPE_FAILED 0x08   // one was asked for and didn't finish
typedef struct __attribute__((packed)) {
    uint8_t  version[3]; // ARCBOARD_VERSION
    uint8_t  flags;      // FW_CRC_READY
    uint32_t length;     // image bytes
    uint32_t crc;        // once FW_CRC_READY
    uint32_t split;      // SPLIT_FINGERPRINT
    char     qmk_hash[6];
    uint8_t  command[4]; // master to slave: a request for that half, from firmware_send_command; zero otherwise
} fw_sync_t;
_Static_assert(sizeof(fw_sync_t) <= RPC_M2S_BUFFER_SIZE && sizeof(fw_sync_t) <= RPC_S2M_BUFFER_SIZE, "fw_sync_t doesn't fit the split rpc buffers");
#if defined(LAYERS_OVERLAY_ENABLE)
_Static_assert(sizeof(fw_sync_t) != LAYERS_OVERLAY_RPC_SIZE, "fw_sync_t and a live layer edit's rpc are told apart by size");
#endif

// each half's chip id, the usb serial qmk sends (multiple-boards.md): swapped over the same rpc, told apart by its size,
// so each half's config screen can show the other's. it only changes when a half is swapped, so once known it's sent
// again only every FW_UID_RESEND_SYNCS identity swaps
#define FW_UID_LEN 12 // the stm32's unique id; the rest of hardware_id_t is zero
#ifndef FW_UID_RESEND_SYNCS
#    define FW_UID_RESEND_SYNCS 10 // identity swaps (FW_SYNC_MS each) between chip id swaps once the other's is known
#endif
typedef struct __attribute__((packed)) {
    uint8_t id[FW_UID_LEN];
} fw_uid_t;
_Static_assert(sizeof(fw_uid_t) != sizeof(fw_sync_t), "fw_uid_t and fw_sync_t are told apart by size");
_Static_assert(SELFTEST_RPC_SIZE != sizeof(fw_sync_t) && SELFTEST_RPC_SIZE != sizeof(fw_uid_t), "the self-test's rpc and firmware.c's are told apart by size");
_Static_assert(INPUT_TEST_RPC_SIZE != sizeof(fw_sync_t) && INPUT_TEST_RPC_SIZE != sizeof(fw_uid_t) && INPUT_TEST_RPC_SIZE != SELFTEST_RPC_SIZE, "the input test's rpc and firmware.c's and the self-test's are told apart by size");
#if defined(LAYERS_OVERLAY_ENABLE)
_Static_assert(SELFTEST_RPC_SIZE != LAYERS_OVERLAY_RPC_SIZE, "the self-test's rpc and a live layer edit's are told apart by size");
_Static_assert(INPUT_TEST_RPC_SIZE != LAYERS_OVERLAY_RPC_SIZE, "the input test's rpc and a live layer edit's are told apart by size");
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
_Static_assert(sizeof(fw_uid_t) != LAYERS_OVERLAY_RPC_SIZE, "fw_uid_t and a live layer edit's rpc are told apart by size");
#endif
static fw_uid_t      self_uid, other_uid;
static bool          other_uid_known;
static fw_uid_t      incoming_uid; // slave: the master's, left by the handler for firmware_task
static volatile bool incoming_uid_ready;

static fw_sync_t self;
static fw_sync_t other;
static bool      other_fresh(void);
static bool      other_seen;  // other holds an identity
static uint32_t  other_at;    // when it arrived
static uint32_t  crc_running; // the crc so far, while crc_at < __flash0_free__
static const uint8_t *crc_at;

// slave: the master's identity, left by the handler (serial thread) for firmware_task
static fw_sync_t     incoming;
static volatile bool incoming_ready;
static volatile bool wipe_commanded; // slave: the master's sync carried the wipe command

// master: the menu-bar app's Build & Flash is running a flash, from its start until the whole walkthrough is over
// (both halves, the checks). the host says so (FW_FLASH_RUN) and resends it; the ui shows it on both halves
static bool     flash_run;
static uint32_t flash_run_at; // when the host last said it's on

static enum { ACTION_NONE, ACTION_REBOOT, ACTION_BOOTLOADER, ACTION_WIPE } action;
static uint32_t action_at;

// crc-32 (zlib's: reflected 0x04c11db7), a nibble at a time from a 16-entry table
uint32_t firmware_crc32_update(uint32_t crc, const uint8_t *p, uint32_t n) {
    static const uint32_t table[16] = {0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
    while (n--) {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 0x0f];
        crc = (crc >> 4) ^ table[crc & 0x0f];
    }
    return crc;
}

static void parse_version(const char *s, uint8_t out[3]) {
    for (uint8_t i = 0; i < 3; i++) {
        uint16_t v = 0;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (*s++ - '0');
        }
        out[i] = v > UINT8_MAX ? UINT8_MAX : v;
        if (*s == '.') s++;
    }
}

static int version_cmp(const uint8_t a[3], const uint8_t b[3]) {
    for (uint8_t i = 0; i < 3; i++) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

// slave, on the serial thread: keep the master's identity for firmware_task, answer with this half's
static void fw_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
#if defined(LAYERS_OVERLAY_ENABLE)
    // live layer edits share this rpc (qmk's 32 split transactions are all taken), told apart by their size
    if (layers_overlay_rpc(in_len, in_data, out_len, out_data)) return;
#endif
    // and the self-test's ask for this half's results (selftest.c), by its size and tag
    if (selftest_rpc(in_len, in_data, out_len, out_data)) return;
    // and the input test's map for this half (input_test.c), likewise
    if (input_test_rpc(in_len, in_data, out_len, out_data)) return;
    if (in_len == sizeof(fw_uid_t)) {
        memcpy(&incoming_uid, in_data, sizeof(incoming_uid));
        incoming_uid_ready = true;
        if (out_len == sizeof(fw_uid_t)) memcpy(out_data, &self_uid, sizeof(self_uid));
        return;
    }
    if (in_len == sizeof(fw_sync_t)) {
        memcpy(&incoming, in_data, sizeof(incoming));
        incoming_ready = true;
        rom_link_command(incoming.command); // only copies a flag
#if defined(STORAGE_EEPROM)
        if (!memcmp(incoming.command, key_wipe, sizeof(key_wipe))) wipe_commanded = true;
#endif
    }
    if (out_len == sizeof(fw_sync_t)) {
        memcpy(out_data, &self, sizeof(self));
        // the master wipes only if this half says it will too
        if (wipe_commanded) ((fw_sync_t *)out_data)->flags |= FW_WIPE_ACCEPTED;
    }
}

const uint8_t *firmware_version(void) {
    return self.version;
}

void firmware_post_init(void) {
    parse_version(ARCBOARD_VERSION, self.version);
    self.length = (uint32_t)(__flash0_free__ - __flash0_base__);
    self.split  = SPLIT_FINGERPRINT;
    memcpy(self.qmk_hash, QMK_GIT_HASH, MIN(sizeof(self.qmk_hash), strlen(QMK_GIT_HASH)));
    crc_running = 0xffffffff;
    crc_at      = __flash0_base__;
#if defined(STORAGE_EEPROM)
    // both halves say how a wipe went, so the master's INFO can report the other half's too
    const storage_wipe_t wipe = storage_wipe_result();
    self.flags |= (wipe == STORAGE_WIPE_DONE ? FW_WIPED : 0) | (wipe == STORAGE_WIPE_FAILED ? FW_WIPE_FAILED : 0);
#endif
    const hardware_id_t id = get_hardware_id();
    memcpy(self_uid.id, &id, FW_UID_LEN);
    transaction_register_rpc(RPC_ID_USER_FW_SYNC, fw_sync_handler);
}

void firmware_task(void) {
    if (!(self.flags & FW_CRC_READY)) {
        const uint32_t left = (uint32_t)(__flash0_free__ - crc_at);
        const uint32_t n    = MIN(left, FW_CRC_CHUNK);
        crc_running         = firmware_crc32_update(crc_running, crc_at, n);
        crc_at += n;
        if (n == left) {
            self.crc = crc_running ^ 0xffffffff;
            self.flags |= FW_CRC_READY;
        }
    }

    if (is_keyboard_master()) {
        static uint32_t last_sync;
        if (is_transport_connected() && timer_elapsed32(last_sync) >= FW_SYNC_MS) {
            last_sync = timer_read32();
            if (!other_fresh()) other_uid_known = false; // back after a while without the link: it may be another half
            fw_sync_t reply;
            if (transaction_rpc_exec(RPC_ID_USER_FW_SYNC, sizeof(self), &self, sizeof(reply), &reply)) {
                other      = reply;
                other_seen = true;
                other_at   = timer_read32();
            }
            // the chip ids: until the other's is known, then now and then in case a half was swapped
            static uint8_t uid_skips;
            if (!other_uid_known || ++uid_skips >= FW_UID_RESEND_SYNCS) {
                uid_skips = 0;
                fw_uid_t uid_reply;
                if (transaction_rpc_exec(RPC_ID_USER_FW_SYNC, sizeof(self_uid), &self_uid, sizeof(uid_reply), &uid_reply)) {
                    other_uid       = uid_reply;
                    other_uid_known = true;
                }
            }
        }
    } else {
        if (incoming_ready) {
            other          = incoming; // a handler landing mid-copy is caught by the next sync, a second later
            incoming_ready = false;
            other_seen     = true;
            other_at       = timer_read32();
        }
        if (wipe_commanded && action == ACTION_NONE) {
            action    = ACTION_WIPE; // reset FW_ACTION_DELAY_MS from now, as the master does
            action_at = timer_read32();
        }
        if (incoming_uid_ready) {
            other_uid          = incoming_uid;
            incoming_uid_ready = false;
            other_uid_known    = true;
        }
    }

    if (flash_run) {
        // the usb half reboots into tinyuf2 during a run, which clears this, and the host sends it again on reconnect.
        // the timeout is for a host that went away without saying it's over. flashing the other half blocks this loop
        // for about a minute, which isn't the host going quiet, so a long gap between passes restarts the wait
        static uint32_t last_pass;
        const uint32_t  now = timer_read32();
        if (TIMER_DIFF_32(now, last_pass) >= FW_FLASH_RUN_STALL_MS) {
            flash_run_at = now;
        }
        last_pass = now;
        if (TIMER_DIFF_32(now, flash_run_at) >= FW_FLASH_RUN_TIMEOUT_MS) {
            flash_run = false;
        }
    }

    if (action != ACTION_NONE && timer_elapsed32(action_at) >= FW_ACTION_DELAY_MS) {
        if (action == ACTION_BOOTLOADER) {
            reset_keyboard(); // as QK_BOOT: shutdown_user shows the flashing screen and tells the other half
        } else {
#if defined(STORAGE_EEPROM)
            if (action == ACTION_WIPE) storage_wipe_request(); // the erase happens early in the boot this reset starts
#endif
            soft_reset_keyboard();
        }
    }
}

// master: an identity swap that also carries a request for the other half (rom_link.c's), now rather than on the next
// FW_SYNC_MS. false if the other half didn't answer
bool firmware_send_command(const uint8_t command[4]) {
    fw_sync_t out = self, reply;
    memcpy(out.command, command, sizeof(out.command));
    if (!transaction_rpc_exec(RPC_ID_USER_FW_SYNC, sizeof(out), &out, sizeof(reply), &reply)) return false;
    other      = reply;
    other_seen = true;
    other_at   = timer_read32();
    return true;
}

static bool other_fresh(void) {
    return other_seen && timer_elapsed32(other_at) < FW_OTHER_TIMEOUT_MS;
}

bool firmware_other_connected(void) {
    return other_fresh();
}

bool firmware_other_uid(uint8_t out[12]) {
    if (!other_uid_known || !other_fresh()) return false;
    memcpy(out, other_uid.id, FW_UID_LEN);
    return true;
}

bool firmware_flash_run(void) {
    return flash_run;
}

fw_match_t firmware_match(void) {
    if (!other_fresh()) return FW_MATCH_UNKNOWN;
    const int cmp = version_cmp(self.version, other.version);
    if (cmp < 0) return FW_MISMATCH_FLASH_THIS;
    if (cmp > 0) return FW_MISMATCH_FLASH_OTHER;
    if (!(self.flags & FW_CRC_READY) || !(other.flags & FW_CRC_READY)) return FW_MATCH_UNKNOWN;
    return self.crc == other.crc && self.length == other.length ? FW_MATCH : FW_MISMATCH_FLASH_BOTH;
}

// bootmagic only enters the bootloader: it no longer clears the settings first (qmk's default), so a way into the
// bootloader that needs no working firmware keeps them (build-and-flash.md). EE_CLR still clears them on purpose
void bootmagic_reset_eeprom(void) {}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

#if defined(RAW_ENABLE)
// INFO: [6] 0 this half, 1 the other. reply [6] that, [7] flags (1 known, 2 crc ready, 4 master, 8 left, 16 the halves
// differ, 32 a factory wipe erased that half's settings and files this boot, 64 one was asked for and failed),
// [8..10] version, [11..14] image length, [15..18] image crc, [19..22] split fingerprint, [23..28] qmk's git
// hash (6 characters), [29..30] settings bytes, [31] schema fields. the other half's is what it last sent, and only
// "known" while that's fresh
static void put_info(uint8_t *out, uint8_t which) {
    const bool       mine = which == 0;
    const fw_sync_t *id   = mine ? &self : &other;
    const bool       known = mine || other_fresh();
    const bool       master = mine ? is_keyboard_master() : !is_keyboard_master();
    const bool       left   = mine ? is_keyboard_left() : !is_keyboard_left();
    const fw_match_t match  = firmware_match();
    out[6]                  = which;
    out[7]                  = (known ? 0x01 : 0) | (known && (id->flags & FW_CRC_READY) ? 0x02 : 0) | (master ? 0x04 : 0) | (left ? 0x08 : 0) | (match >= FW_MISMATCH_FLASH_THIS ? 0x10 : 0);
    if (!known) return;
    out[7] |= (id->flags & FW_WIPED ? 0x20 : 0) | (id->flags & FW_WIPE_FAILED ? 0x40 : 0);
    memcpy(&out[8], id->version, 3);
    put32(&out[11], id->length);
    put32(&out[15], id->crc);
    put32(&out[19], id->split);
    memcpy(&out[23], id->qmk_hash, 6);
    if (mine) {
        out[29] = settings_size >> 8;
        out[30] = settings_size;
        out[31] = settings_schema_count;
    }
}

void firmware_receive(const uint8_t *data) {
    uint8_t out[32] = {0};
    out[0]          = (uint8_t)(PRODUCT_ID >> 8);
    out[1]          = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]          = _FIRMWARE;
    out[3]          = data[3];
    out[4]          = data[4]; // the request's id, echoed
    out[5]          = data[5];
    switch (data[3]) {
        case FW_INFO:
            put_info(out, data[6] ? 1 : 0);
            break;
        case FW_SCHEMA: {
            // [6] index. reply [6] index, [7] count, [8..9] offset, [10] size, [11] block, [12..15] format, [16..31] name
            const uint8_t index = data[6];
            out[6]              = index;
            out[7]              = settings_schema_count;
            if (index < settings_schema_count) {
                const settings_field_t *f = &settings_schema[index];
                out[8]                    = f->offset >> 8;
                out[9]                    = f->offset;
                out[10]                   = f->size;
                out[11]                   = f->block;
                put32(&out[12], f->format);
                memcpy(&out[16], f->name, sizeof(f->name));
            }
            break;
        }
        case FW_SETTINGS_READ: {
            // [6..7] offset, [8] length. reply the same, [9] status, [10..] the bytes
            const uint16_t offset = (data[6] << 8) | data[7];
            const uint8_t  len    = data[8];
            memcpy(&out[6], &data[6], 3);
            if (len > FW_READ_MAX || offset + len > settings_size) {
                out[9] = FW_BAD_RANGE;
                break;
            }
            eeprom_read_block(&out[10], (const void *)(uintptr_t)offset, len);
            out[9] = FW_OK;
            break;
        }
        case FW_SETTINGS_WRITE: {
            // [6..7] offset, [8] length, [9..12] key, [13..] the bytes. reply [6..8] echoed, [9] status. the running
            // code keeps what it read at boot, so the host reboots the half after its writes
            const uint16_t offset = (data[6] << 8) | data[7];
            const uint8_t  len    = data[8];
            memcpy(&out[6], &data[6], 3);
            if (memcmp(&data[9], key_write, sizeof(key_write))) {
                out[9] = FW_BAD_KEY;
            } else if (len > FW_WRITE_MAX || offset + len > settings_size) {
                out[9] = FW_BAD_RANGE;
            } else {
                eeprom_update_block(&data[13], (void *)(uintptr_t)offset, len);
                out[9] = FW_OK;
            }
            break;
        }
        case FW_REBOOT:
        case FW_BOOTLOADER: {
            // [6..9] key. reply [6] status; the reboot or jump follows FW_ACTION_DELAY_MS later
            const bool boot = data[3] == FW_BOOTLOADER;
            if (memcmp(&data[6], boot ? key_bootloader : key_reboot, 4)) {
                out[6] = FW_BAD_KEY;
                break;
            }
            out[6]    = FW_OK;
            action    = boot ? ACTION_BOOTLOADER : ACTION_REBOOT;
            action_at = timer_read32();
            break;
        }
        case FW_FACTORY_WIPE:
            // [6..9] key, [10] 0 both halves, 1 this half only. reply [6] status; FW_ACTION_DELAY_MS later the half
            // (or both) resets and erases its settings and littlefs early in the next boot (storage_wipe.c), which
            // then goes as a factory-new half's does. INFO's flags say how it went. both halves, or neither: the
            // other half's files would otherwise copy back onto this one (storage_replicate.c), so it's told first
            // over the split link, and nothing is wiped unless it says it will. only with the settings on the spi
            // flash, which the erase runs alongside
#if defined(STORAGE_EEPROM)
            if (memcmp(&data[6], key_wipe, sizeof(key_wipe))) {
                out[6] = FW_BAD_KEY;
                break;
            }
            if (data[10] == 0) {
                if (!firmware_send_command(key_wipe)) {
                    out[6] = FW_OTHER_NO_ANSWER; // the link is down or the other half didn't answer
                    break;
                }
                if (!(other.flags & FW_WIPE_ACCEPTED)) {
                    out[6] = FW_OTHER_NO_WIPE; // it answered without taking it: older firmware, or no wipe built
                    break;
                }
            }
            out[6]    = FW_OK;
            action    = ACTION_WIPE;
            action_at = timer_read32();
#else
            out[6] = FW_UNSUPPORTED;
#endif
            break;
        case FW_UID: {
            // reply [6] flags: 0x01 the other half's id is known, 0x02 this half is the left; [7..18] this half's
            // chip id, [19..30] the other's (zero when not known). the host keys a board by its left half's id
            // (multiple-boards.md, phase 2)
            uint8_t other_id[FW_UID_LEN];
            const bool other_known = firmware_other_uid(other_id);
            out[6] = (other_known ? 0x01 : 0) | (is_keyboard_left() ? 0x02 : 0);
            memcpy(&out[7], self_uid.id, FW_UID_LEN);
            if (other_known) memcpy(&out[7 + FW_UID_LEN], other_id, FW_UID_LEN);
            break;
        }
        case FW_FLASH_RUN:
            // [6] 1 a flash run is under way, 0 it's over. no reply: the host resends it every 2 s while it's on
            flash_run    = data[6] == 1;
            flash_run_at = timer_read32();
            return;
        case FW_ROM_PROBE:
        case FW_FLASH_OTHER: {
            // [6..9] key. the other half's rom bootloader over the split link (rom_link.c), which answers itself
            const uint8_t *key = data[3] == FW_ROM_PROBE ? key_rom_probe : key_flash_other;
            if (memcmp(&data[6], key, 4)) {
                out[6] = FW_BAD_KEY;
                break;
            }
            rom_link_request(data);
            return;
        }
        default:
            return;
    }
    raw_hid_send(out, sizeof(out));
}
#endif // RAW_ENABLE
