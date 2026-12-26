// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the input test (input-test.md, phase 2). how input is kept from the mac and the keyboard:
// - keys and encoders: input_test_record, first in pre_process_record_user, takes every record. qmk calls that from
//   action_exec before tap-hold and combos, and encoder map turns come through action_exec too, so nothing (keycodes,
//   layers, tap / holds, combos, macros, haptics, key clicks) sees them. each record is also the test's report: its
//   matrix position, or its encoder and direction
// - trackballs: kb_ball_report_user, from arcboard_mk22.c's per-ball hook, notes the motion and has the keyboard empty
//   the ball's report: no pointer, no scroll, no auto mouse layer
// a press seen in the same ms as another key's, twice for the same pair, marks both suspect: two rows or two columns
// shorted together light two positions for one press. it ends by itself once every input on both halves has
// registered, when any one key is held INPUT_TEST_EXIT_HOLD_MS (one working key is enough to get out), or at a reset;
// then it drops input until every key is up, so qmk sees no release of a press it never had

#include QMK_KEYBOARD_H
#include <stdio.h>
#include <string.h>
#include "matrix.h"
#include "encoder.h"
#include "transactions.h"
#include "print.h"
#include "firmware.h"
#include "input_test.h"
#if defined(STORAGE_EEPROM)
#    include "storage_wipe.h"
#endif
#if defined(STORAGE_ENABLE)
#    include "storage.h"
#    include "storage_fs.h"
#endif

_Static_assert(sizeof(input_test_view_t) == INPUT_TEST_RPC_SIZE, "input_test_view_t isn't INPUT_TEST_RPC_SIZE");
_Static_assert(sizeof(input_test_view_t) <= RPC_M2S_BUFFER_SIZE, "input_test_view_t doesn't fit the split rpc buffer");
_Static_assert(MATRIX_ROWS_PER_HAND == 11 && MATRIX_COLS == 6, "the input test's key indices are laid out for keyboard.json's 11 x 6 per half");
_Static_assert(NUM_ENCODERS_LEFT == 3 && NUM_ENCODERS == 6, "the input test lays out three encoders per half");

#define IT_NONE 0xFF
#define IT_MARKER ((volatile uint32_t *)INPUT_TEST_MARKER_ADDR)
#define IT_MARKER_MAGIC 0x494E5054u // "INPT"
#define IT_SYNC_MIN_MS 30            // master: a change goes to the slave at once, but no more often than this
#define IT_UNTESTED_LISTED 8         // the closing console line names this many untested inputs, then counts the rest

// master: both halves' marks, [0] left, [1] right; state, reason and total are kept the same in both
static input_test_view_t half[2];
static uint16_t          generation;
// master: the key held for the exit, a ball's motion since the test began, a pair of keys seen going down together
static bool     exit_armed;
static keypos_t exit_key;
static uint32_t exit_since, done_at, sent_at;
static int32_t  ball_x[2], ball_y[2];
static uint16_t last_press_time;
static uint8_t  last_press = IT_NONE, pair_a = IT_NONE, pair_b = IT_NONE; // half << 6 | index
static bool     send_pending; // a change, or the end, the slave hasn't had yet
static bool     all_sound;    // every input is in: the duet starts once the slave has been told (or couldn't be)
static bool     first_boot;   // waiting for the file system's mount, to see whether this is the board's first boot

// slave: the master's view of this half
static input_test_view_t          shown;
static volatile input_test_view_t incoming;
static volatile bool              incoming_ready;
static uint32_t                   shown_at;
static bool                       lost;

// a half-local matrix position's input, or IT_NONE for a position with no key (keyboard.json's LAYOUT)
static uint8_t key_index(uint8_t side, uint8_t row, uint8_t col) {
    if (row >= 1 && row <= 4) return INPUT_TEST_KEYS + (4 - row) * MATRIX_COLS + col;
    if (row == 0) return col < 5 ? INPUT_TEST_THUMBS + col : IT_NONE;
    if (row >= 7 && row <= 9) return col == (side == 0 ? 4 : 3) ? INPUT_TEST_PADDLES + row - 7 : IT_NONE;
    if (row == 10) return col < 5 ? INPUT_TEST_DPAD + col : IT_NONE;
    return IT_NONE;
}

