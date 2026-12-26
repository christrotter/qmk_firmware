// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

// the layers are the mk22's, numbered as its enum, generated from its board template (layers-on-pedals.md). _APP is on
// while the app in front has a layer
#include "layers.h"

// the pedals' own keycodes, in order from QK_USER: the enum below, and their names for the host (pedal_layers.c). a
// change to the list changes the layout id, so the host sends every layer again
#define PEDAL_CUSTOM_KEYCODES(X) X(KC_KB_DRAGSCROLL) X(KC_KB_ONESHOT_GUI) X(KC_KB_RECT)
#define PEDAL_KEYCODE_ENUM(name) name,
enum keycodes {
    PEDAL_KEYCODES_BEFORE = QK_USER - 1,
    PEDAL_CUSTOM_KEYCODES(PEDAL_KEYCODE_ENUM)
};
#undef PEDAL_KEYCODE_ENUM
