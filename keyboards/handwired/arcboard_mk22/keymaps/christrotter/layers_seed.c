// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the factory layers on the keyboard's flash (layers-on-keyboard.md, "How the keyboard picks its layers"). only the half
// with usb writes: storage_replicate.c copies the files to the other half, the factory and names files always from this
// half (storage_file_from_usb_half_user), since they describe this half's firmware.
//
// at each mount:
// - layers-factory.json and layer-names.json are written from the image when their crc differs from what's there
// - layers.json is seeded from the factory file when there's none, or when it's still the factory file last seeded
//   (its crc is the one kept in /sys/layers-seed), so a reflash with new factory layers reaches a board nobody edited.
//   an edited layers.json is left alone: merging the new factory file into it is the host's job
// a layers.json deleted (LAYERS_RESET, or a host) is seeded again on the file thread's next wake.
//
// the firmware writes with mtime 0, older than any mac's, so a mac's layers.json always beats a seeded one between the
// halves. all of this runs on the file thread except layers_seed_post_init and layers_seed_reset

#include QMK_KEYBOARD_H
#include <string.h>
#include "littlefs/lfs.h"
#include "littlefs/lfs_util.h"
#include "storage_files.h"
#include "storage_fs.h"
#include "storage_replicate.h"
#include "hid_functionality.h"
#include "layers_seed.h"
#include "layer_files.inc"

#define SEED_PATH "/sys/layers-seed" // the crc-32 of the factory file last seeded into layers.json
#define RESET_TIMEOUT_MS 500         // each delete LAYERS_RESET asks the file thread for

static bool master;    // fixed from boot; read on the main loop for the file thread
static bool seed_due;  // layers.json was deleted: seed it on the next wake

static uint32_t crc32_of(const void *data, uint32_t len) {
    return lfs_crc(0xFFFFFFFF, data, len) ^ 0xFFFFFFFF; // zlib's, as the file protocol's
}

// the compiled layers are built from this file, so a layers.bin of the cells that differ from it (format 3) is used
// only with this crc. worked out once, on the file thread
uint32_t layers_seed_factory_crc(void) {
    static uint32_t crc;
    static bool     known;
    if (!known) {
        crc   = crc32_of(layers_factory_json, LAYERS_FACTORY_JSON_LEN);
        known = true;
    }
    return crc;
}

static bool read_seed(lfs_t *fs, uint32_t *crc) {
    static uint8_t                buffer[STORAGE_FS_CACHE_SIZE];
    static struct lfs_file_config config = {.buffer = buffer};
    lfs_file_t                    file;
    if (lfs_file_opencfg(fs, &file, SEED_PATH, LFS_O_RDONLY, &config) != LFS_ERR_OK) return false;
    const bool ok = lfs_file_read(fs, &file, crc, sizeof(*crc)) == sizeof(*crc);
    lfs_file_close(fs, &file);
    return ok;
}

static void write_seed(lfs_t *fs, uint32_t crc) {
    static uint8_t                buffer[STORAGE_FS_CACHE_SIZE];
    static struct lfs_file_config config = {.buffer = buffer};
    lfs_file_t                    file;
    if (lfs_file_opencfg(fs, &file, SEED_PATH, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &config) != LFS_ERR_OK) return;
    lfs_file_write(fs, &file, &crc, sizeof(crc));
    lfs_file_close(fs, &file);
}

static void put_if_differs(lfs_t *fs, const char *name, const char *data, uint32_t len) {
    uint32_t have;
    if (storage_files_crc(fs, name, &have) && have == crc32_of(data, len)) return;
    storage_files_put(fs, name, data, len);
}

static void seed(lfs_t *fs) {
    const uint32_t factory = layers_seed_factory_crc();
    uint32_t       have, seeded;
    const bool     exists = storage_files_crc(fs, LAYERS_SEED_LAYERS_FILE, &have);
    const bool     known  = read_seed(fs, &seeded);
    if (!exists || (known && have == seeded && have != factory)) {
        if (storage_files_put(fs, LAYERS_SEED_LAYERS_FILE, layers_factory_json, LAYERS_FACTORY_JSON_LEN)) write_seed(fs, factory);
    } else if (have == factory && (!known || seeded != factory)) {
        write_seed(fs, factory); // already the factory file (a host wrote the same): a later factory file may replace it
    }
}

bool storage_file_from_usb_half_user(const char *name) {
    return strcmp(name, LAYERS_SEED_FACTORY_FILE) == 0 || strcmp(name, LAYERS_SEED_NAMES_FILE) == 0;
}

void layers_seed_post_init(void) {
    master = is_keyboard_master();
}

void layers_seed_mounted(lfs_t *fs) {
    seed_due = false;
    if (!master) return;
    put_if_differs(fs, LAYERS_SEED_FACTORY_FILE, layers_factory_json, LAYERS_FACTORY_JSON_LEN);
    put_if_differs(fs, LAYERS_SEED_NAMES_FILE, layer_names_json, LAYER_NAMES_JSON_LEN);
    seed(fs);
}

void layers_seed_changed(lfs_t *fs, const char *name) {
    uint32_t crc;
    if (master && strcmp(name, LAYERS_SEED_LAYERS_FILE) == 0 && !storage_files_crc(fs, name, &crc)) seed_due = true;
}

// storage_files.c, each time the file thread wakes
void storage_files_idle_user(lfs_t *fs) {
    if (!seed_due) return;
    seed_due = false;
    seed(fs);
}

// deletes layers.bin (the keyboard goes back to its compiled layers at once) and layers.json (seeded again from the
// factory file on the file thread's next wake), through the file thread as a host's DELETE would, so the other half
// loses them too. blocks the main loop for the two deletes
void layers_seed_reset(void) {
    static uint8_t     id;
    static const char *names[] = {"layers.bin", LAYERS_SEED_LAYERS_FILE};
    uint8_t            req[32], reply[32];
    for (uint8_t i = 0; i < ARRAY_SIZE(names); i++) {
        memset(req, 0, sizeof(req));
        req[2] = _FILES;
        req[3] = FILES_DELETE;
        req[4] = ++id;
        memcpy(&req[10], names[i], strlen(names[i]));
        storage_fs_local_request(req, reply, RESET_TIMEOUT_MS); // NOT_FOUND is fine: there was nothing to reset
    }
}