// the console's name for an input: matrix inputs with their half-local position, as the self-test's KEYS gives it
static void input_name(uint8_t side, uint8_t index, char *buf, size_t len) {
    static const char *const dpad[]     = {"left", "up", "down", "right", "press"};
    static const char *const encoders[] = {"lower wheel", "upper wheel", "ring"};
    static const char *const ball[]     = {"up", "down", "left", "right"};
    const char *const        name       = side == 0 ? "left" : "right";
    if (index < INPUT_TEST_THUMBS) {
        snprintf(buf, len, "%s key R%uC%u", name, 4 - index / MATRIX_COLS, index % MATRIX_COLS);
    } else if (index < INPUT_TEST_PADDLES) {
        snprintf(buf, len, "%s thumb R0C%u", name, index - INPUT_TEST_THUMBS);
    } else if (index < INPUT_TEST_DPAD) {
        snprintf(buf, len, "%s paddle R%uC%u", name, 7 + index - INPUT_TEST_PADDLES, side == 0 ? 4 : 3);
    } else if (index < INPUT_TEST_ENCODERS) {
        snprintf(buf, len, "%s dpad %s R10C%u", name, dpad[index - INPUT_TEST_DPAD], index - INPUT_TEST_DPAD);
    } else if (index < INPUT_TEST_BALL) {
        const uint8_t e = index - INPUT_TEST_ENCODERS;
        snprintf(buf, len, "%s %s %s", name, encoders[e / 2], e % 2 ? "ccw" : "cw");
    } else {
        snprintf(buf, len, "%s ball %s", name, ball[index - INPUT_TEST_BALL]);
    }
}

static void set_bit(uint8_t *bits, uint8_t index, bool on) {
    if (on) {
        bits[index / 8] |= 1u << (index % 8);
    } else {
        bits[index / 8] &= ~(1u << (index % 8));
    }
}

static void changed(void) {
    generation++;
    send_pending = true;
}

static void set_state(uint8_t state) {
    half[0].state = half[1].state = state;
    changed();
}

// an input registered: lit, counted, and on the console the first time
static void mark(uint8_t side, uint8_t index) {
    if (half[0].state != INPUT_TEST_ON || input_test_bit(half[side].tested, index)) return;
    set_bit(half[side].tested, index, true);
    half[0].total = half[1].total = half[0].total + 1;
    char name[32];
    input_name(side, index, name, sizeof(name));
    xprintf("inputtest: %s, %u/%u\n", name, half[0].total, INPUT_TEST_TOTAL);
    if (half[0].total >= INPUT_TEST_TOTAL) {
        xprintf("inputtest: all %u ok\n", INPUT_TEST_TOTAL);
        done_at   = timer_read32();
        all_sound = true;
        set_state(INPUT_TEST_DONE);
    } else if (input_test_half_count(&half[side]) == INPUT_TEST_PER_HALF) {
        xprintf("inputtest: %s half all ok\n", side == 0 ? "left" : "right");
        if (side == (is_keyboard_left() ? 0 : 1)) input_test_sound(false); // the slave plays its own when its map says so
    }
    changed();
}

// a key going down in the same ms as the last one, twice for the same pair: both marked suspect
static void check_short(uint8_t side, uint8_t index, uint16_t time) {
    const uint8_t key = side << 6 | index;
    if (last_press != IT_NONE && last_press != key && time == last_press_time) {
        const uint8_t a = MIN(key, last_press), b = MAX(key, last_press);
        if (a == pair_a && b == pair_b) {
            if (!input_test_bit(half[a >> 6].suspect, a & 0x3F) || !input_test_bit(half[b >> 6].suspect, b & 0x3F)) {
                set_bit(half[a >> 6].suspect, a & 0x3F, true);
                set_bit(half[b >> 6].suspect, b & 0x3F, true);
                char na[32], nb[32];
                input_name(a >> 6, a & 0x3F, na, sizeof(na));
                input_name(b >> 6, b & 0x3F, nb, sizeof(nb));
                xprintf("inputtest: %s and %s went down together twice: shorted?\n", na, nb);
                changed();
            }
        } else {
            pair_a = a;
            pair_b = b;
        }
    }
    last_press      = key;
    last_press_time = time;
}

