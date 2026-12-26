// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// tests pedal_layers.c on a computer: both feet, with the split link, the eeprom, the pedals and the computer made up.
// run.sh builds and runs it. the shared code has tests of its own, in the mk22's claude-tools/layers-test
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "quantum.h"
#include "foot.h"
#include "../../../arcboard_mk22/keymaps/christrotter/layers_slots.h"

#define CHECK(what, ...)                                      \
    do {                                                      \
        if (!(what)) {                                        \
            printf("FAILED %s:%d: ", __FILE__, __LINE__);     \
            printf(__VA_ARGS__);                              \
            printf("\n");                                     \
            exit(1);                                          \
        }                                                     \
    } while (0)

typedef struct {
    foot_t foot;
    void  *lib;
    void (*is)(foot_t *);
    void (*init)(void);
    void (*task)(void);
    void (*receive)(const uint8_t *);
    const uint8_t *(*led)(uint8_t, uint8_t);
    const uint8_t *(*colour)(uint8_t);
    const led_anim_t *(*led_anim)(uint8_t, uint8_t);
    const led_anim_t *(*anim)(uint8_t, uint8_t);
    uint16_t (*keycode)(uint8_t, keypos_t);
    uint32_t        *state;
    slave_callback_t handler;
} side_t;

static side_t      left = {.foot.left = true}, right;
static side_t     *master, *starting;
static uint32_t    now;
static uint8_t     answer[32];
static bool        answered;
static const char *dir;
static int         copies;

static side_t *other(const side_t *side) {
    return side == &left ? &right : &left;
}

static void reply(const uint8_t *data) {
    memcpy(answer, data, 32);
    answered = true;
}
static void listen(slave_callback_t callback) {
    starting->handler = callback;
}
static bool ask(uint8_t out_len, const void *out, uint8_t in_len, void *in) {
    other(master)->handler(out_len, out, in_len, in);
    return true;
}

// power-up: the code starts with fresh memory, and only the eeprom stays
static void start(side_t *side, bool is_master) {
    char command[2100], path[1024];
    if (side->lib) dlclose(side->lib);
    snprintf(path, sizeof(path), "%s/foot-%d.so", dir, ++copies);
    snprintf(command, sizeof(command), "cp '%s/foot.so' '%s'", dir, path);
    CHECK(system(command) == 0, "no copy of the foot");
    side->lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    CHECK(side->lib, "%s", dlerror());
    remove(path);
    *(void **)&side->is       = dlsym(side->lib, "foot_is");
    *(void **)&side->init     = dlsym(side->lib, "pedal_layers_post_init");
    *(void **)&side->task     = dlsym(side->lib, "pedal_layers_task");
    *(void **)&side->receive  = dlsym(side->lib, "pedal_layers_receive");
    *(void **)&side->led      = dlsym(side->lib, "pedal_layer_led");
    *(void **)&side->colour   = dlsym(side->lib, "pedal_layer_colour");
    *(void **)&side->led_anim = dlsym(side->lib, "pedal_layer_led_anim");
    *(void **)&side->anim     = dlsym(side->lib, "pedal_layer_anim");
    *(void **)&side->keycode  = dlsym(side->lib, "keymap_key_to_keycode");
    side->state               = dlsym(side->lib, "layer_state");
    side->foot.master         = is_master;
    side->foot.now            = &now;
    side->foot.reply          = reply;
    side->foot.listen         = listen;
    side->foot.ask            = ask;
    side->is(&side->foot);
    starting = side;
    side->init();
}
static void plug_in(side_t *side) {
    master = side;
    start(other(side), false);
    start(side, true);
}
static void run(uint32_t ms) {
    while (ms--) {
        now++;
        for (int i = 0; i < 2; i++) left.task(), right.task();
    }
}

// ---- the computer

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24, p[1] = v >> 16, p[2] = v >> 8, p[3] = v;
}
static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static const uint8_t *request(uint8_t sub, const uint8_t *payload, int size) {
    uint8_t packet[32] = {0xBA, 0xCE, 0x10, sub, 12, 34};
    memcpy(&packet[6], payload, size);
    answered = false;
    master->receive(packet);
    CHECK(!answered || (answer[2] == 0x10 && answer[3] == sub && answer[4] == 12 && answer[5] == 34), "an answer to something else");
    return answered ? answer : NULL;
}
static const uint8_t *request1(uint8_t sub, uint8_t value) {
    return request(sub, &value, 1);
}

