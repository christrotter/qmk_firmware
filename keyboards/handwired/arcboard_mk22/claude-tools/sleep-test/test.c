// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// tests sleep_fade.c on a computer: run.sh
#include <stdio.h>
#include <stdlib.h>
#include "sleep_fade.h"

#define LEDS 133
#define FRAME 16

static uint8_t turns[LEDS], from[LEDS];

#define CHECK(what, ...)                      \
    do {                                      \
        if (!(what)) {                        \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__);              \
            printf("\n");                     \
            exit(1);                          \
        }                                     \
    } while (0)

static sleep_fade_t new_fade(uint16_t replace, uint16_t led, uint16_t wake) {
    for (int i = 0; i < LEDS; i++) turns[i] = i * 255 / (LEDS - 1);
    return (sleep_fade_t){.turns = turns, .from = from, .count = LEDS, .replace_ms = replace, .led_ms = led, .wake_ms = wake};
}

static int count(const sleep_fade_t *f, uint32_t now, int low, int high) {
    int n = 0;
    for (int i = 0; i < LEDS; i++) {
        const uint8_t level = sleep_fade_level(f, i, now);
        n += level >= low && level <= high;
    }
    return n;
}

// runs frames from start for ms: levels only go the way they should, and never by more than step a frame
static void run(sleep_fade_t *f, uint32_t start, uint32_t ms, int step) {
    int last[LEDS];
    for (int i = 0; i < LEDS; i++) last[i] = sleep_fade_level(f, i, start);
    for (uint32_t t = 0; t <= ms; t += FRAME) {
        sleep_fade_step(f, start + t);
        for (int i = 0; i < LEDS; i++) {
            const int level = sleep_fade_level(f, i, start + t), change = level - last[i];
            CHECK(f->asleep ? change <= 0 : change >= 0, "led %d went the wrong way at %u ms", i, t);
            CHECK(abs(change) <= step, "led %d jumped by %d at %u ms", i, change, t);
            last[i] = level;
        }
    }
}

static void falls_asleep_and_wakes(uint32_t start) {
    sleep_fade_t f = new_fade(10000, 2000, 2000);
    CHECK(!sleep_fade_step(&f, start), "it's awake at first");
    sleep_fade_set(&f, true, start);
    CHECK(count(&f, start, 255, 255) == LEDS, "nothing changes at once");
    CHECK(count(&f, start + 5000, 255, 255) > LEDS / 3 && count(&f, start + 5000, 0, 0) > LEDS / 3, "halfway some are replaced and some aren't");
    CHECK(count(&f, start + 5000, 1, 254) > LEDS / 6, "and some are cross-fading");
    CHECK(count(&f, start + 9900, 1, 255) > 0, "the last isn't replaced early");
    run(&f, start, 10000, 4);
    CHECK(!f.changing && count(&f, start + 10000, 0, 0) == LEDS, "all are replaced in time");
    CHECK(sleep_fade_step(&f, start + 10000), "asleep, the normal look isn't what shows");
    sleep_fade_set(&f, false, start + 60000);
    run(&f, start + 60000, 2000, 4);
    CHECK(!sleep_fade_step(&f, start + 62000) && count(&f, start + 62000, 255, 255) == LEDS, "it's awake in time");
}

static void a_change_halfway_carries_on(void) {
    sleep_fade_t f = new_fade(10000, 2000, 2000);
    sleep_fade_set(&f, true, 0);
    run(&f, 0, 5000, 4);
    uint8_t before[LEDS];
    for (int i = 0; i < LEDS; i++) before[i] = sleep_fade_level(&f, i, 5000);
    sleep_fade_set(&f, false, 5000);
    for (int i = 0; i < LEDS; i++) CHECK(sleep_fade_level(&f, i, 5000) == before[i], "led %d jumped on waking", i);
    run(&f, 5000, 1000, 4);
    for (int i = 0; i < LEDS; i++) before[i] = sleep_fade_level(&f, i, 6000);
    sleep_fade_set(&f, true, 6000);
    for (int i = 0; i < LEDS; i++) CHECK(sleep_fade_level(&f, i, 6000) == before[i], "led %d jumped on going back to sleep", i);
    run(&f, 6000, 10000, 4);
    CHECK(count(&f, 16000, 0, 0) == LEDS, "it's asleep after all");
}

static void settings_at_their_ends(void) {
    sleep_fade_t f = new_fade(0, 2000, 0);
    sleep_fade_set(&f, true, 7);
    CHECK(sleep_fade_step(&f, 7) && !f.changing && count(&f, 7, 0, 0) == LEDS, "0 ms falls asleep at once");
    sleep_fade_set(&f, false, 9);
    CHECK(!sleep_fade_step(&f, 9) && count(&f, 9, 255, 255) == LEDS, "0 ms wakes at once");
    f = new_fade(1000, 5000, 65535); // a led's fade longer than all of it
    sleep_fade_set(&f, true, 0);
    run(&f, 0, 1000 + FRAME, 6);
    CHECK(count(&f, 1000 + FRAME, 0, 0) == LEDS, "a led's fade fits in the whole");
    sleep_fade_set(&f, false, 2000);
    run(&f, 2000, 65535 + FRAME, 1);
    CHECK(count(&f, 2000 + 65535 + FRAME, 255, 255) == LEDS, "the longest wake ends");
    f = new_fade(10000, 0, 2000); // no cross-fade: each switches
    sleep_fade_set(&f, true, 0);
    run(&f, 0, 10000, 255);
    CHECK(count(&f, 10000, 0, 0) == LEDS, "without a cross-fade all are replaced");
}

static void it_stays_put(void) { // the clock coming round again
    sleep_fade_t f = new_fade(10000, 2000, 2000);
    sleep_fade_set(&f, true, 100);
    sleep_fade_step(&f, 100 + 10000);
    CHECK(count(&f, 100, 0, 0) == LEDS && sleep_fade_step(&f, 101), "asleep 49 days on, still asleep");
    sleep_fade_set(&f, false, 200);
    sleep_fade_step(&f, 200 + 2000);
    CHECK(!sleep_fade_step(&f, 201) && count(&f, 201, 255, 255) == LEDS, "awake 49 days on, still awake");
}

static void mixes(void) {
    for (int n = 0; n < 256; n++) {
        for (int s = 0; s < 256; s++) {
            CHECK(sleep_fade_mix(n, s, 255) == n && sleep_fade_mix(n, s, 0) == s, "the ends are the looks themselves");
        }
        int last = 0;
        for (int level = 0; level < 256; level++) {
            const int mixed = sleep_fade_mix(n, 0, level);
            CHECK(mixed >= last && mixed - last <= 2, "%d from black jumps by %d at %d", n, mixed - last, level);
            last = mixed;
        }
    }
    CHECK(sleep_fade_mix(255, 255, 128) <= 255 && sleep_fade_mix(200, 60, 128) < 200, "never brighter than the brighter one");
}

int main(void) {
    falls_asleep_and_wakes(0);
    falls_asleep_and_wakes(UINT32_MAX - 3000); // over the clock's end
    a_change_halfway_carries_on();
    settings_at_their_ends();
    it_stays_put();
    mixes();
    printf("ok\n");
}
