// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// a layer's trackball settings (trackball-and-haptics.md, T1): layers.json's "trackball", compiled into layers.c's
// layer_trackballs[] by gen-layers.py and kept in a layer's file (layers_run.h). each field is unset
// (falls through to the layer below, then the global setting) or a value
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "action_layer.h"
#include "layer_fields.h"

// layers.c: per layer, each field's value or TB_UNSET
typedef struct {
    uint16_t field[TB_FIELDS];
} layer_trackball_t;
extern const layer_trackball_t layer_trackballs[];
extern const uint8_t           layer_trackball_layers;

// pointing.c: the layer state or the layer file changed, so work the trackballs' settings out again
void pointing_layers_update(layer_state_t state);
void pointing_layers_changed(void);
