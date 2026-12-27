// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the self-test (input-test.md, phase 1). what each check reads:
// - BALL: qmk's pointing init result. its init already checks the sensor's signature, so nothing is read again: a
//   register read at runtime could knock the sensor out of burst mode (qmk's driver only resets that on a write)
// - HAPTIC: the drv2605l's status register over i2c, its device id in bits 7:5 (its supply stays on after boot)
// - LINK: live, from firmware.c's swap: the other half there and on the same build
// - KEYS: this half's matrix with nothing held. each run waits for every key to be up for SELFTEST_QUIET_MS (the dpad
//   key that started it, the bootmagic key, a resting hand); a position closed through the whole of
//   SELFTEST_KEYS_TIMEOUT_MS is stuck: a stuck switch or a row shorted to a column
// - FLASH: live, storage.c's test at boot (its jedec id, an erase and a write). not run again: the file thread owns the
//   chip by then
// a run repeats HAPTIC and KEYS; BALL and FLASH are the boot's, LINK is always current
//
// after each run the master also prints what both halves' chips say about themselves, a line each that starts with
// "chip:" (print_chips), for finding out why something failed

#include QMK_KEYBOARD_H
#include <stdio.h>
#include <string.h>
#include "matrix.h"
#include "transactions.h"
#include "split_util.h"
#include "print.h"
#include "firmware.h"
#include "selftest.h"
#if defined(STORAGE_ENABLE)
#    include "storage.h"
#endif
#if defined(HAPTIC_ENABLE)
#    include "i2c_master.h"
#    include "drv2605l.h"
#endif
#if defined(POINTING_DEVICE_ENABLE)
#    include "drivers/sensors/pmw3360.h"
#endif

#define SELFTEST_DRV2605L_ID 7 // the status register's bits 7:5 on a drv2605l (ti's datasheet: 3 drv2605, 4 drv2604, 6 drv2604l)
// the status register's flags, and its registers that qmk has no name for (the datasheet's 0x18 to 0x22)
#define DRV2605L_STATUS_OVER_CURRENT 0x01
#define DRV2605L_STATUS_OVER_TEMP 0x02
#define DRV2605L_STATUS_DIAG_FAILED 0x08
#define SELFTEST_DRV2605L_CALIBRATION 0x18 // and the back-emf's after it
#define SELFTEST_DRV2605L_SUPPLY 0x21      // and the resonance period after it
#define SELFTEST_ROW_MASK ((matrix_row_t)((1u << MATRIX_COLS) - 1))

_Static_assert(sizeof(selftest_rpc_t) == SELFTEST_RPC_SIZE, "selftest_rpc_t isn't SELFTEST_RPC_SIZE");
_Static_assert(sizeof(selftest_rpc_t) <= RPC_M2S_BUFFER_SIZE && sizeof(selftest_results_t) <= RPC_S2M_BUFFER_SIZE, "the self-test rpc doesn't fit the split rpc buffers");
_Static_assert(SELFTEST_COUNT <= 8, "the checks don't fit selftest_results_t's arrays as laid out");

static selftest_results_t results;
static volatile selftest_results_t shared; // slave: a copy for the rpc handler, which runs on the serial thread
static uint16_t generation;
static uint32_t booted_at;

// the current run's state
static uint32_t     run_at, quiet_since;
static bool         haptic_pending, keys_pending;
static matrix_row_t always[MATRIX_ROWS_PER_HAND]; // positions closed in every sample since the run began

// master: the other half's, fetched for the console
static selftest_results_t other;
static bool               other_wanted, other_known, was_linked;
static uint32_t           other_polled;

static void start_run(uint8_t run) {
    results.run    = run;
    run_at         = timer_read32();
    quiet_since    = run_at;
    haptic_pending = true;
    keys_pending   = true;
    results.status[SELFTEST_HAPTIC] = SELFTEST_WAIT;
    results.status[SELFTEST_KEYS]   = SELFTEST_WAIT;
    for (uint8_t r = 0; r < MATRIX_ROWS_PER_HAND; r++) always[r] = SELFTEST_ROW_MASK;
    if (is_keyboard_master()) other_wanted = true; // the slave runs it too, from the ui sync
}

// the ball's sensor, at boot only: once qmk reads its motion a register read can knock it out of burst mode (above).
// about 0.8 ms
static void read_ball(void) {
#if defined(POINTING_DEVICE_ENABLE)
    results.chips.ball_id       = pmw33xx_read(0, REG_Product_ID);
    results.chips.ball_inverse  = pmw33xx_read(0, REG_Inverse_Product_ID);
    results.chips.ball_revision = pmw33xx_read(0, REG_Revision_ID);
    results.chips.ball_firmware = pmw33xx_read(0, REG_SROM_ID);
#endif
}

