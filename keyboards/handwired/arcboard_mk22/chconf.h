// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include_next <chconf.h>

// cpu_stats.c times each thread that isn't the main loop (the file thread, the idle thread, the rest), for the scan
// telemetry (telemetry.c): chibios calls this on every thread switch, with the kernel locked
#undef CH_CFG_CONTEXT_SWITCH_HOOK
#define CH_CFG_CONTEXT_SWITCH_HOOK(ntp, otp) cpu_stats_switch((void *)(ntp), (void *)(otp))
#if !defined(_FROM_ASM_)
void cpu_stats_switch(void *ntp, void *otp);
#endif
