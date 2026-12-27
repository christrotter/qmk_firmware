// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what this firmware is, for the menu-bar app's Build & Flash (build-and-flash.md): each half's version and image crc,
// swapped between the halves, the settings over raw hid _FIRMWARE, and the way into the bootloader from the host

#pragma once

#include <stdbool.h>
#include <stdint.h>

// whether the two halves run the same firmware, from this half's view
typedef enum {
    FW_MATCH_UNKNOWN, // the other half hasn't answered lately, or the crcs aren't done yet (same versions so far)
    FW_MATCH,
    FW_MISMATCH_FLASH_THIS,  // this half's version is older
    FW_MISMATCH_FLASH_OTHER, // the other half's is older
    FW_MISMATCH_FLASH_BOTH,  // same version, different images: either could be the one wanted
} fw_match_t;

void       firmware_post_init(void);
void       firmware_task(void); // every pass, both halves
fw_match_t firmware_match(void);
bool       firmware_same_side(void); // both halves' switches say the same side, left or right
bool       firmware_flash_run(void); // master: the menu-bar app is running a flash (FW_FLASH_RUN from the host)
uint32_t   firmware_crc32_update(uint32_t crc, const uint8_t *p, uint32_t n); // zlib's crc-32: start 0xffffffff, xor it at the end
bool       firmware_send_command(const uint8_t command[4]); // master: a request for the other half over RPC_ID_USER_FW_SYNC
bool       firmware_image(const uint8_t **start, uint32_t *length, uint32_t *crc); // this half's own program flash. false until its crc is known
void       firmware_receive(const uint8_t *data); // master: a _FIRMWARE packet from the host
const uint8_t *firmware_version(void);           // this firmware's version, major, minor, patch (ARCBOARD_VERSION)
bool       firmware_other_connected(void);       // the other half's identity arrived lately: the split link is up
bool       firmware_other_uid(uint8_t out[12]);  // the other half's chip id (its usb serial), while the link is up
