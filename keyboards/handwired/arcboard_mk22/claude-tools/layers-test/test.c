// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// tests layer_store.c, layers_slots.c and layers_split.c on a computer, with the keyboard's parts or the pedals'. run.sh
// builds and runs it
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "layers_slots.h"
#include "layers_split.h"

#define CHECK(what, ...)                                      \
    do {                                                      \
        if (!(what)) {                                        \
            printf("FAILED %s:%d: ", __FILE__, __LINE__);      \
            printf(__VA_ARGS__);                              \
            printf("\n");                                     \
            exit(1);                                          \
        }                                                     \
    } while (0)

static uint32_t seed = 1;
static uint32_t rnd(uint32_t below) {
    seed = seed * 1664525 + 1013904223;
    return (seed >> 8) % below;
}

typedef struct {
    uint8_t  cell[2048][LAYER_CELL];
    uint16_t count;
} list_t;

static void add(void *context, const uint8_t *cell) {
    list_t *list = context;
    CHECK(list->count < 2048, "too many cells");
    memcpy(list->cell[list->count++], cell, LAYER_CELL);
}
static list_t list_of(const layer_t *layer, uint8_t number, bool shown) {
    list_t list = {.count = 0};
    layer_each(layer, number, shown, add, &list);
    return list;
}

// every cell that the firmware can take, by trying them all with a value that's right for its kind
static bool good_value(uint8_t *c) {
    layer_t scratch;
    layer_empty(&scratch);
    for (int tries = 0; tries < 400; tries++) {
        const uint32_t v = rnd(4) ? rnd(130) : rnd(65536);
        c[4]             = v >> 8;
        c[5]             = v;
        if (c[1] == CELL_ANIM || c[1] == CELL_LAYER_ANIM) c[4] = rnd(LED_ANIMS_MAX), c[5] = c[1] == CELL_ANIM ? 0 : rnd(8);
        if (c[1] == CELL_LABEL) c[4] = 32 + rnd(95), c[5] = rnd(3) ? 32 + rnd(95) : 0;
        if (c[1] == CELL_ENCODER_TURN) c[4] = 0, c[5] = 1 + rnd(2); // 0 is unset, so a full layer would come out short
        if (layer_take(&scratch, c)) return true;
    }
    return false;
}

static layer_t random_layer(uint32_t density) {
    layer_t layer;
    layer_empty(&layer);
    for (int kind = 0; kind < 256; kind++) {
        for (int index = 0; kind <= 20 && index < 256; index++) {
            for (int sub = 0; sub < 8; sub++) {
                uint8_t c[LAYER_CELL] = {0, kind, index, sub, 0, 0};
                if (kind == CELL_ANIM_FIELD) c[3] = 0;
                if (rnd(100) >= density) continue;
                if (kind == CELL_ANIM_FIELD) {
                    if (sub) continue;
                    for (c[3] = 0; c[3] < ANIM_FIELDS; c[3]++) {
                        if (good_value(c)) layer_take(&layer, c);
                    }
                } else if (kind == CELL_KEY || index < 80) {
                    if (good_value(c)) layer_take(&layer, c);
                }
            }
        }
    }
    return layer;
}

static int order(const void *a, const void *b) {
    return memcmp(a, b, LAYER_CELL);
}