void input_test_start(input_test_reason_t reason) {
    if (!is_keyboard_master() || half[0].state == INPUT_TEST_ON || half[0].state == INPUT_TEST_DONE) return;
    memset(half, 0, sizeof(half));
    for (uint8_t i = 0; i < 2; i++) {
        half[i].tag    = INPUT_TEST_RPC_TAG;
        half[i].reason = reason;
    }
    memset(ball_x, 0, sizeof(ball_x));
    memset(ball_y, 0, sizeof(ball_y));
    exit_armed = false;
    all_sound  = false;
    first_boot = false;
    last_press = pair_a = pair_b = IT_NONE;
    clear_keyboard(); // nothing held over into the test: keys, mods, mouse buttons
    set_state(INPUT_TEST_ON);
    xprintf("inputtest: started %s: keys, encoders and balls go nowhere; hold any key %u s to quit\n", reason == INPUT_TEST_FROM_WIPE ? "after a factory wipe" : reason == INPUT_TEST_FROM_FIRST_BOOT ? "on the board's first boot" : "from DIAG", INPUT_TEST_EXIT_HOLD_MS / 1000);
}

// done, quit, or all registered: the closing console line, then input still dropped until every key is up
static void end(void) {
    if (half[0].total < INPUT_TEST_TOTAL) {
        xprintf("inputtest: ended at %u/%u; untested:", half[0].total, INPUT_TEST_TOTAL);
        uint8_t listed = 0;
        for (uint8_t side = 0; side < 2; side++) {
            for (uint8_t i = 0; i < INPUT_TEST_PER_HALF; i++) {
                if (input_test_bit(half[side].tested, i)) continue;
                if (listed++ < IT_UNTESTED_LISTED) {
                    char name[32];
                    input_name(side, i, name, sizeof(name));
                    xprintf("%s %s", listed > 1 ? "," : "", name);
                }
            }
        }
        if (listed > IT_UNTESTED_LISTED) xprintf(" +%u more", listed - IT_UNTESTED_LISTED);
        xprintf("\n");
    }
    exit_armed = false;
    *IT_MARKER    = 0; // a wipe's test is over: the next reset doesn't start it again
    set_state(INPUT_TEST_ENDING);
}

static bool any_key_down(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        if (matrix_get_row(row)) return true;
    }
    return false;
}

void input_test_post_init(void) {
    if (!is_keyboard_master()) return; // the master decides; the slave follows its map
#if defined(STORAGE_EEPROM)
    // ccm ram keeps the marker over a reset but not a power cut: the host's settings write after a wipe reboots the half
    // (bootloader.md), and the test starts again rather than vanishing
    if (storage_wipe_result() == STORAGE_WIPE_DONE) *IT_MARKER = IT_MARKER_MAGIC;
#endif
    if (*IT_MARKER == IT_MARKER_MAGIC) {
        input_test_start(INPUT_TEST_FROM_WIPE);
        return;
    }
#if defined(STORAGE_ENABLE)
    first_boot = true; // the boot count is known once the file thread has mounted, a few seconds in
#endif
}

#if defined(AUDIO_ENABLE)
// piezo.c has it
#else
void input_test_sound(bool all) {}
#endif