void selftest_post_init(void) {
    booted_at = timer_read32();
    read_ball();
    for (uint8_t i = 0; i < SELFTEST_COUNT; i++) results.status[i] = SELFTEST_WAIT;
    start_run(0);
}

void selftest_request(uint8_t run) {
    if (run != results.run) start_run(run);
}

static void set(uint8_t check, uint8_t status, uint8_t detail) {
    results.status[check] = status;
    results.detail[check] = detail;
}

static void check_ball(void) {
#if defined(POINTING_DEVICE_ENABLE)
    const pointing_device_status_t s = pointing_device_get_status();
    set(SELFTEST_BALL, s == POINTING_DEVICE_STATUS_SUCCESS ? SELFTEST_OK : SELFTEST_FAIL, s);
#else
    set(SELFTEST_BALL, SELFTEST_NONE, 0);
#endif
}

static void check_haptic(void) {
    if (!haptic_pending) return;
    haptic_pending = false;
#if defined(HAPTIC_ENABLE)
    selftest_chips_t *const c      = &results.chips;
    uint8_t                 two[2] = {0};
    c->haptic_status = c->haptic_comp = c->haptic_bemf = c->haptic_supply = c->haptic_period = 0;
    c->haptic_i2c = i2c_read_register(DRV2605L_I2C_ADDRESS << 1, DRV2605L_REG_STATUS, &c->haptic_status, 1, SELFTEST_I2C_TIMEOUT_MS);
    if (c->haptic_i2c != I2C_STATUS_SUCCESS) {
        set(SELFTEST_HAPTIC, SELFTEST_FAIL, 0);
        return; // one timeout is enough
    }
    set(SELFTEST_HAPTIC, (c->haptic_status >> 5) == SELFTEST_DRV2605L_ID ? SELFTEST_OK : SELFTEST_FAIL, c->haptic_status);
    if (i2c_read_register(DRV2605L_I2C_ADDRESS << 1, SELFTEST_DRV2605L_CALIBRATION, two, 2, SELFTEST_I2C_TIMEOUT_MS) == I2C_STATUS_SUCCESS) c->haptic_comp = two[0], c->haptic_bemf = two[1];
    if (i2c_read_register(DRV2605L_I2C_ADDRESS << 1, SELFTEST_DRV2605L_SUPPLY, two, 2, SELFTEST_I2C_TIMEOUT_MS) == I2C_STATUS_SUCCESS) c->haptic_supply = two[0], c->haptic_period = two[1];
#else
    set(SELFTEST_HAPTIC, SELFTEST_NONE, 0);
#endif
}

static void check_link(uint32_t now) {
    const bool       linked = firmware_other_connected();
    const fw_match_t match  = firmware_match();
    if (linked && match == FW_MATCH) {
        set(SELFTEST_LINK, SELFTEST_OK, match);
    } else if (TIMER_DIFF_32(now, booted_at) < SELFTEST_LINK_GRACE_MS || (linked && match == FW_MATCH_UNKNOWN)) {
        set(SELFTEST_LINK, SELFTEST_WAIT, linked ? match : 0); // the link and the crcs take a few seconds after boot
    } else {
        set(SELFTEST_LINK, SELFTEST_FAIL, linked ? match : 0);
    }
}

static void check_keys(uint32_t now) {
    if (!keys_pending) return;
    const uint8_t base = is_keyboard_left() ? 0 : MATRIX_ROWS_PER_HAND;
    bool          any  = false;
    for (uint8_t r = 0; r < MATRIX_ROWS_PER_HAND; r++) {
        const matrix_row_t row = matrix_get_row(base + r) & SELFTEST_ROW_MASK;
        always[r] &= row;
        if (row) any = true;
    }
    if (any) {
        quiet_since = now;
    } else if (TIMER_DIFF_32(now, quiet_since) >= SELFTEST_QUIET_MS) {
        keys_pending = false;
        set(SELFTEST_KEYS, SELFTEST_OK, 0);
        results.keys_more = 0;
        return;
    }
    if (TIMER_DIFF_32(now, run_at) < SELFTEST_KEYS_TIMEOUT_MS) return;
    // held all along: stuck. otherwise keys are still going down now and then, so keep waiting for a quiet spell
    uint8_t stuck = 0, first = 0;
    for (uint8_t r = 0; r < MATRIX_ROWS_PER_HAND; r++) {
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            if (always[r] & ((matrix_row_t)1 << c)) {
                if (!stuck) first = r << 4 | c;
                stuck++;
            }
        }
    }
    if (stuck) {
        keys_pending = false;
        set(SELFTEST_KEYS, SELFTEST_FAIL, first);
        results.keys_more = stuck - 1;
    }
}

