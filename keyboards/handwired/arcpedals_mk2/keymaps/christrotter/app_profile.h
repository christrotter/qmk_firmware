// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// app profiles on the pedals: the _APP layer takes on the focused app's pedal slots, from the same push qmk-hid-host
// sends the mk22. design and formats: the mk22's app-profiles.md; how the pedals take part: readme.md, "App profiles"

#pragma once

#include <stdbool.h>
#include <stdint.h>

// both halves: registers the slave sync rpc
void app_profile_post_init(void);
// both halves, every housekeeping pass: the master swaps a staged profile in once every pedal is up and keeps the
// slave current; the slave takes what the master sent
void app_profile_task(void);
// master: a raw hid packet of type _PROFILE (hid_functionality.c)
void app_profile_receive(const uint8_t *data);

// both halves. the profile's colour for _APP's indicators and the trackball ring; false when it has none
bool app_profile_colour(uint8_t *h, uint8_t *s);
// a pedal led's override, by its led index (0-3 left, 8-11 right); false when it has none
bool app_profile_key_colour(uint8_t led, uint8_t *h, uint8_t *s);
