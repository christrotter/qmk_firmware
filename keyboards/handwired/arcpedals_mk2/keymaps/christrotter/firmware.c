// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _FIRMWARE INFO (0x11 subtype 0x01), laid out as the mk22's (its firmware.c, put_info): [6] 0 this foot, 1 the
// other; reply [6] that, [7] flags (1 known, 2 crc ready, 4 master, 8 left), [8..10] version. the pedals take no crc
// of their image, so crc ready is never set and [11..31] stay 0, and they don't swap identities between the feet, so
// the other foot is never known. only for a host that has asked _IDENT (ident.c): an older host would take it for
// the mk22's. every other _FIRMWARE request is the mk22's, and ignored here

#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "hid_functionality.h"
#include "ident.h"
#include "firmware.h"

#if defined(RAW_ENABLE)

#    define FW_INFO 0x01
enum { FW_KNOWN = 0x01, FW_MASTER = 0x04, FW_LEFT = 0x08 };

void firmware_receive(const uint8_t *data) {
    if (!ident_from_host(data) || !ident_host_asked() || data[3] != FW_INFO) {
        return;
    }
    const uint8_t which = data[6] ? 1 : 0;
    uint8_t       out[32] = {0};
    out[0]                = (uint8_t)(PRODUCT_ID >> 8);
    out[1]                = (uint8_t)(PRODUCT_ID & 0xFF);
    out[2]                = _FIRMWARE;
    out[3]                = FW_INFO;
    out[4]                = data[4]; // the request's id, echoed
    out[5]                = data[5];
    out[6]                = which;
    if (which == 0) {
        out[7]  = FW_KNOWN | (is_keyboard_master() ? FW_MASTER : 0) | (is_keyboard_left() ? FW_LEFT : 0);
        out[8]  = PEDALS_VERSION_MAJOR;
        out[9]  = PEDALS_VERSION_MINOR;
        out[10] = PEDALS_VERSION_PATCH;
    }
    raw_hid_send(out, sizeof(out));
}

#endif // RAW_ENABLE
