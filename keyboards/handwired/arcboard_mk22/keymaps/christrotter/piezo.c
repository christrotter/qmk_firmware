// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "split_util.h"
#include "transactions.h"
#include "piezo_songs.h"

#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#endif

#ifndef PIEZO_LINK_POLL_MS
#    define PIEZO_LINK_POLL_MS 250 // how often the master checks in with the slave; bounds the chime's delay after a reconnect
#endif
#ifndef PIEZO_CHIME_LEAD_MS
#    define PIEZO_CHIME_LEAD_MS 20 // reconnect chimes start this long after the master asks, so both halves start together
#endif

// the startup chime is a two-part harmony: the master plays the melody and the slave the harmony, both started by the
// same sync. the songs live in piezo_songs.h (pick one with PIEZO_STARTUP_CHIME); see songs.md
static float startup_melody[][2]  = SONG(PIEZO_VOICE(PIEZO_STARTUP_CHIME, MELODY));
static float startup_harmony[][2] = SONG(PIEZO_VOICE(PIEZO_STARTUP_CHIME, HARMONY));

// the input test's success sounds (input_test.c): a half's inputs all registered, played alone on that half; then
// every input on both, a duet the master starts once the slave has heard it's over
static float input_ok_half[][2]         = SONG(INPUT_OK_HALF_MELODY);
static float input_ok_all_melody[][2]   = SONG(INPUT_OK_ALL_MELODY);
static float input_ok_all_harmony[][2]  = SONG(INPUT_OK_ALL_HARMONY);

void input_test_sound(bool all) {
    if (!all) {
        PLAY_SONG(input_ok_half);
    } else if (is_keyboard_master()) {
        PLAY_SONG(input_ok_all_melody);
    } else {
        PLAY_SONG(input_ok_all_harmony);
    }
}

typedef struct __attribute__((packed)) {
    bool     fresh; // the master owes a chime
    uint16_t delay; // ms from this message until both halves start the chime
} piezo_sync_t;

// slave: still owes a chime since it booted. a cable re-plug power-cycles it, so this catches reconnects of any length
static bool slave_fresh = true;

// this half plays its voice at chime_at. each half times the delay from its own end of the same sync, so they start
// within the sync's transfer time of each other. the slave's are set on the serial thread
static volatile bool     chime_due;
static volatile uint32_t chime_at;

// runs on the slave's split transport thread, so it only schedules the chime for piezo_task. replies whether it will
// chime, so the master can join in
static void piezo_sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(piezo_sync_t)) {
        return;
    }
    const piezo_sync_t *request = in_data;
    const bool          chime   = request->fresh || slave_fresh;
    slave_fresh                 = false;
    if (chime) {
        chime_at  = timer_read32() + request->delay;
        chime_due = true;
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
// (incl. flashing just the master), or the link coming back after the master saw it drop. at boot the chime is timed
// for the shared start of ui.c's startup sequence, so it lands with the startup screen and lights.
// the core's boot-time startup song is disabled in config.h. both halves, from matrix_scan_user / matrix_slave_scan_user;
// only the master polls
void piezo_task(void) {
    static bool     master_fresh = true; // master still owes a chime: just booted, or the link dropped
    static bool     polled       = false; // since master_fresh was last set, so the first poll isn't held back
    static uint32_t last_poll    = 0;

    if (chime_due && (int32_t)(timer_read32() - chime_at) >= 0) {
        chime_due = false;
        if (is_keyboard_master()) {
            PLAY_SONG(startup_melody);
        } else {
            PLAY_SONG(startup_harmony);
        }
    }
    if (!is_keyboard_master()) {
        return;
    }
#if defined(QUANTUM_PAINTER_ENABLE)
    // booted without the slave: the melody alone, with the solo startup. master_fresh stays set, so both halves still
    // chime when the slave connects
    static bool solo_chimed = false;
    if (!solo_chimed && ui_startup_alone()) {
        solo_chimed = true;
        PLAY_SONG(startup_melody);
    }
#endif
    if (!is_transport_connected()) {
        master_fresh = true;
        polled       = false;
        return;
    }
    uint16_t delay = PIEZO_CHIME_LEAD_MS;
#if defined(QUANTUM_PAINTER_ENABLE)
    const uint16_t startup_in = ui_startup_in();
    if (master_fresh && startup_in == UI_STARTUP_UNKNOWN) {
        return; // boot: wait for the shared start time, which ui.c picks once the link is up
    }
    if (startup_in != 0 && startup_in != UI_STARTUP_UNKNOWN) {
        delay = startup_in; // still before the shared start, so the chime joins it
    }
#endif
    if (polled && timer_elapsed32(last_poll) < PIEZO_LINK_POLL_MS) {
        return;
    }
    polled    = true;
    last_poll = timer_read32();

    const piezo_sync_t request = {.fresh = master_fresh, .delay = delay};
    uint8_t chime = 0;
    if (transaction_rpc_exec(RPC_ID_USER_PIEZO_SYNC, sizeof(request), &request, sizeof(chime), &chime)) {
        master_fresh = false;
        if (chime) {
            chime_at  = last_poll + request.delay;
            chime_due = true;
        }
    }
}
