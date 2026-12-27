// the little of qmk that storage_files.c and storage_replicate.c use, for this computer
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define PACKED __attribute__((packed))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
