// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// what the pedals have of a layer's parts. the keyboard's layer_store.c, layers_slots.c and layers_split.c are built
// for the pedals with these instead of its own (LAYER_PARTS, rules.mk)
#pragma once

#define LAYER_KEYS 8     // the left foot's left, toe, ball and right, then the right foot's
#define LAYER_KEY_LEDS 8 // in the same order
#define LAYER_DPAD_LEDS 0
#define LAYER_ENCODERS 0
#define LAYER_PANEL_LEDS 0

// either foot can have the cable, and there are no files to give the other one its keycodes
#define LAYERS_SPLIT_SHOWN false