typedef struct {
    uint8_t  cells[400][LAYER_CELL];
    uint16_t count;
} list_t;
static void add(void *context, const uint8_t *cell) {
    list_t *l = context;
    memcpy(l->cells[l->count++], cell, LAYER_CELL);
}
static uint8_t set(uint8_t layer, const layer_t *to) {
    static uint8_t number;
    list_t         l           = {.count = 0};
    uint8_t        payload[26] = {++number, layer};
    layer_each(to, layer, false, add, &l);
    put32(&payload[2], layer_sum(to, layer, false));
    put32(&payload[6], get32(&request(LAYERS_INFO, NULL, 0)[8]));
    const uint8_t begun = request(LAYERS_SET, payload, 10)[6];
    if (begun != SET_IN_USE) return begun;
    for (int i = 0; i < l.count; i += 4) {
        payload[1] = MIN(4, l.count - i);
        memcpy(&payload[2], l.cells[i], payload[1] * LAYER_CELL);
        CHECK(!request(LAYERS_CELLS, payload, 26), "cells have no answer");
    }
    return request1(LAYERS_DONE, number)[6];
}
static uint32_t sum_of(uint8_t layer) {
    return get32(&request1(LAYERS_STATE, layer)[9]);
}

static layer_t made_up(uint8_t seed, int animations) {
    layer_t l;
    layer_empty(&l);
    for (int i = 0; i < 8; i++) {
        l.keys[i]    = KC_A + (seed + i) % 26;
        l.leds[i][0] = seed * 10 + i, l.leds[i][1] = 200;
        l.led_anims[i] = animations ? i % animations : LED_ANIM_NONE;
    }
    for (int i = 0; i < animations; i++) l.anims[i] = (led_anim_t){.effect = 1 + i % 5, .depth = 50, .period = 1000 + seed};
    l.colour[0] = seed, l.colour[1] = 99;
    if (animations) l.layer_anim = 0, l.layer_anim_targets = LED_ANIM_TARGET_FIN;
    return l;
}
static bool shows(const side_t *side, uint8_t layer, const layer_t *l) {
    for (uint8_t i = 0; i < 8; i++) {
        const led_anim_t *anim = side->led_anim(layer, i);
        const keypos_t    key  = {.row = i / 4, .col = i % 4};
        if (memcmp(side->led(layer, i), l->leds[i], 2) || side->keycode(layer, key) != l->keys[i]) return false;
        if (l->led_anims[i] == LED_ANIM_NONE ? anim != NULL : !anim || anim->period != l->anims[l->led_anims[i]].period) return false;
    }
    return !memcmp(side->colour(layer), l->colour, 2) && (side->anim(layer, LED_ANIM_TARGET_FIN) != NULL) == (l->layer_anim != LED_ANIM_NONE) &&
           side->anim(layer, LED_ANIM_TARGET_LEDS) == NULL;
}