static void test_cells(void) {
    layer_t empty;
    layer_empty(&empty);
    CHECK(list_of(&empty, 0, false).count == 0 && layer_sum(&empty, 3, false) == 0, "an empty layer has cells");
    CHECK(layer_crc(0, "123456789", 9) == 0xCBF43926, "the crc isn't zlib's");
    uint32_t seen = 0;
    uint16_t most = 0, most_shown = 0;
    for (int round = 0; round < 60; round++) {
        const layer_t a      = random_layer(round < 5 ? 100 : 1 + rnd(100));
        const uint8_t number = rnd(8);
        list_t        l = list_of(&a, number, false), sorted = l, shown = list_of(&a, number, LAYERS_SPLIT_SHOWN);
        qsort(sorted.cell, sorted.count, LAYER_CELL, order);
        CHECK(!memcmp(&l, &sorted, sizeof(l)), "the cells aren't in the order of their bytes");
        layer_t b;
        layer_empty(&b);
        for (int i = 0; i < l.count; i++) {
            CHECK(l.cell[i][0] == number && layer_take(&b, l.cell[i]), "a cell that was given isn't taken");
            seen |= 1u << l.cell[i][1];
        }
        const list_t again = list_of(&b, number, false);
        CHECK(!memcmp(&again, &l, sizeof(l)), "there and back changes the cells");
        CHECK(layer_sum(&a, number, false) == layer_crc(0, l.cell, l.count * LAYER_CELL), "the sum isn't the cells' crc");
        CHECK(shown.count <= LAYERS_SPLIT_MAX_CELLS, "%d shown cells don't fit", shown.count);
        if (l.count > most) most = l.count;
        if (shown.count > most_shown) most_shown = shown.count;
    }
    CHECK(most_shown == LAYERS_SPLIT_MAX_CELLS, "at most %d cells go to the other half, room for %d", most_shown, LAYERS_SPLIT_MAX_CELLS);
#ifdef LAYER_PARTS
    // no dpads, encoders or panels
    const uint32_t kinds = 0x1FFFE & ~(1u << CELL_DPAD_LED | 1u << CELL_ENCODER | 1u << CELL_ENCODER_LED | 1u << CELL_PANEL_LED | 1u << CELL_ENCODER_TURN | 1u << CELL_ENCODER_HAPTIC);
#else
    const uint32_t kinds = 0x1FFFE;
#endif
    CHECK(seen == kinds, "kinds left out: %x", seen ^ kinds);
    static const uint8_t bad[][LAYER_CELL] = {
        {0, 0, 0, 0, 0, 0},    {0, 1, LAYER_KEYS, 0, 0, 4}, {0, 2, LAYER_KEY_LEDS, 0, 1, 1}, {0, 3, 8, 0, 1, 1}, {0, 4, 6, 0, 0, 4}, {0, 4, 0, 2, 0, 4},
        {0, 5, 0, 3, 1, 1},    {0, 6, 1, 0, 1, 1},   {0, 7, 4, 0, 65, 65},  {0, 7, 0, 0, 65, 200}, {0, 8, 4, 0, 1, 1},   {0, 9, 0, 0, 32, 0},
        {0, 9, 8, 1, 0, 0},    {0, 9, 6, 2, 0, 0},   {0, 10, 32, 0, 0, 1},  {0, 10, 0, 0, 0, 7},   {0, 10, 0, 1, 0, 0},  {0, 10, 0, 2, 0, 101}, {0, 10, 0, 5, 0, 202}, {0, 10, 0, 6, 0, 0},
        {0, 11, 0, 0, 0, 8},   {0, 12, 0, 0, 0, 3},  {0, 13, 2, 2, 0, 1},   {0, 13, 0, 1, 0, 121}, {0, 13, 0, 6, 0, 121}, {0, 13, 1, 6, 0, 0}, {0, 13, 0, 7, 0, 1}, {0, 14, 5, 0, 0, 0},  {0, 14, 4, 0, 0, 3},
        {0, 15, LAYER_KEYS, 0, 0, 1},  {0, 15, 0, 1, 0, 3},  {0, 16, 0, 2, 0, 1},   {0, 16, 0, 0, 0, 124}, {0, 17, 6, 0, 0, 1},  {0, 17, 0, 1, 0, 1},  {0, 17, 0, 0, 0, 2},
        {0, 18, 0, 0, 0, 0},
    };
    for (size_t i = 0; i < sizeof(bad) / LAYER_CELL; i++) {
        layer_t l;
        layer_empty(&l);
        CHECK(!layer_take(&l, bad[i]), "bad cell %zu was taken", i);
    }
    printf("cells: every kind there and back, %d at most in a layer, %d of them for the other half, %zu bytes in memory\n", most, most_shown, sizeof(layer_t));
}

typedef struct {
    const uint8_t *at;
    size_t         left;
} bytes_t;
static bool read_bytes(void *context, void *into, uint16_t size) {
    bytes_t *b = context;
    if (b->left < size) return false;
    memcpy(into, b->at, size);
    b->at += size;
    b->left -= size;
    return true;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24, p[1] = v >> 16, p[2] = v >> 8, p[3] = v;
}

static bool load(const uint8_t *file, size_t size, uint8_t number, layer_t *layer) {
    layer_file_t f;
    if (size < LAYER_FILE_HEADER || !layer_file_header(file, LAYER_FILE_LAYER, &f)) return false;
    bytes_t b = {file + LAYER_FILE_HEADER, size - LAYER_FILE_HEADER};
    return layer_file_cells(&f, number, read_bytes, &b, layer);
}

