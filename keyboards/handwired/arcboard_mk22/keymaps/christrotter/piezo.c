// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "split_util.h"
#include "transactions.h"
#include "piezo_songs.h"

#ifndef PIEZO_LINK_POLL_MS
#    define PIEZO_LINK_POLL_MS 250 // how often the master checks in with the slave; bounds the chime's delay after a (re)connect
#endif

// the startup chime is a two-part harmony: the master plays the melody and the slave the harmony, both started by the
// same sync. the songs live in piezo_songs.h (pick one with PIEZO_STARTUP_CHIME); see songs.md
static float startup_melody[][2]  = SONG(PIEZO_VOICE(PIEZO_STARTUP_CHIME, MELODY));
static float startup_harmony[][2] = SONG(PIEZO_VOICE(PIEZO_STARTUP_CHIME, HARMONY));

// slave: still owes a chime since it booted. a cable re-plug power-cycles it, so this catches reconnects of any length
static bool slave_fresh = true;

// runs on the slave's split transport thread (not an isr), so it can start the song directly; this keeps both halves
// in step even if the slave is still finishing its own init. replies whether it chimed, so the master can join in
static void piezo_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    const bool master_fresh = in_len >= 1 && ((const uint8_t *)in_data)[0];
    const bool chime        = master_fresh || slave_fresh;
    slave_fresh             = false;
    if (chime) {
        PLAY_SONG(startup_harmony);
    }
    if (out_len >= 1) {
        ((uint8_t *)out_data)[0] = chime;
    }
}

// power the amp up before audio_init() sets up the audio core.
// SD# is held low first so the amp stays shut down while VDD ramps; the audio core releases it per sound.
void keyboard_pre_init_user(void) {
    gpio_set_pin_output_push_pull(AUDIO_POWER_CONTROL_PIN);
    gpio_write_pin_low(AUDIO_POWER_CONTROL_PIN);
    gpio_set_pin_output_push_pull(AMP_POWER_PIN);
    gpio_write_pin_high(AMP_POWER_PIN);

    // registered before the split transport starts, so a sync can't arrive with no handler
    transaction_register_rpc(RPC_ID_USER_PIEZO_SYNC, piezo_sync_handler);
}

// both halves chime together whenever the slave connects or reconnects: first contact after either half boots
// (incl. flashing just the master), or the link coming back after the master saw it drop.
// the core's boot-time startup song is disabled in config.h. master only, called from matrix_scan_user().
void piezo_task(void) {
    static bool     master_fresh = true; // master still owes a chime: just booted, or the link dropped
    static uint32_t last_poll    = 0;

    if (!is_transport_connected()) {
        master_fresh = true;
        return;
    }
    if (timer_elapsed32(last_poll) < PIEZO_LINK_POLL_MS) {
        return;
    }
    last_poll = timer_read32();

    const uint8_t request = master_fresh;
    uint8_t       chime   = 0;
    if (transaction_rpc_exec(RPC_ID_USER_PIEZO_SYNC, sizeof(request), &request, sizeof(chime), &chime)) {
        master_fresh = false;
        if (chime) {
            PLAY_SONG(startup_melody);
        }
    }
}
