// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the input test's map (keymaps/christrotter/input_map.c): both halves part way, untested, a half done, all done

#include "render.h"
#include "input_test.h"

// what input_test.c and the split would say
static input_test_view_t scene;
static bool              scene_left, scene_master = true, scene_lost, scene_link = true;
bool                     is_keyboard_left(void) { return scene_left; }
bool                     is_keyboard_master(void) { return scene_master; }
bool                     firmware_other_connected(void) { return scene_link; }
bool                     input_test_lost(void) { return scene_lost; }
const input_test_view_t *input_test_view(void) { return &scene; }

#include "input_map.c"

static void set(uint8_t *bits, uint8_t i) { bits[i / 8] |= 1u << (i % 8); }

static void render(const char *name) {
    draw_input_map();
    for (int i = 0; i < 20; i++) input_map_task(); // the cells come a few per frame
    screen_save(name);
}

static void scenes(void) {
    // 1: right half, from DIAG, part way: some registered, one held, one suspect
    memset(&scene, 0, sizeof(scene));
    scene.state  = INPUT_TEST_ON;
    scene.reason = INPUT_TEST_FROM_DIAG;
    for (uint8_t i = 0; i < INPUT_TEST_PER_HALF; i += 2) set(scene.tested, i);
    set(scene.held, 7);
    set(scene.suspect, 9);
    scene_left = false;
    render("1-right-partway");
    // 2: the left half's mirror, the same marks, first boot
    scene.reason = INPUT_TEST_FROM_FIRST_BOOT;
    scene_left   = true;
    render("2-left-partway");
    // 3: right, nothing yet
    memset(&scene, 0, sizeof(scene));
    scene.state  = INPUT_TEST_ON;
    scene.reason = INPUT_TEST_FROM_WIPE;
    scene_left   = false;
    render("3-right-untested");
    // 4: right, this half done
    for (uint8_t i = 0; i < INPUT_TEST_PER_HALF; i++) set(scene.tested, i);
    scene.total = INPUT_TEST_PER_HALF;
    render("4-right-half-ok");
    // 5: all done
    scene.state = INPUT_TEST_DONE;
    scene.total = INPUT_TEST_TOTAL;
    render("5-right-all-ok");
}