static void test_files(void) {
    const layer_t layer = random_layer(60);
    const list_t  l     = list_of(&layer, 4, false);
    static uint8_t file[LAYER_FILE_HEADER + sizeof(l.cell)];
    const size_t   size = LAYER_FILE_HEADER + l.count * LAYER_CELL;
    memcpy(file, "ARCL\1\1", 6);
    file[6] = (l.count * LAYER_CELL) >> 8;
    file[7] = l.count * LAYER_CELL;
    put32(&file[8], 0x12345678);
    put32(&file[12], layer_sum(&layer, 4, false));
    memcpy(&file[LAYER_FILE_HEADER], l.cell, l.count * LAYER_CELL);
    layer_t got;
    CHECK(load(file, size, 4, &got) && layer_sum(&got, 4, false) == layer_sum(&layer, 4, false), "a good file isn't taken");
    CHECK(!load(file, size, 5, &got), "another layer's file is taken");
    for (size_t cut = 0; cut < size; cut++) CHECK(!load(file, cut, 4, &got), "a file cut at %zu is taken", cut);
    for (size_t at = 0; at < size; at++) {
        if (at >= 8 && at < 12) continue; // the layout id is the caller's to check
        for (int bit = 0; bit < 8; bit++) {
            file[at] ^= 1 << bit;
            CHECK(!load(file, size, 4, &got), "a file with bit %d of byte %zu wrong is taken", bit, at);
            file[at] ^= 1 << bit;
        }
    }
    char name[LAYER_FILE_NAME];
    layer_file_name("A Very Long Name, 100% real", name);
    CHECK(strlen(name) == 21 && !strncmp(name, "l-A-Very-Long-Na-", 17), "%s", name);
    uint8_t setup[24];
    for (int i = 0; i < 6; i++) put32(&setup[i * 4], i);
    put32(&setup[8], layer_crc(0, "keycodes", 8));
    uint32_t crc = 0;
    CHECK(layer_setup_find(setup, 24, "keycodes", &crc) && crc == 3 && !layer_setup_find(setup, 24, "other", &crc) && !layer_setup_find(setup, 8, "keycodes", &crc), "the setup's list");
    printf("files: a good one is taken, and none that's cut or has a wrong bit\n");
}

// ---- layers from the computer

static bool    allowed = true;
static bool    may(uint8_t layer, const layer_t *cells) {
    return allowed;
}

static uint8_t set(uint8_t number, uint8_t layer, uint32_t sum, uint32_t layout, uint32_t at) {
    uint8_t p[32] = {[6] = number, [7] = layer};
    put32(&p[8], sum);
    put32(&p[12], layout);
    return layers_slots_set(p, at, 7, 7);
}
static uint8_t done(uint8_t number) {
    const uint8_t p[32] = {[6] = number};
    return layers_slots_done(p, may);
}
static void cells(uint8_t number, const list_t *l, int from) {
    uint8_t p[32] = {[6] = number};
    for (int i = from; i < l->count && i < from + 4; i++) memcpy(&p[8 + p[7]++ * LAYER_CELL], l->cell[i], LAYER_CELL);
    layers_slots_cells(p, 0);
}