static void check_flash(void) {
#if defined(STORAGE_ENABLE)
    const storage_test_t t = storage_test_result();
    set(SELFTEST_FLASH, t == STORAGE_TEST_OK ? SELFTEST_OK : t <= STORAGE_TEST_RUNNING ? SELFTEST_WAIT : SELFTEST_FAIL, t);
    if (t > STORAGE_TEST_RUNNING) {
        const uint32_t id = storage_jedec_id();
        results.chips.flash_id[0]    = id >> 16;
        results.chips.flash_id[1]    = id >> 8;
        results.chips.flash_id[2]    = id;
        results.chips.flash_erase_ms = storage_erase_ms();
    }
#else
    set(SELFTEST_FLASH, SELFTEST_NONE, 0);
#endif
}

static bool results_done(const selftest_results_t *r) {
    for (uint8_t i = 0; i < SELFTEST_COUNT; i++) {
        if (r->status[i] == SELFTEST_WAIT) return false;
    }
    return true;
}

static uint8_t results_fails(const selftest_results_t *r) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < SELFTEST_COUNT; i++) {
        if (r->status[i] == SELFTEST_FAIL) n++;
    }
    return n;
}

const char *selftest_name(uint8_t check) {
    static const char *const names[SELFTEST_COUNT] = {[SELFTEST_BALL] = "BALL", [SELFTEST_HAPTIC] = "HAPTIC", [SELFTEST_LINK] = "LINK", [SELFTEST_KEYS] = "KEYS", [SELFTEST_FLASH] = "FLASH"};
    return check < SELFTEST_COUNT ? names[check] : "?";
}

void selftest_describe(const selftest_results_t *r, uint8_t check, char *buf, size_t len) {
    if (check >= SELFTEST_COUNT) {
        snprintf(buf, len, "?");
        return;
    }
    const uint8_t d = r->detail[check];
    switch (r->status[check]) {
        case SELFTEST_NONE:
            snprintf(buf, len, "--");
            return;
        case SELFTEST_WAIT:
            snprintf(buf, len, check == SELFTEST_KEYS ? "wait: let go" : "wait");
            return;
        case SELFTEST_OK:
            snprintf(buf, len, "ok");
            return;
        default:
            break;
    }
    switch (check) {
        case SELFTEST_BALL:
            snprintf(buf, len, "FAIL init %u", d); // qmk's pointing_device_status_t
            break;
        case SELFTEST_HAPTIC:
            if (d) {
                snprintf(buf, len, "FAIL id %u", d >> 5);
            } else {
                snprintf(buf, len, "FAIL no answer");
            }
            break;
        case SELFTEST_LINK:
            snprintf(buf, len, d == 0 ? "FAIL link down" : "FAIL mismatch");
            break;
        case SELFTEST_KEYS:
            if (r->keys_more) {
                snprintf(buf, len, "FAIL R%uC%u +%u", d >> 4, d & 0x0F, r->keys_more);
            } else {
                snprintf(buf, len, "FAIL R%uC%u", d >> 4, d & 0x0F);
            }
            break;
        default: // SELFTEST_FLASH: storage_test_t
            snprintf(buf, len, "FAIL test %u", d);
            break;
    }
}

// master: what a half's chips say, a line each. the host's log sorts them by the word after the half, and takes one that
// ends in FAULT for a warning (arc-host's console.rs)
static void print_chips(bool left, const selftest_results_t *r) {
    const char *const             half = left ? "left" : "right";
    const selftest_chips_t *const c    = &r->chips;
#if defined(HAPTIC_ENABLE)
    if (c->haptic_i2c != I2C_STATUS_SUCCESS) {
        xprintf("chip: %s haptic: no answer, i2c %s: FAULT\n", half, c->haptic_i2c == I2C_STATUS_TIMEOUT ? "timed out" : "error (nothing there, or the bus is stuck)");
    } else {
        const uint8_t s     = c->haptic_status;
        const bool    fault = (s >> 5) != SELFTEST_DRV2605L_ID || (s & (DRV2605L_STATUS_OVER_CURRENT | DRV2605L_STATUS_OVER_TEMP));
        xprintf("chip: %s haptic: status 0x%02X, id %u (%u is right), over-current %s, too hot %s, calibration %s;", half, s, s >> 5, SELFTEST_DRV2605L_ID, s & DRV2605L_STATUS_OVER_CURRENT ? "YES" : "no", s & DRV2605L_STATUS_OVER_TEMP ? "YES" : "no", s & DRV2605L_STATUS_DIAG_FAILED ? "stopped at start" : "ok"); // keyboard_post_init_kb stops it on purpose, which sets that flag
        // the datasheet's scales: 5.6 V over 255 steps, 98.46 us a step
        xprintf(" calibrated to 0x%02X 0x%02X, supply %u mV, resonance %u us%s\n", c->haptic_comp, c->haptic_bemf, c->haptic_supply * 5600u / 255, c->haptic_period * 9846u / 100, fault ? ": FAULT" : "");
    }
#endif
#if defined(POINTING_DEVICE_ENABLE)
    // the inverse id is there to show a bad line: the two only match if both arrived whole
    xprintf("chip: %s ball: id 0x%02X, inverse 0x%02X, revision 0x%02X, its firmware 0x%02X, qmk's init %u%s\n", half, c->ball_id, c->ball_inverse, c->ball_revision, c->ball_firmware, r->detail[SELFTEST_BALL], (uint8_t)(c->ball_id ^ c->ball_inverse) != 0xFF || r->status[SELFTEST_BALL] == SELFTEST_FAIL ? ": FAULT" : "");
#endif
#if defined(STORAGE_ENABLE)
    xprintf("chip: %s flash: id 0x%02X%02X%02X, boot test %u (%u is right), a sector erased in %u ms%s\n", half, c->flash_id[0], c->flash_id[1], c->flash_id[2], r->detail[SELFTEST_FLASH], STORAGE_TEST_OK, c->flash_erase_ms, r->status[SELFTEST_FLASH] == SELFTEST_FAIL ? ": FAULT" : "");
#endif
}

