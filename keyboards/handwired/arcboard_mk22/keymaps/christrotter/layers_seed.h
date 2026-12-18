// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the factory layers on the keyboard's flash (layers-on-keyboard.md, phase 2). the image carries the layers.json it was
// built from and its names (layer_files.inc, from gen-layers.py); the half with usb writes them to /host as
// layers-factory.json and layer-names.json whenever they differ from what's there, and seeds /host/layers.json from the
// factory file when the keyboard has none, or has an untouched copy of an older factory file
#pragma once

#include <stdbool.h>
#include "littlefs/lfs.h"

#define LAYERS_SEED_FACTORY_FILE "layers-factory.json"
#define LAYERS_SEED_NAMES_FILE "layer-names.json"
#define LAYERS_SEED_LAYERS_FILE "layers.json"

void layers_seed_post_init(void);                      // main loop, once: notes whether this half has usb
void layers_seed_mounted(lfs_t *fs);                   // file thread, after each mount
void layers_seed_changed(lfs_t *fs, const char *name); // file thread, after a host file was committed or deleted
void layers_seed_reset(void);                          // main loop, master (LAYERS_RESET): back to the factory layers
uint32_t layers_seed_factory_crc(void);                // file thread: the crc-32 of the factory file in this image
