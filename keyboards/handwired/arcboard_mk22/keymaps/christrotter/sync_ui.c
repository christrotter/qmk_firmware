// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a host sync on the board (phase 6 of keyboard-files.md). the keyboard's storage code (storage_fs.c) tracks how many
// bytes the sync expects and how many have moved; this turns that into the four fins as a progress bar and the slave's
// message area.
//
// the bar is paced by time as well as bytes, so a sync too quick to watch still shows: the expected time is the larger of
// SYNC_MIN_MS and the bytes at the last sync's speed, each fin gets a quarter of it, and a fin fills only once its time
// has passed and the bytes have reached its quarter. once the data is done, the rest fill by SYNC_MIN_MS alone. the fin being filled blinks; filled fins hold with a mild pulse.
// when it's done all four pulse and fade, then the fins go back to normal; a failure flashes them red.
//
// the master works it out and sends the phase, the fins filled and the fail count in the ui sync; each half times its
// own animation from when the phase changed. while asleep nothing shows (the sleep effect owns the leds, the screen's
// off), but failures still count

#include "sync_ui.h"
#include "lib/lib8tion/lib8tion.h"
#if defined(STORAGE_ENABLE)
#    include "storage_fs.h"
#endif

static sync_ui_state_t state;
static uint32_t        phase_at; // this half's timer when the phase started

// now: the same clock reading the caller measures against, so the phase can't seem to start after "now"
static void set_phase(uint8_t phase, uint32_t now) {
    state.phase = phase;
    state.seq++;
    phase_at = now;
}

sync_ui_state_t sync_ui_state(void) {
    return state;
}

uint8_t sync_ui_fails(void) {
    return state.fails;
}

uint32_t sync_ui_failed_ms(void) {
    return state.phase == SYNC_UI_FAILED ? timer_read32() - phase_at : UINT32_MAX;
}

void sync_ui_set(sync_ui_state_t s) {
    if (s.seq != state.seq) phase_at = timer_read32();
    state = s;
}

#if defined(STORAGE_ENABLE)
// master: follows the storage code's latest sync
static void follow_storage(uint32_t now) {
    static uint8_t  last_id;
    static uint32_t est_ms, speed = SYNC_DEFAULT_BYTES_PER_S;
    static uint32_t ok_at; // when storage said it was done, for the next sync's speed
    static uint8_t  good;  // good syncs in a row
    storage_sync_t  s;
    storage_sync_get(&s);

    if (s.id && s.id != last_id) {
        last_id      = s.id;
        state.filled = 0;
        // the bar runs from SYNC_MIN_MS to SYNC_MAX_MS, whatever the last sync's speed suggests
        est_ms       = MIN(MAX((uint32_t)SYNC_MIN_MS, s.total * 1000 / speed), (uint32_t)SYNC_MAX_MS);
        ok_at        = 0;
        set_phase(SYNC_UI_RUNNING, now);
    }
    switch (state.phase) {
        case SYNC_UI_RUNNING: {
            if (s.result == STORAGE_SYNC_FAILED) {
                if (state.fails < UINT8_MAX) state.fails++;
                good = 0;
                set_phase(SYNC_UI_FAILED, now);
                break;
            }
            const uint32_t elapsed = now - phase_at;
            if (s.result == STORAGE_SYNC_OK && !ok_at) ok_at = now;
            // once the data is done, only SYNC_MIN_MS holds the bar back: est_ms comes from the last sync's speed, and
            // a slow one would otherwise keep a finished sync on the fins for up to SYNC_MAX_MS
            const uint32_t pace     = s.result == STORAGE_SYNC_OK ? (uint32_t)SYNC_MIN_MS : est_ms;
            const uint8_t  by_time  = MIN(4, elapsed * 4 / pace);
            const uint8_t  by_bytes = s.result == STORAGE_SYNC_OK ? 4 : s.total ? s.done * 4 / s.total : 0;
            state.filled            = MIN(by_time, by_bytes);
            if (state.filled == 4) {
                // the speed that sizes the next bar, kept within sensible bounds: one slow sync (resends, a busy chip)
                // would otherwise make every later bar longer and longer
                const uint32_t took = ok_at - phase_at;
                if (s.total && took) speed = MIN(MAX(s.total * 1000 / took, (uint32_t)SYNC_MIN_BYTES_PER_S), (uint32_t)SYNC_MAX_BYTES_PER_S);
                if (++good >= SYNC_CLEAR_AFTER) state.fails = 0;
                set_phase(SYNC_UI_DONE, now);
            }
            break;
        }
        case SYNC_UI_DONE:
            if (now - phase_at >= SYNC_DONE_MS) set_phase(SYNC_UI_IDLE, now);
            break;
        case SYNC_UI_FAILED:
            if (now - phase_at >= SYNC_FAIL_FLASH_MS + SYNC_FAIL_NOTICE_MS) set_phase(SYNC_UI_IDLE, now);
            break;
    }
}
#endif

