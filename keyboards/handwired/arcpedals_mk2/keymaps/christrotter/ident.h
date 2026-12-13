// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _IDENT: who the pedals are and which host features they have, each with a version: the mk22's ident.md, whose
// feature table this follows. the pedals answer it on the same terms as the mk22
#pragma once

#include <stdbool.h>
#include <stdint.h>

void ident_receive(const uint8_t *data); // master: a raw hid _IDENT packet
bool ident_host_asked(void);             // a host has asked _IDENT since boot: it tells the pedals' replies from the mk22's
bool ident_from_host(const uint8_t *data); // the packet's source id is the host's (BA CE), not a device's relayed by it
