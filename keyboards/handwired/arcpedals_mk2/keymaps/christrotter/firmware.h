// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _FIRMWARE INFO for the pedals (the mk22's build-and-flash.md, firmware.c's put_info): the foot's version, side and
// master, without the image crc, for qmk-hid-host. the rest of _FIRMWARE (settings, reboot, bootloader) is the mk22's
#pragma once

#include <stdint.h>

void firmware_receive(const uint8_t *data); // master: a raw hid _FIRMWARE packet