void sync_ui_task(void) {
#if defined(STORAGE_ENABLE)
    static uint16_t last;
    if (!is_keyboard_master() || timer_elapsed(last) < SYNC_UI_TASK_MS) return;
    last = timer_read();
    follow_storage(timer_read32());
#endif
}

static rgb_t fin_hsv(uint8_t h, uint8_t s, uint8_t v) {
    return hsv_to_rgb((hsv_t){h, s, v});
}

bool sync_ui_fins(rgb_t fins[4]) {
    if (state.phase == SYNC_UI_IDLE) return false;
    static const hsv_t sync = {SYNC_COLOUR}, fail = {SYNC_FAIL_COLOUR};
    const uint32_t     e    = timer_read32() - phase_at;

    switch (state.phase) {
        case SYNC_UI_RUNNING: {
            // filled fins breathe between SYNC_PULSE_MIN and full; the one filling blinks; the rest are dark
            const uint8_t breath = SYNC_PULSE_MIN + scale8(255 - cos8(e * 256 / SYNC_PULSE_MS), 255 - SYNC_PULSE_MIN);
            const bool    lit    = (e / SYNC_BLINK_MS) % 2 == 0;
            for (uint8_t fin = 0; fin < 4; fin++) {
                uint8_t v = 0;
                if (fin < state.filled) {
                    v = scale8(FIN_BRIGHTNESS_SYNC, breath);
                } else if (fin == state.filled && lit) {
                    v = FIN_BRIGHTNESS_SYNC;
                }
                fins[fin] = fin_hsv(sync.h, sync.s, v);
            }
            return true;
        }
        case SYNC_UI_DONE: {
            // two pulses, fading out over SYNC_DONE_MS
            if (e >= SYNC_DONE_MS) return false;
            const uint8_t fade  = 255 - e * 255 / SYNC_DONE_MS;
            const uint8_t pulse = 128 + scale8(255 - cos8(e * 512 / SYNC_DONE_MS), 127);
            const uint8_t v     = scale8(scale8(FIN_BRIGHTNESS_SYNC, fade), pulse);
            for (uint8_t fin = 0; fin < 4; fin++) fins[fin] = fin_hsv(sync.h, sync.s, v);
            return true;
        }
        case SYNC_UI_FAILED: {
            // red, flashing; after SYNC_FAIL_FLASH_MS the fins go back to normal and the message area says so
            if (e >= SYNC_FAIL_FLASH_MS) return false;
            const uint8_t v = (e / SYNC_FAIL_BLINK_MS) % 2 == 0 ? FIN_BRIGHTNESS_SYNC : 0;
            for (uint8_t fin = 0; fin < 4; fin++) fins[fin] = fin_hsv(fail.h, fail.s, v);
            return true;
        }
    }
    return false;
}

const char *sync_ui_message(void) {
    static char buf[16];
    if (state.phase == SYNC_UI_RUNNING) {
        // SYNCING with zero to three dots, cycling. the dots are padded to three with spaces so the message is always
        // the same length: it's centred as a whole, so a growing string would shift the word on every dot
        const uint8_t dots = (timer_read32() / SYNC_DOTS_MS) % 4;
        snprintf(buf, sizeof(buf), "SYNCING%-3.*s", dots, "...");
        return buf;
    }
    if (state.phase == SYNC_UI_FAILED) return "SYNC FAILED";
    if (state.fails) {
        snprintf(buf, sizeof(buf), "SYNCFAILS %u", state.fails);
        return buf;
    }
    return "";
}