// master: one line per half on the qmk console, the backup to the screens
static void print_results(bool left, bool usb, const selftest_results_t *r) {
    char text[20];
    xprintf("selftest: %s%s, run %u:", left ? "left" : "right", usb ? " (usb)" : "", r->run);
    for (uint8_t i = 0; i < SELFTEST_COUNT; i++) {
        selftest_describe(r, i, text, sizeof(text));
        xprintf(" %s %s%s", selftest_name(i), text, i + 1 < SELFTEST_COUNT ? "," : "");
    }
    const uint8_t fails = results_fails(r);
    if (fails) {
        xprintf(": %u FAILED\n", fails);
    } else {
        xprintf(": all ok\n");
    }
    print_chips(left, r);
}

// master: the slave's results, asked for until they're from this run and complete, and again whenever the link comes
// back (a half plugged in or rebooted)
static void fetch_other(uint32_t now) {
    const bool linked = firmware_other_connected();
    if (linked && !was_linked) other_wanted = true;
    was_linked = linked;
    if (!other_wanted || !linked || TIMER_DIFF_32(now, other_polled) < SELFTEST_POLL_MS) return;
    other_polled             = now;
    const selftest_rpc_t req = {.tag = SELFTEST_RPC_TAG, .run = results.run};
    selftest_results_t   reply;
    if (!transaction_rpc_exec(RPC_ID_USER_FW_SYNC, sizeof(req), &req, sizeof(reply), &reply)) return;
    // until the slave's first check there's nothing in its copy: no status, not even of the keys, which every half checks.
    // that has run 0 as the boot's has, and would be printed as chips that don't answer
    const bool is_empty = reply.status[SELFTEST_KEYS] == SELFTEST_NONE;
    const bool done     = !is_empty && reply.run == results.run && results_done(&reply);
    if (done && (!other_known || memcmp(&reply, &other, sizeof(other)))) {
        print_results(!is_keyboard_left(), false, &reply);
    }
    other        = reply;
    other_known  = true;
    other_wanted = !done;
}

void selftest_task(void) {
    static uint8_t passes;
    if (++passes < SELFTEST_TASK_PASSES) return; // no timer read on most passes
    passes = 0;

    const selftest_results_t before = results;
    const uint32_t           now    = timer_read32();
    check_ball();
    check_haptic();
    check_link(now);
    check_keys(now);
    check_flash();
    if (memcmp(&before, &results, sizeof(results))) {
        generation++;
        if (is_keyboard_master()) {
            if (results_done(&results)) print_results(is_keyboard_left(), true, &results);
        } else {
            memcpy((void *)&shared, &results, sizeof(results));
        }
    }
    if (is_keyboard_master()) fetch_other(now);
}

// slave, on the serial thread mid-transaction: answers with this half's results as the main loop last left them
bool selftest_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(selftest_rpc_t) || ((const selftest_rpc_t *)in_data)->tag != SELFTEST_RPC_TAG) return false;
    if (out_len == sizeof(selftest_results_t)) memcpy(out_data, (const void *)&shared, sizeof(selftest_results_t));
    return true;
}

const selftest_results_t *selftest_results(void) {
    return &results;
}

uint16_t selftest_generation(void) {
    return generation;
}

uint8_t selftest_fails(void) {
    return results_fails(&results);
}

bool selftest_done(void) {
    return results_done(&results);
}