static void test_slots(void) {
    const layer_t a = random_layer(60), b = random_layer(60);
    const list_t  la = list_of(&a, 2, false), lb = list_of(&b, 3, false);
    const uint32_t sa = layer_sum(&a, 2, false), sb = layer_sum(&b, 3, false);
    uint8_t        layer;
    CHECK(set(1, 2, sa, 8, 0) == SET_OTHER_FIRMWARE && set(1, 7, sa, 7, 0) == SET_OTHER_FIRMWARE, "another firmware's layer is taken");
    CHECK(done(1) == SET_INCOMPLETE, "a layer that never began is done");
    // two at once, the packets mixed and backwards, some lost and sent again
    CHECK(set(1, 2, sa, 7, 0) == SET_IN_USE && set(2, 3, sb, 7, 0) == SET_IN_USE, "two layers at once");
    for (int i = 0; i < la.count; i += 4) {
        if (i != 8) cells(1, &la, (la.count - 1) / 4 * 4 - i);
    }
    for (int i = 0; i < lb.count; i += 4) cells(2, &lb, i);
    CHECK(done(1) == SET_INCOMPLETE && done(2) == SET_WAITING && done(2) == SET_WAITING, "one has a packet missing");
    for (int i = 0; i < la.count; i += 4) cells(1, &la, i);
    CHECK(done(1) == SET_WAITING && layers_slots_number_waits(1) && layers_slots_layer_waits(3) && !layers_slots_layer_waits(1), "sent again");
    for (int i = 0; i < 2; i++) {
        const layer_t *got = layers_slots_take(&layer);
        CHECK(got && layer_sum(got, layer, false) == (layer == 2 ? sa : sb), "it isn't what was sent");
    }
    CHECK(!layers_slots_waiting() && !layers_slots_take(&layer), "there's one left");
    // a cell for another layer, and a refused one
    set(1, 2, sb, 7, 0), cells(1, &lb, 0);
    CHECK(done(1) == SET_UNKNOWN_CELL, "another layer's cells are taken");
    allowed = false;
    CHECK(set(1, 2, 0, 7, 0) == SET_IN_USE && done(1) == SET_REFUSED && !layers_slots_waiting(), "a refused one is taken");
    allowed = true;
    // every slot waiting for keys: a layer that's there again takes its own, another one finds no room
    for (int i = 0; i < LAYERS_SLOTS; i++) CHECK(set(i + 1, i, 0, 7, 0) == SET_IN_USE && done(i + 1) == SET_WAITING, "an empty layer");
    CHECK(set(9, 6, 0, 7, 0) == SET_BUSY && set(9, 1, 0, 7, 0) == SET_IN_USE, "no room, but for a newer one of the same layer");
    while (layers_slots_take(&layer)) CHECK(layer != 1, "the older one is still there");
    CHECK(done(9) == SET_WAITING && layers_slots_take(&layer) && layer == 1, "the newer one");
    // given up ones go, the oldest first, also when the clock wraps
    CHECK(set(1, 0, sa, 7, 0xFFFFFFF0) == SET_IN_USE && set(2, 3, sb, 7, 5) == SET_IN_USE && set(3, 4, sb, 7, 6) == SET_IN_USE, "three");
    CHECK(set(4, 5, 0, 7, 10) == SET_IN_USE && done(1) == SET_INCOMPLETE && done(4) == SET_WAITING, "a fourth");
    cells(1, &la, 0); // one that's gone
    CHECK(layers_slots_take(&layer) && layer == 5, "the fourth");
    printf("layers from the computer: mixed up, lost, refused and given up, each ends as it should\n");
}

// ---- the two halves

typedef struct {
    void (*init)(const layer_t *, uint8_t);
    void (*changed)(uint8_t);
    void (*task)(uint32_t, layers_split_send_fn);
    void (*receive)(const layers_split_message_t *, layers_split_reply_t *);
    int8_t (*take)(layer_t *);
    layer_t layers[LAYERS_SPLIT_MAX];
} half_t;
static half_t   master, slave;
static uint32_t lost_percent, messages;

static void open_half(half_t *h, const char *dir, const char *name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    CHECK(lib, "%s", dlerror());
    *(void **)&h->init    = dlsym(lib, "layers_split_init");
    *(void **)&h->changed = dlsym(lib, "layers_split_changed");
    *(void **)&h->task    = dlsym(lib, "layers_split_task");
    *(void **)&h->receive = dlsym(lib, "layers_split_receive");
    *(void **)&h->take    = dlsym(lib, "layers_split_take");
}

static bool send(const layers_split_message_t *message, layers_split_reply_t *reply) {
    messages++;
    if (rnd(100) < lost_percent) return false; // it never got there
    slave.receive(message, reply);
    return rnd(100) >= lost_percent; // or the answer was lost
}

static bool same(void) {
    for (int i = 0; i < LAYERS_SPLIT_MAX; i++) {
        if (layer_sum(&master.layers[i], i, LAYERS_SPLIT_SHOWN) != layer_sum(&slave.layers[i], i, LAYERS_SPLIT_SHOWN)) return false;
    }
    return true;
}

