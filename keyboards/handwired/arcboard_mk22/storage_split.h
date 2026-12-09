// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// carries file-protocol packets (storage_files.h) to the other half's file thread over a split rpc, so the half with
// usb can keep both chips' host files the same (phase 5 of keyboard-files.md)
#pragma once

#include <stdbool.h>
#include <stdint.h>

void storage_split_init(void); // keyboard_post_init_kb, both halves: registers the rpc
void storage_split_task(void); // main loop, master: sends the file thread's waiting request, at most every STORAGE_SPLIT_RPC_MS

// file thread, master: sends one 32-byte request to the other half and waits for its reply. false if the link is down or
// it didn't answer within STORAGE_SPLIT_TIMEOUT_MS
bool storage_split_request(const uint8_t *request, uint8_t *reply);
