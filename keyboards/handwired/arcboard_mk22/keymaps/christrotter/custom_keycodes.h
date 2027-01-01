// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the custom keycodes the keyboard runs itself (custom-keycodes.md): text, macros and tap / holds, made in
// qmk-hid-host's Keycodes tab and kept in layers.json. the factory ones are compiled in (layers.c's factory_keycodes,
// numbered by factory_keycodes.h); a layers.bin's keycode section (format 4) gives the user's over them. and the
// settings they and qmk's mod-taps follow: the tapping term, the one-shot timeout and the hold mode
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"
#include "keycode_section.h"
#if defined(TAP_DANCE_ENABLE)
#    include "process_tap_dance.h"
#endif

// both halves, from keyboard_post_init_user, before layers_run_post_init: the settings, the factory table's check
void custom_keycodes_post_init(void);
// master, every housekeeping pass: the macro player, and the keys held back for a tap / hold once it's decided
void custom_keycodes_task(void);
// master: pre_process_record_user. false for a key held back behind an undecided tap / hold (replayed in order later)
bool custom_keycodes_pre_process(uint16_t keycode, keyrecord_t *record);
// master: while it replays one of those, which pre_process_record_user has seen already
bool custom_keycodes_is_replay(void);
// master: process_record_user. false when it took the key (a text or macro starts playing)
bool custom_keycodes_process(uint16_t keycode, keyrecord_t *record);
// keymap_key_to_keycode: a tap / hold's number as the TD() qmk's tap dance runs it; any other keycode as it is
uint16_t custom_keycodes_translate(uint16_t keycode);
// layers_run.c, on the main loop, when the keycodes file in use changes: a macro playing stops, releasing what it held
void custom_keycodes_file_changed(void);
// the factory table's layout, for layers_run.c's check of a section that falls back to it; NULL if it's damaged
const keycode_section_t *custom_keycodes_factory(void);

#if defined(TAP_DANCE_ENABLE)
// the one tap dance every tap / hold shares (keymap.c's tap_dance_actions: keymap_introspection.c wants the array in
// the keymap); state->index is the behaviour
void custom_keycodes_dance_tap(tap_dance_state_t *state, void *user_data);
void custom_keycodes_dance_release(tap_dance_state_t *state, void *user_data);
void custom_keycodes_dance_finished(tap_dance_state_t *state, void *user_data);
void custom_keycodes_dance_reset(tap_dance_state_t *state, void *user_data);
#endif
