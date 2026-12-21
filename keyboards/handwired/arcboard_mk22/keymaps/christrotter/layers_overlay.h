// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the layers overlay: the user's changes to the compiled layers (keys, key and dpad leds, encoders and their leds), kept in
// /host/layers.bin on the spi flash and read over the compiled ones, so a layer can change without flashing. the
// compiled layers stay the factory defaults: with no file, a damaged one, one built for other firmware or one that
// would leave no way to QK_BOOT or _MGMT, the keyboard uses them as they are. design and file format: layers-overlay.md
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "keycode_section.h"
#include "led_anims.h"

// what the overlay is doing, as reported to the host (LAYERS_INFO)
typedef enum {
    LAYERS_OVERLAY_NONE,           // no layers.bin (or no storage yet): the compiled layers
    LAYERS_OVERLAY_APPLIED,        // in use
    LAYERS_OVERLAY_PENDING,        // loaded, waiting for every key to be up
    LAYERS_OVERLAY_OTHER_FIRMWARE, // built for firmware whose layers or keycodes are numbered differently
    LAYERS_OVERLAY_DAMAGED,        // unreadable, the wrong size or checksum, or a cell this firmware hasn't got
    LAYERS_OVERLAY_REFUSED,        // it would leave no key that is QK_BOOT or reaches _MGMT
    LAYERS_OVERLAY_SAFE_START,     // skipped: the safe start key was held at power-up
    LAYERS_OVERLAY_STALE,          // format 2, built from a layers.json that isn't the keyboard's any more (5.18.0); the
                                   // file in use, if any, stays in use (5.20.1)
} layers_overlay_status_t;

// both halves, from keyboard_post_init_user: notes a held safe start key (master)
void layers_overlay_post_init(void);
// both halves, every housekeeping pass: swaps in a newly loaded overlay and writes the live edits over it (the master
// once every key is up), and the master sends the live edits to the other half
void layers_overlay_task(void);
// master: a raw hid packet of type _LAYERS (hid_functionality.c)
void layers_overlay_receive(const uint8_t *data);

// master: a layer's keycode from the overlay; false when the overlay doesn't set it
bool layers_overlay_keycode(uint8_t layer, keypos_t key, uint16_t *keycode);
// both halves: a led's colour from the overlay, index as layer_stack_color's (dpad: DPADMAP's, else ledmaps[]' chain
// order); false when the overlay doesn't set it
bool layers_overlay_colour(uint8_t layer, bool dpad, uint16_t index, uint8_t *h, uint8_t *s);
// both halves: an encoder's colour from the overlay (global encoder index, which: encoder_leds.h's ENCODER_LED_*);
// false when the overlay doesn't set it
bool layers_overlay_encoder_colour(uint8_t layer, uint8_t encoder, uint8_t which, uint8_t *h, uint8_t *s);
// both halves: a wing panel part's colour from the layer file (half 0 left, part rgb_ledmaps.h's PANEL_*); false when
// it doesn't set it (5.28.0)
bool layers_overlay_panel_colour(uint8_t layer, uint8_t half, uint8_t part, uint8_t *h, uint8_t *s);
// both halves: the layer file's led animation table (led_anims.h, 5.30.0), which replaces the compiled one and its cells;
// false when the file in use has none
bool layers_overlay_anims(const led_anim_t **table);
// both halves, with layers_overlay_anims: a key (index as layers_overlay_colour's) or dpad led's table entry on a layer,
// LED_ANIM_NONE for none
uint8_t layers_overlay_anim(uint8_t layer, bool dpad, uint16_t index);
// both halves, with layers_overlay_anims: a layer's own animation (5.31.0, R2), its table entry (LED_ANIM_NONE for none)
// and its LED_ANIM_TARGET_*s
uint8_t layers_overlay_layer_anim(uint8_t layer, uint8_t *targets);
// both halves, with layers_overlay_anims: an encoder's still animation's table entry on a layer (LED_ANIM_NONE for
// none) and its turn style (LED_ANIM_TURN_*, 0 for none) (5.33.0, R4)
uint8_t layers_overlay_encoder_anim(uint8_t layer, uint8_t encoder, uint8_t *turn);
// both halves: a layer's own colour (layer_colour) from the layer file; false when it doesn't set one (5.20.0)
bool layers_overlay_layer_colour(uint8_t layer, uint8_t *h, uint8_t *s);
// master: a layer's trackball field (pointing_layers.h) from the layer file, TB_UNSET when it says none; false when the
// file doesn't give it, so the compiled one counts (5.36.0)
bool layers_overlay_trackball(uint8_t layer, uint8_t field, uint16_t *value);
// master: a layer's haptic field (haptic_layers.h: enum haptic_device, or HAPTIC_LAYER_WHEN), a key's (field
// HAPTIC_CELL_*) and an encoder turn's (direction 0 ccw) from the layer file, HAPTIC_NONE when it says none; false when
// the file doesn't give it, so the compiled one counts (5.38.0)
bool layers_overlay_layer_haptic(uint8_t layer, uint8_t field, uint8_t *value);
bool layers_overlay_key_haptic(uint8_t layer, keypos_t key, uint8_t field, uint8_t *value);
bool layers_overlay_encoder_haptic(uint8_t layer, uint8_t encoder, uint8_t direction, uint8_t *value);
// both halves: a layer's label on the screens from the layer file; NULL when it doesn't set one (5.20.0)
const char *layers_overlay_layer_label(uint8_t layer);
// master: the layer file's keycode section (format 4, 5.27.0), filling *section; NULL when the file in use has none,
// or none is in use (custom_keycodes.c then uses the factory's)
const uint8_t *layers_overlay_keycodes(keycode_section_t *section);
// both halves: changes whenever the layer file in use does, or a live edit lands, so a screen showing its label can
// redraw
uint16_t layers_overlay_generation(void);

// live edits (live-layer-edits.md, 5.21.0) go to the other half on firmware.c's RPC_ID_USER_FW_SYNC, as an rpc of this
// size: qmk's 32 split transactions are all taken
#define LAYERS_OVERLAY_RPC_SIZE 30
// slave, on the serial thread mid-transaction (firmware.c's handler): takes the rpc if it's a live edit's (by its
// size), queues it and answers; false if it isn't one
bool layers_overlay_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data);
