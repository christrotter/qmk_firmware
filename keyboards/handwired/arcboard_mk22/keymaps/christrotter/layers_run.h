// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layers in use, of every kind: filled from the template that's compiled in, then from the keyboard's files and from
// the computer. everything that looks something up in a layer does it here. design and formats: layer-files.md
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "layer_store.h"
#include "keycode_section.h"

// what the keyboard's files are doing, as the computer is told (LAYERS_INFO)
typedef enum {
    LAYERS_NO_FILES,       // no setup: the layers are the template's
    LAYERS_IN_USE,
    LAYERS_WAITING,        // read, waiting for every key to be up
    LAYERS_OTHER_FIRMWARE, // made for firmware with other layers or keycodes
    LAYERS_DAMAGED,        // at least one is missing or unreadable; that layer is the template's
    LAYERS_REFUSED,        // they'd leave no key that is QK_BOOT or reaches _MGMT
    LAYERS_SAFE_START,     // skipped: the safe start key was held at power-up
    LAYERS_WERE_RESET,     // skipped for the keyboard's own layers since LAYERS_RESET
} layers_status_t;

void layers_run_post_init(void);               // both halves, from keyboard_post_init_user
void layers_run_task(void);                    // both halves, every housekeeping pass
void layers_run_receive(const uint8_t *data);  // master: a raw hid packet of type _LAYERS
void layers_run_reset(void);                   // master: LAYERS_RESET

// main loop. a layer; one with everything unset past the last. the half without usb has only what shows
const layer_t *layer_at(uint8_t layer);
// a key or dpad led's hue and sat on a layer, its index in chain order (left half's first) or DPADMAP's
const uint8_t *layer_led(uint8_t layer, bool dpad, uint16_t index);
// a layer's label on the screens, the template's when it has none of its own
const char *layer_label(uint8_t layer);
// a key's place in LAYOUT, 255 for a matrix position with no key
uint8_t layer_key_place(keypos_t key);
// a key led's place in LEDMAP, from its place in the chain
uint8_t layer_led_place(uint16_t chain);
// changes whenever any layer does, so a screen can redraw a label
uint16_t layers_generation(void);
// the files' keycode section, filling *section; NULL when there's none in use (the factory's then counts)
const uint8_t *layers_keycodes(keycode_section_t *section);
