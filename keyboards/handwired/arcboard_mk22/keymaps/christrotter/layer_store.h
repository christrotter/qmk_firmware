// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// one layer, of any kind, and its two other forms: a list of cells (what files and packets carry) and a file
// (layer-files.md). the pedals are built with it too (arcpedals_mk2's pedal_layers.c). plain c with no qmk in it:
// claude-tools/layers-test runs it on a computer
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "layer_fields.h"

#ifdef LAYER_PARTS // another board's header, with its numbers of these: the pedals' pedal_parts.h
#    include LAYER_PARTS
#else
// this board's parts, checked against qmk's own numbers in layers_run.c
#    define LAYER_KEYS 74     // LAYOUT's places
#    define LAYER_KEY_LEDS 58 // LEDMAP's places
#    define LAYER_DPAD_LEDS 8
#    define LAYER_ENCODERS 6
#    define LAYER_PANEL_LEDS 4 // half * 2 + PANEL_*
#endif
#define LAYER_LABEL_LEN 8
#define LAYER_HAPTIC_FIELDS 5 // enum haptic_device's effects, then when keys buzz
#define LAYER_HAPTIC_WHEN 4
#define LAYER_HAPTIC_EFFECTS 124 // the drv2605l's, 0 (off) to 123
#define LAYER_KEY_UNSET 1        // KC_TRNS

// a cell: layer, kind, index, sub, and a value of two bytes, high first
#define LAYER_CELL 6
enum {
    CELL_KEY = 1,         // index the LAYOUT place; the keycode
    CELL_LED = 2,         // index the LEDMAP place; hue, sat
    CELL_DPAD_LED = 3,
    CELL_ENCODER = 4,     // sub 0 ccw, 1 cw; the keycode
    CELL_ENCODER_LED = 5, // sub ENCODER_LED_*
    CELL_COLOUR = 6,      // the layer's own, for the fin and wled
    CELL_LABEL = 7,       // index n: characters 2n and 2n + 1, 0 past the end
    CELL_PANEL_LED = 8,
    CELL_ANIM = 9,        // sub 0 a key led, 1 a dpad led, 2 an encoder; the table's entry, 0
    CELL_ANIM_FIELD = 10, // index the table's entry, sub ANIM_*
    CELL_LAYER_ANIM = 11, // the table's entry, LED_ANIM_TARGET_*s
    CELL_ENCODER_TURN = 12, // 0, LED_ANIM_TURN_*
    CELL_TRACKBALL = 13,    // index TB_RIGHT, TB_LEFT or TB_AUTOMOUSE, sub its field
    CELL_LAYER_HAPTIC = 14, // index the haptic field
    CELL_KEY_HAPTIC = 15,   // index the LAYOUT place, sub HAPTIC_CELL_*
    CELL_ENCODER_HAPTIC = 16, // sub 0 ccw, 1 cw
    CELL_ENCODER_VOLUME = 17, // 6.5.x's way to show the computer's volume, now LED_ANIM_VOLUME. a file with it is still read, and it does nothing
};
enum { ANIM_EFFECT, ANIM_PERIOD, ANIM_DEPTH, ANIM_COLOUR, ANIM_COLOUR2, ANIM_FLAGS, ANIM_REST, ANIM_FIELDS }; // ANIM_REST is left out when it's 0

// a layer. each field has a value that means it's left to the layers below
typedef struct {
    uint16_t   keys[LAYER_KEYS];            // LAYER_KEY_UNSET
    uint16_t   encoders[LAYER_ENCODERS][2]; // ccw, cw; LAYER_KEY_UNSET
    uint16_t   trackball[TB_FIELDS];        // TB_UNSET
    led_anim_t anims[LED_ANIMS_MAX];        // effect 0: no such entry
    uint8_t    leds[LAYER_KEY_LEDS][2];     // hue, sat, as every led below: 255, 255 unset; 254, 255 off; 0, 0 the base effect
    uint8_t    dpad_leds[LAYER_DPAD_LEDS][2];
    uint8_t    encoder_leds[LAYER_ENCODERS][ENCODER_LEDS][2];
    uint8_t    panel_leds[LAYER_PANEL_LEDS][2];
    uint8_t    led_anims[LAYER_KEY_LEDS]; // an entry of anims, or LED_ANIM_NONE
    uint8_t    dpad_anims[LAYER_DPAD_LEDS];
    uint8_t    encoder_anims[LAYER_ENCODERS];
    uint8_t    encoder_turns[LAYER_ENCODERS]; // 0
    uint8_t    layer_anim, layer_anim_targets; // LED_ANIM_NONE
    uint8_t    haptics[LAYER_HAPTIC_FIELDS];   // HAPTIC_NONE, as the two below
    uint8_t    key_haptics[LAYER_KEYS][HAPTIC_CELL_FIELDS];
    uint8_t    encoder_haptics[LAYER_ENCODERS][2];
    uint8_t    colour[2];                  // 255, 255
    char       label[LAYER_LABEL_LEN + 1]; // empty
} layer_t;

uint32_t layer_crc(uint32_t crc, const void *data, size_t size); // crc-32 as zlib's: 0 to start with

void layer_empty(layer_t *layer); // everything unset
// one cell into the layer; its first byte, which layer it's for, is the caller's to check. false if this firmware has
// no such cell
bool layer_take(layer_t *layer, const uint8_t *cell);
// the layer's cells in the order files and packets have them (by their bytes), leaving out what's unset. shown: only
// those that the half without usb needs, as they're what it shows
typedef void (*layer_cell_fn)(void *context, const uint8_t *cell);
void layer_each(const layer_t *layer, uint8_t number, bool shown, layer_cell_fn fn, void *context);
// the crc-32 of those cells, 0 for a layer that sets nothing
uint32_t layer_sum(const layer_t *layer, uint8_t number, bool shown);

// ---- files

#define LAYER_FILE_NAME 22 // with its NUL
#define LAYER_FILE_HEADER 16
#define LAYER_FILE_FORMAT 1
enum { LAYER_FILE_LAYER = 1, LAYER_FILE_KEYCODES = 2, LAYER_FILE_SETUP = 3 };
#define LAYER_SETUP_ENTRY 8 // the crc-32 of a file's name, then of the file

typedef struct {
    uint8_t  kind;
    uint16_t size; // of the binary part, which follows the header
    uint32_t layout, crc;
} layer_file_t;

// the file that a layer of this name is kept in
void layer_file_name(const char *layer, char name[LAYER_FILE_NAME]);
// false if it isn't a file of this kind
bool layer_file_header(const uint8_t header[LAYER_FILE_HEADER], uint8_t kind, layer_file_t *file);
// reads size bytes on from the last ones; false if they aren't there
typedef bool (*layer_read_fn)(void *context, void *into, uint16_t size);
// a layer file's cells into layer. false, with the layer cleared, if anything's wrong with them
bool layer_file_cells(const layer_file_t *file, uint8_t number, layer_read_fn read, void *context, layer_t *layer);
// what the setup (its binary part) has for a file; false if it isn't in there
bool layer_setup_find(const uint8_t *setup, uint16_t size, const char *name, uint32_t *crc);
