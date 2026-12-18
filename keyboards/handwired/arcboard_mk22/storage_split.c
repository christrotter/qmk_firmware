// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the other half's chip, reached over a split rpc. split transactions can only be started from the main loop, so the
// file thread leaves a request in the outbox and waits; storage_split_task sends it with transaction_rpc_exec, and the
// other half's handler answers in the same transaction. its file thread does the work in the background, so the first
// answer is usually "busy" (taken, working on it); the request is sent again every STORAGE_SPLIT_RPC_MS until the real
// reply comes back. that's safe because the other half answers a repeated request id with the reply it already gave.
//
// while it waits, the file thread still answers the host (storage_fs_yield), so a slow COMMIT on the other half doesn't
// hold up host requests.
//
// each rpc blocks the main loop for ~0.7 ms (64 bytes at 1.2 Mbaud plus overhead, estimated), so STORAGE_SPLIT_RPC_MS
// paces them: copying costs roughly 7% of the loop while it runs, and nothing otherwise

#include "quantum.h"
#include "transactions.h"
#include <ch.h>
#include "storage_split.h"
#include "storage_fs.h"
#include "storage_files.h"

#define PACKET 32

_Static_assert(PACKET <= RPC_M2S_BUFFER_SIZE && PACKET <= RPC_S2M_BUFFER_SIZE, "a file packet doesn't fit the split rpc buffers");

static uint8_t       outbox[PACKET], inbox[PACKET];
static volatile bool outbox_full, inbox_full;

// other half: runs on qmk's serial slave thread, mid-transaction. storage_fs_remote copies and returns at once
static void storage_split_handler(uint8_t in_len, const void *in, uint8_t out_len, void *out) {
    if (in_len < PACKET || out_len < PACKET) return;
    storage_fs_remote(in, out);
}

void storage_split_init(void) {
    transaction_register_rpc(RPC_ID_KB_STORAGE, storage_split_handler);
}

void storage_split_task(void) {
    static uint16_t last;
    if (!outbox_full || timer_elapsed(last) < STORAGE_SPLIT_RPC_MS) return;
    last = timer_read();
    // the file thread runs above the main loop, so take a copy it can't change halfway through
    static uint8_t request[PACKET], reply[PACKET];
    chSysLock();
    memcpy(request, outbox, PACKET);
    chSysUnlock();
    storage_stats.split_rpcs++;
    if (!transaction_rpc_exec(RPC_ID_KB_STORAGE, PACKET, request, PACKET, reply)) return; // link down: the thread times out
    if (reply[3] != request[3] || reply[4] != request[4] || reply[5] == FILES_BUSY) return; // still working: ask again
    chSysLock();
    if (outbox_full && memcmp(outbox, request, 5) == 0) { // not given up on and replaced meanwhile
        memcpy(inbox, reply, PACKET);
        outbox_full = false;
        inbox_full  = true;
    }
    chSysUnlock();
}

bool storage_split_request(const uint8_t *request, uint8_t *reply) {
    chSysLock();
    memcpy(outbox, request, PACKET);
    inbox_full  = false;
    outbox_full = true;
    chSysUnlock();
    for (uint16_t waited = 0; waited < STORAGE_SPLIT_TIMEOUT_MS; waited += STORAGE_POLL_MS) {
        chThdSleepMilliseconds(STORAGE_POLL_MS);
        storage_fs_yield(); // the host isn't kept waiting while the other half works (issue 34)
        chSysLock();
        const bool got = inbox_full;
        if (got) {
            memcpy(reply, inbox, PACKET);
            inbox_full = false;
        }
        chSysUnlock();
        if (got) return true;
    }
    chSysLock();
    outbox_full = false;
    chSysUnlock();
    return false;
}
