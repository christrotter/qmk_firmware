// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _IDENT: who this device is and which host features it has, each with a version, so qmk-hid-host knows on connect
// what it can ask for. design, the feature table and its rules: ident.md. the pedals answer the same packet
// (arcpedals_mk2's ident.c), from the same table
#pragma once

#include <stdint.h>

void ident_receive(const uint8_t *data); // master: a raw hid _IDENT packet from the host
