// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// app profiles: the _APP layer takes on the focused app's controls, pushed by qmk-hid-host over raw hid. formats and
// design in app-profiles.md ("Formats (phase 0)")

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "color.h"
#include "led_anims.h"

#define APP_PROFILE_LABEL_LEN 8 // label bytes on the wire and in the sync; not NUL-terminated when full

// an encoder's colours a profile can set: its own (still) and one per turn, in the encoder map's direction terms
enum { APP_ENC_LED_STILL, APP_ENC_LED_CCW, APP_ENC_LED_CW, APP_ENC_LEDS };

// both halves: registers the slave sync rpc
void app_profile_post_init(void);
// both halves, every housekeeping pass: the master swaps a staged profile in once every key is up and keeps the slave
// current; the slave takes what the master sent
void app_profile_task(void);
// master: a raw hid packet of type _PROFILE (hid_functionality.c)
void app_profile_receive(const uint8_t *data);

// both halves. a change counter for the label, colour and leds, so the display redraws when the profile changes
// while _APP stays on
uint16_t app_profile_generation(void);
// the label, NUL-terminated; empty when the profile has none
const char *app_profile_label(void);
// the profile's colour for the layer fin and wled; false when it has none
bool app_profile_colour(hsv_t *hsv);
// a dpad led's override (index as in DPADMAP: left half's four, then the right's); false when it has none
bool app_profile_dpad_colour(uint8_t index, uint8_t *h, uint8_t *s);
// a key or thumb led's override (index as in ledmaps[]: chain order, the left half's, then the right's); false when it
// has none. the slave has only its own half's
bool app_profile_key_colour(uint8_t index, uint8_t *h, uint8_t *s);
// both halves, for this half's encoders: the live profile's colour for an encoder (global index, left half's first)
// and APP_ENC_LED_*; false when it sets none. the slave has only its own half's
bool app_profile_encoder_colour(uint8_t encoder, uint8_t which, hsv_t *hsv);
// both halves: the live profile's colour for a wing panel part (half 0 left; part rgb_ledmaps.h's PANEL_*, 0 the logo,
// 1 its surround); false when it sets none (5.29.0)
bool app_profile_panel_colour(uint8_t half, uint8_t part, uint8_t *h, uint8_t *s);
// both halves: the live profile's animation for a key (index as app_profile_key_colour's) or dpad led (as
// app_profile_dpad_colour's), NULL for none; the slave has only its own half's (5.32.0, led-animations.md R3)
const led_anim_t *app_profile_led_anim(bool dpad, uint16_t index);
// both halves: the profile's own animation if it runs on target (a LED_ANIM_TARGET_*), NULL for none
const led_anim_t *app_profile_anim(uint8_t target);
// both halves: an encoder's (global index) still animation in the live profile, NULL for none; *turn its turn style,
// 0 for none (5.33.0, R4)
const led_anim_t *app_profile_encoder_anim(uint8_t encoder, uint8_t *turn);
// the live profile's trackball field (pointing_layers.h's numbering), false when it leaves it to the layers below (5.37.0)
bool app_profile_trackball(uint8_t field, uint16_t *value);
// the live profile's haptics, at _APP's place in haptics.c's walk: a key's cell (HAPTIC_CELL_*), an encoder turn's
// effect (direction 0 ccw), the profile's own field (enum haptic_device, or HAPTIC_LAYER_WHEN); HAPTIC_NONE unset (5.39.0)
uint8_t app_profile_key_haptic(keypos_t key, uint8_t field);
uint8_t app_profile_encoder_haptic(uint8_t encoder, uint8_t direction);
uint8_t app_profile_haptic(uint8_t field);
