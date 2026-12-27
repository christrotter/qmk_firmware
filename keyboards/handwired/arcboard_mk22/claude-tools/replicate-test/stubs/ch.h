// the little of chibios that storage_files.c uses, for this computer
#pragma once
#include <stdint.h>
typedef uint32_t systime_t;
typedef uint32_t sysinterval_t;
#define TIME_MS2I(ms) (ms)
static inline systime_t chVTGetSystemTimeX(void) {
    return 0;
}
static inline sysinterval_t chVTTimeElapsedSinceX(systime_t since) {
    return 0 - since;
}
