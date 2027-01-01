// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// _TELEMETRY (0x15): once a second, while the host's heartbeat is there, the master sends the host its scans for that
// second and where the main loop's time went (cpu_stats.h, storage_fs.h's counts); qmk-hid-host writes them to a csv,
// so a scan dip can be timed against what the host was doing (qmk-hid-host issue 41)
#pragma once

void telemetry_task(void); // main loop, every pass

// the keys pressed since the last time it said so, as a number and never which, so that the host can count them by day
// (type id 2). master, for each key that goes down; an encoder's turn and the trackballs' buttons aren't keys
void telemetry_key_pressed(void);