int main(int argc, char **argv) {
    dir = argv[1];
    // new pedals, or ones with 1.8.0's block: the template's layers
    memcpy(left.foot.eeprom, "PL\2\7", 4);
    plug_in(&left);
    run(50);
    const uint8_t *info = request(LAYERS_INFO, NULL, 0);
    CHECK(info[6] == LAYERS_FORMAT && info[7] == 3 && info[12] == PEDAL_LAYER_COUNT, "the info of an older block");
    CHECK(request1(LAYERS_NAME, 1)[8] == 1 && !strcmp((char *)&answer[10], "_APP"), "the app layers' place");
    CHECK(!strcmp((char *)&request1(LAYERS_KEYCODE, 0)[10], "KC_KB_DRAGSCROLL") && answer[7] == 3, "the pedals' own keycodes");
    CHECK(left.keycode(_QWERTY, (keypos_t){0}) == MS_BTN1 && left.led(_QWERTY, 1)[1] == 255 && left.colour(_NAV)[0] == 64, "the template");
    CHECK(left.keycode(_NAV, (keypos_t){0}) == KC_TRNS && left.led(_NAV, 0)[0] == 255, "a layer with nothing of its own");

    // the computer's layers, on both feet, and kept
    layer_t want[PEDAL_LAYER_COUNT];
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
        want[l] = made_up(l + 1, l % 3);
        if (l != _APP) CHECK(set(l, &want[l]) == SET_IN_USE, "layer %d isn't taken", l);
    }
    run(3000);
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
        if (l != _APP) CHECK(shows(&left, l, &want[l]) && shows(&right, l, &want[l]) && sum_of(l) == layer_sum(&want[l], l, false), "layer %d", l);
    }
    CHECK(request(LAYERS_INFO, NULL, 0)[7] == 1, "they aren't kept");
    for (int turn = 0; turn < 2; turn++) { // with the cable on either foot, and no computer
        plug_in(turn ? &left : &right);
        for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
            if (l != _APP) CHECK(shows(&left, l, &want[l]) && shows(&right, l, &want[l]), "layer %d is gone after a power-up", l);
        }
        run(100);
    }

    // an app's layer: on while it has anything, not while a pedal is down, and not kept
    left.foot.down[1] = 2;
    CHECK(set(_APP, &want[_APP]) == SET_WAITING && request1(LAYERS_STATE, _APP)[8] == 1 && !(*left.state >> _APP & 1), "it doesn't wait for a pedal");
    run(20);
    CHECK(!shows(&left, _APP, &want[_APP]), "it doesn't wait for long");
    left.foot.down[1] = 0;
    run(60);
    CHECK((*left.state >> _APP & 1) && shows(&left, _APP, &want[_APP]) && shows(&right, _APP, &want[_APP]), "an app's layer");
    run(3000);
    layer_t none;
    layer_empty(&none);
    CHECK(set(_APP, &none) == SET_IN_USE && !(*left.state >> _APP & 1) && sum_of(_APP) == 0, "without an app");
    set(_APP, &want[_APP]);
    run(3000);
    plug_in(&left);
    CHECK(sum_of(_APP) == 0 && !(*left.state >> _APP & 1), "an app's layer is kept");

    // what the bottom layer leaves out is the template's
    CHECK(set(_QWERTY, &none) == SET_IN_USE && left.keycode(_QWERTY, (keypos_t){0}) == MS_BTN1 && left.led(_QWERTY, 0)[0] == 21, "an empty bottom layer");
    set(_QWERTY, &want[_QWERTY]);
    run(3000);

    // power that goes at every piece of a write: the layers from before, the new ones, or the template's. the computer or
    // the other foot puts it right
    foot_t        before = left.foot;
    const layer_t new    = made_up(77, 3);
    int           whole = 0, template = 0;
    CHECK(set(_NAV, &new) == SET_IN_USE, "a new one");
    now += 1000; // it's kept from here on
    for (int pieces = 0; pieces < 2048 / 8; pieces++) {
        left.task();
        const foot_t at = left.foot;
        side_t       cut = {.foot = at};
        start(&cut, true);
        if (shows(&cut, _NAV, &new)) {
            whole++;
        } else if (!shows(&cut, _NAV, &want[_NAV])) {
            CHECK(cut.keycode(_NAV, (keypos_t){0}) == KC_TRNS && cut.keycode(_QWERTY, (keypos_t){0}) == MS_BTN1, "neither the old, the new nor the template's");
            template++;
        }
        dlclose(cut.lib);
    }
    CHECK(whole > 0 && template > 0 && memcmp(before.eeprom, left.foot.eeprom, 2048), "it was never cut: %d, %d", whole, template);
    left.foot.eeprom[100] ^= 4; // the left foot's are damaged, and the cable is on the right one
    run(3000);
    plug_in(&right);
    run(1000);
    CHECK(shows(&left, _NAV, &new) && shows(&left, _MGMT, &want[_MGMT]), "the other foot doesn't put it right");
    run(3000);

    // more than there's room for: used, but not kept
    for (uint8_t l = 0; l < PEDAL_LAYER_COUNT; l++) {
        const layer_t big = made_up(l, 32);
        if (l != _APP) CHECK(set(l, &big) == SET_IN_USE, "a big layer");
    }
    freopen("/dev/null", "w", stderr); // it says so on the console
    run(3000);
    plug_in(&left);
    CHECK(shows(&left, _NAV, &new), "the last that fitted aren't there");

    // safe start: the template's, whatever is kept or sent
    left.foot.down[0] = 8;
    plug_in(&left);
    left.foot.down[0] = 0;
    CHECK(request(LAYERS_INFO, NULL, 0)[7] == 6 && set(_NAV, &new) == SET_REFUSED && left.keycode(_NAV, (keypos_t){0}) == KC_TRNS, "safe start");
    run(3000);
    plug_in(&left);
    run(3000);
    CHECK(shows(&left, _NAV, &new) && shows(&right, _NAV, &new), "after a safe start");
    // only the computer is listened to
    uint8_t relayed[32] = {0xF0, 0x03, 0x10, LAYERS_INFO};
    answered            = false;
    left.receive(relayed);
    CHECK(!answered, "the keyboard's packets are answered");
    printf("the pedals' layers: sent, shared, kept and cut off (%d times the template's until they're put right), app layers, safe start\nall passed\n", template);
    return 0;
}
