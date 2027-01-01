// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// see stuck.h. a hard fault stops the other threads and usb with it, so that's only kept for the next start. interrupts
// left off stop this thread too, and then nothing says anything

#include "quantum.h"
#include <ch.h>
#include <hal.h>
#include <string.h>
#include "usb_main.h"
#include "stuck.h"

#define STUCK_MAGIC 0x53545543u // "STUC"
typedef enum { STUCK_LOOP = 1, STUCK_FAULT } stuck_kind_t;
typedef struct {
    uint32_t magic;
    uint8_t  kind;    // stuck_kind_t
    uint8_t  started; // the main loop had gone round
    uint8_t  count;
    uint8_t  spare;
    uint32_t at_ms;   // since the start
    uint32_t place[STUCK_PLACES];
    uint32_t sum;
} stuck_t;
_Static_assert(STUCK_KEPT_ADDR + sizeof(stuck_t) <= 0x1000FFF4u, "stuck.c's record runs into the markers after it");
#define KEPT ((volatile stuck_t *)STUCK_KEPT_ADDR)

// the program's bounds in flash, and the end of the main loop's stack (chibios's linker scripts)
extern const uint8_t  __flash0_base__[];
extern const uint8_t  __flash0_free__[];
extern const uint32_t __process_stack_end__[];

static THD_WORKING_AREA(stuck_area, STUCK_STACK_SIZE);
static thread_t         *main_thread;
static volatile uint32_t rounds;    // of the main loop. a count, as reading a timer on every pass costs more
static volatile bool     started;   // it has gone round
static volatile uint32_t since_ms;  // since stuck_init, by the thread's own looks: qmk's timer starts over during the start

static uint32_t sum_of(const stuck_t *s) {
    uint32_t sum = STUCK_MAGIC ^ s->at_ms ^ (s->kind | s->started << 8 | s->count << 16);
    for (uint8_t i = 0; i < STUCK_PLACES; i++) sum = (sum << 5 | sum >> 27) ^ s->place[i];
    return sum;
}

static void keep(stuck_t *s) {
    s->magic = STUCK_MAGIC;
    s->sum   = sum_of(s);
    memcpy((void *)KEPT, s, sizeof(*s));
}

static bool kept(stuck_t *s) {
    memcpy(s, (const void *)KEPT, sizeof(*s));
    return s->magic == STUCK_MAGIC && s->count <= STUCK_PLACES && s->sum == sum_of(s);
}

static void find(stuck_t *s, const uint32_t *sp) {
    const bool on_it = sp < __process_stack_end__ && (uint32_t)sp >= 0x20000000u && !((uint32_t)sp & 3);
    s->count         = on_it ? stuck_places(sp, __process_stack_end__, (uint32_t)__flash0_base__, (uint32_t)__flash0_free__, __flash0_base__, s->place) : 0;
}

static void say(const stuck_t *s, const char *when) {
    xprintf("stuck: %s half%s, %s %lu ms after its start, %s, v%s, at", is_keyboard_left() ? "left" : "right", when, s->kind == STUCK_FAULT ? "a hard fault" : "the main loop stopped", s->at_ms, s->started ? "running" : "still starting", ARCBOARD_VERSION);
    for (uint8_t i = 0; i < s->count; i++) xprintf(" 0x%08lX", s->place[i]);
    xprintf("\n");
}

static THD_FUNCTION(stuck_thread, arg) {
    (void)arg;
    chRegSetThreadName("stuck");
    uint32_t seen = 0, alive_at = 0, told_at = 0;
    bool     is_told = false;
    while (true) {
        chThdSleepMilliseconds(STUCK_LOOK_MS);
        since_ms += STUCK_LOOK_MS;
        // qmk's main loop waits on purpose while the computer sleeps
        if (rounds != seen || USB_DRIVER.state == USB_SUSPENDED) {
            seen     = rounds;
            alive_at = since_ms;
            is_told  = false;
            continue;
        }
        if (since_ms - alive_at < STUCK_MS || (is_told && since_ms - told_at < STUCK_AGAIN_MS)) continue;
        stuck_t s = {.kind = STUCK_LOOP, .started = started, .at_ms = alive_at};
        find(&s, (const uint32_t *)main_thread->ctx.sp); // it isn't running now: this thread is
        keep(&s);
        is_told = true;
        told_at = since_ms;
        say(&s, "");
#if defined(CONSOLE_ENABLE)
        void console_task(void);
        console_task(); // the main loop's, which sends what's left of a line
#endif
    }
}

void stuck_init(void) {
    main_thread = chThdGetSelfX();
    chThdCreateStatic(stuck_area, sizeof(stuck_area), HIGHPRIO, stuck_thread, NULL);
}

void stuck_alive(void) {
    rounds++;
}

void stuck_task(void) {
    static bool is_done;
    stuck_alive();
    started = true;
#if defined(STUCK_TEST)
    static bool is_tested;
    if (!is_tested && since_ms > 30000) {
        is_tested = true;
        wait_ms(12000);
    }
#endif
    if (is_done || since_ms < STUCK_TELL_MS) return;
    if (!is_keyboard_master()) return; // its text goes nowhere: kept until this half has the cable
    is_done = true;
    stuck_t s;
    if (!kept(&s)) return;
    KEPT->magic = 0;
    say(&s, ", before the last reset");
}

// a hard fault: keeps where it was, then stops, as chibios's own handler does
__attribute__((used, noreturn)) void stuck_fault(const uint32_t *frame) {
    stuck_t s = {.kind = STUCK_FAULT, .started = started, .at_ms = since_ms, .count = 2, .place = {frame[6], frame[5] & ~1u}}; // its pc and lr
    keep(&s);
    while (true) {
    }
}

__attribute__((naked)) void HardFault_Handler(void) {
    __asm volatile("tst lr, #4\n ite eq\n mrseq r0, msp\n mrsne r0, psp\n b stuck_fault\n");
}