// master: a board's first boot starts the test too: the file system's boot 1, a spi flash that was new or wiped
static void first_boot_task(void) {
#if defined(STORAGE_ENABLE)
    if (!first_boot) return;
    const storage_test_t     chip = storage_test_result();
    const storage_fs_state_t fs   = storage_fs_state();
    if (chip == STORAGE_TEST_PENDING || chip == STORAGE_TEST_RUNNING) return; // the chip's own test first
    if (chip == STORAGE_TEST_OK && (fs == STORAGE_FS_OFF || fs == STORAGE_FS_MOUNTING || fs == STORAGE_FS_TESTING)) return;
    first_boot = false;
    if (fs == STORAGE_FS_READY && storage_fs_boots() == 1) input_test_start(INPUT_TEST_FROM_FIRST_BOOT);
#endif
}

bool input_test_record(const keyrecord_t *record) {
    const uint8_t state = half[0].state;
    if (state == INPUT_TEST_OFF) return false;
    if (state == INPUT_TEST_ENDING) return true;
    const keyevent_t e = record->event;
    if (IS_KEYEVENT(e)) {
        const uint8_t side  = e.key.row / MATRIX_ROWS_PER_HAND;
        const uint8_t row   = e.key.row % MATRIX_ROWS_PER_HAND;
        const uint8_t index = key_index(side, row, e.key.col);
        if (e.pressed) {
            exit_armed = true;
            exit_key   = e.key;
            exit_since = timer_read32();
        } else if (exit_armed && e.key.row == exit_key.row && e.key.col == exit_key.col) {
            exit_armed = false;
        }
        if (index == IT_NONE) {
            // the paddles are the only keys that aren't at the same place on both halves (keyboard.json)
            const bool others_paddle = key_index(!side, row, e.key.col) != IT_NONE;
            if (e.pressed) xprintf("inputtest: %s R%uC%u went down, which isn't a key: %s?\n", side == 0 ? "left" : "right", row, e.key.col, others_paddle ? "it's a paddle of the other half's, so is this half's left/right switch on the wrong side" : "a short");
            return true;
        }
        if (input_test_bit(half[side].held, index) != e.pressed) {
            set_bit(half[side].held, index, e.pressed);
            changed();
        }
        if (e.pressed) {
            check_short(side, index, e.time);
            mark(side, index);
        }
    } else if (IS_ENCODEREVENT(e) && e.pressed) {
        const uint8_t side = e.key.col >= NUM_ENCODERS_LEFT;
        const uint8_t enc  = e.key.col - (side ? NUM_ENCODERS_LEFT : 0);
        mark(side, INPUT_TEST_ENCODERS + enc * 2 + (e.type == ENCODER_CCW_EVENT));
    }
    return true;
}

#if defined(POINTING_DEVICE_ENABLE)
// a ball's report before the keyboard applies the layers' settings, at its sensor's cpi: a direction lights once the
// ball has rolled INPUT_TEST_BALL_MM that way, net, so a hand resting on it and wobbling cancels out
bool kb_ball_report_user(kb_ball_t ball, uint16_t cpi, const report_mouse_t *report) {
    const uint8_t state = half[0].state;
    if (state == INPUT_TEST_OFF) return true;
    if (state == INPUT_TEST_ENDING) return false;
    const uint8_t side = ball == KB_BALL_LEFT ? 0 : 1;
    const int32_t need = MAX((int32_t)cpi * INPUT_TEST_BALL_MM * 10 / 254, 1);
    ball_x[side]       = CONSTRAIN(ball_x[side] + report->x, -need, need);
    ball_y[side]       = CONSTRAIN(ball_y[side] + report->y, -need, need);
    if (ball_y[side] <= -need) mark(side, INPUT_TEST_BALL + INPUT_TEST_BALL_UP);
    if (ball_y[side] >= need) mark(side, INPUT_TEST_BALL + INPUT_TEST_BALL_DOWN);
    if (ball_x[side] <= -need) mark(side, INPUT_TEST_BALL + INPUT_TEST_BALL_LEFT);
    if (ball_x[side] >= need) mark(side, INPUT_TEST_BALL + INPUT_TEST_BALL_RIGHT);
    return false;
}
#endif // POINTING_DEVICE_ENABLE