static uint32_t now;
static void run(uint32_t ms, bool slow_slave) {
    for (uint32_t end = now + ms; now != end; now++) {
        master.task(now, send);
        if (!slow_slave || now % 40 == 0) slave.take(slave.layers);
    }
}
static uint32_t until_same(uint32_t limit) {
    const uint32_t from = now;
    while (!same()) {
        CHECK(now - from < limit, "the halves still differ after %u ms, with %u%% lost", limit, lost_percent);
        run(1, false);
    }
    return now - from;
}

static void test_split(const char *dir) {
    open_half(&master, dir, "half-a.so");
    open_half(&slave, dir, "half-b.so");
    CHECK(master.init != slave.init, "both halves are the same copy");
    CHECK(sizeof(layers_split_message_t) <= 32 && sizeof(layers_split_reply_t) <= 32, "a message doesn't fit the rpc");
    for (int i = 0; i < LAYERS_SPLIT_MAX; i++) layer_empty(&master.layers[i]), layer_empty(&slave.layers[i]);
    now = 0xFFFFF000; // the clock wraps during the test
    master.init(master.layers, 8);
    slave.init(slave.layers, 8);
    messages = 0;
    run(10000, false);
    CHECK(messages <= 81, "%u messages in 10 s with nothing to send", messages);
    for (int i = 0; i < 8; i++) master.layers[i] = random_layer(100), master.changed(i);
    const uint32_t all = until_same(4000);
    // as an app layer: about 60 cells
    layer_empty(&master.layers[1]);
    for (int i = 0; i < 30 && i < LAYER_KEY_LEDS; i++) master.layers[1].leds[i][0] = i, master.layers[1].leds[i][1] = 200, master.layers[1].led_anims[i] = 0;
    master.changed(1);
    const uint32_t app = until_same(200);
    CHECK(app < 60, "an app layer took %u ms", app);

    uint32_t worst = 0;
    for (int round = 0; round < 400; round++) {
        lost_percent = round % 4 == 0 ? 0 : rnd(40);
        const int changes = 1 + rnd(4);
        for (int i = 0; i < changes; i++) {
            const int l      = rnd(8);
            master.layers[l] = random_layer(rnd(4) ? 5 : 0);
            master.changed(l);
            run(rnd(30), rnd(2));
        }
        if (rnd(8) == 0) { // the other half restarts in the middle of it
            for (int i = 0; i < 8; i++) layer_empty(&slave.layers[i]);
            slave.init(slave.layers, 8);
        }
        if (rnd(8) == 0) { // or this one does
            master.init(master.layers, 8);
        }
        const uint32_t took = until_same(60000);
        if (lost_percent == 0 && took > worst) worst = took;
    }
    printf("halves: 8 full layers in %u ms, an app layer in %u ms; 400 rounds of changes, losses and restarts end the same (%u ms at most with none lost)\n", all, app, worst);
}

int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[2], "name")) {
        char name[LAYER_FILE_NAME];
        layer_file_name(argv[3], name);
        puts(name);
        return 0;
    }
    if (argc >= 5) {
        static uint8_t file[1 << 20];
        FILE          *f = fopen(argv[3], "rb");
        CHECK(f, "can't open %s", argv[3]);
        const size_t size = fread(file, 1, sizeof(file), f);
        fclose(f);
        if (!strcmp(argv[2], "setup")) {
            layer_file_t head;
            uint32_t     crc;
            CHECK(size >= LAYER_FILE_HEADER && layer_file_header(file, LAYER_FILE_SETUP, &head) && LAYER_FILE_HEADER + head.size <= size, "not a setup file");
            CHECK(layer_crc(0, &file[LAYER_FILE_HEADER], head.size) == head.crc, "the setup's crc is wrong");
            CHECK(layer_setup_find(&file[LAYER_FILE_HEADER], head.size, argv[4], &crc), "%s isn't in the setup", argv[4]);
            printf("%08x\n", crc);
            return 0;
        }
        layer_t       layer;
        const uint8_t number = atoi(argv[4]);
        CHECK(load(file, size, number, &layer), "the firmware wouldn't take this file");
        const list_t l = list_of(&layer, number, false);
        for (int i = 0; i < l.count; i++) {
            for (int b = 0; b < LAYER_CELL; b++) printf("%02x", l.cell[i][b]);
            printf("\n");
        }
        return 0;
    }
    test_cells();
    test_files();
    test_slots();
    test_split(argv[1]);
    puts("all passed");
    return 0;
}
