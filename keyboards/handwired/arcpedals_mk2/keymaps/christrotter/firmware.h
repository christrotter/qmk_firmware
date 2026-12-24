// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _FIRMWARE for the pedals (the mk22's build-and-flash.md and multiple-boards.md phase 4): each foot's version, side
// and image crc, both feet's chip ids, and the way into the bootloader, for qmk-hid-host and its app's Build & Flash.
// the feet swap these over RPC_ID_USER_FW_SYNC. the rest of _FIRMWARE (settings, the link flash) is the mk22's
#pragma once

#include <stdint.h>

void firmware_post_init(void);
void firmware_task(void);
void firmware_receive(const uint8_t *data); // master: a raw hid _FIRMWARE packet