// master: the exit hold, the end after ALL OK, the wait for every key to be up, and the slave's map
static void master_task(void) {
    first_boot_task();
    if (half[0].state == INPUT_TEST_OFF && !send_pending) return; // no timer read while it's off
    const uint32_t now = timer_read32();
    switch (half[0].state) {
        case INPUT_TEST_ON:
        case INPUT_TEST_DONE:
            if ((exit_armed && TIMER_DIFF_32(now, exit_since) >= INPUT_TEST_EXIT_HOLD_MS) || (half[0].state == INPUT_TEST_DONE && TIMER_DIFF_32(now, done_at) >= INPUT_TEST_DONE_MS)) end();
            break;
        case INPUT_TEST_ENDING:
            if (!any_key_down()) {
                memset(half[0].held, 0, sizeof(half[0].held));
                memset(half[1].held, 0, sizeof(half[1].held));
                clear_keyboard();
                set_state(INPUT_TEST_OFF);
            }
            break;
        default:
            break;
    }
    // the slave's half: a change at once (at most every IT_SYNC_MIN_MS), and resent every INPUT_TEST_SYNC_MS while it's on.
    // once it's off, until one send gets through. with the link down rpc_send fails without touching the serial line
    // the end goes at once, so the duet's two voices start together
    const uint32_t since = TIMER_DIFF_32(now, sent_at);
    if ((send_pending && (since >= IT_SYNC_MIN_MS || all_sound)) || (half[0].state != INPUT_TEST_OFF && since >= INPUT_TEST_SYNC_MS)) {
        sent_at = now;
        if (transaction_rpc_send(RPC_ID_USER_FW_SYNC, sizeof(input_test_view_t), &half[is_keyboard_left() ? 1 : 0])) send_pending = false;
        if (all_sound) {
            all_sound = false;
            input_test_sound(true); // the slave started its voice in the same transaction, or isn't there
        }
    }
}

// slave: takes the master's map from the rpc handler; without one for INPUT_TEST_SLAVE_TIMEOUT_MS mid-test, the link's
// down (say so), or the master has reset and the test is over (it's up, but nothing comes)
static void slave_task(void) {
    if (incoming_ready) {
        input_test_view_t next;
        memcpy(&next, (const void *)&incoming, sizeof(next));
        incoming_ready = false;
        if (memcmp(&next, &shown, sizeof(shown)) || lost) generation++;
        // the success sounds: the duet's voice when it's all over, else this half's own when its inputs are all in
        if (next.state == INPUT_TEST_DONE && shown.state != INPUT_TEST_DONE) {
            input_test_sound(true);
        } else if (next.state == INPUT_TEST_ON && input_test_half_count(&next) == INPUT_TEST_PER_HALF && input_test_half_count(&shown) < INPUT_TEST_PER_HALF) {
            input_test_sound(false);
        }
        shown    = next;
        lost     = false;
        shown_at = timer_read32();
        return;
    }
    if (shown.state == INPUT_TEST_OFF || TIMER_DIFF_32(timer_read32(), shown_at) < INPUT_TEST_SLAVE_TIMEOUT_MS) return;
    if (firmware_other_connected()) {
        shown.state = INPUT_TEST_OFF;
        lost        = false;
        generation++;
    } else if (!lost) {
        lost = true;
        generation++;
    }
}

void input_test_task(void) {
    if (is_keyboard_master()) {
        master_task();
    } else {
        slave_task();
    }
}

// slave, on the serial thread mid-transaction: copies the master's map and returns
bool input_test_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len != sizeof(input_test_view_t) || ((const input_test_view_t *)in_data)->tag != INPUT_TEST_RPC_TAG) return false;
    memcpy((void *)&incoming, in_data, sizeof(input_test_view_t));
    incoming_ready = true;
    return true;
}

bool input_test_on(void) {
    return input_test_view()->state != INPUT_TEST_OFF;
}

bool input_test_lost(void) {
    return !is_keyboard_master() && lost;
}

const input_test_view_t *input_test_view(void) {
    return is_keyboard_master() ? &half[is_keyboard_left() ? 0 : 1] : &shown;
}

uint16_t input_test_generation(void) {
    return generation;
}
