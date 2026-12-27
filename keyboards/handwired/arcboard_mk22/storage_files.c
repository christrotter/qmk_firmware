// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the host's files and the raw hid file protocol (keyboard-files.md, "Raw HID file protocol"). runs on the file thread.
//
// a write goes to /host/.tmp. on commit it's checked (size, and the checksum of what arrived), closed, read back from
// flash and checked again, and only then do the older versions shift down (name~4 -> name~5, ..., name -> name~1) and
// .tmp become name. a power cut part way leaves name missing with name~1 present; storage_files_mounted puts name~1
// back, so the keyboard looks unchanged and the host simply sends the file again.
//
// packets are 32 bytes: [0-1] source, [2] type, [3] subtype, [4] request id, [5] status (reply), [6-31] by subtype.
// numbers are big-endian. names sit in bytes 10-31, NUL-padded

#include <string.h>
#include <ch.h>
#include "quantum.h"
#include "littlefs/lfs_util.h"
#include "storage_files.h"

#define HOST_DIR "/host"
#define TMP_PATH HOST_DIR "/.tmp"
#define OWN_TMP_PATH HOST_DIR "/.own" // the firmware's own writes (storage_files_put), apart from the host's .tmp
#define GENERATION_PATH "/sys/generation"
#define META_ATTR 0x01   // littlefs user attribute holding file_meta_t
#define NAME_OFFSET 10
#define NAME_FIELD 22
#define PATH_MAX_LEN STORAGE_FILES_PATH_MAX
#define WRITER_LEN 8

typedef struct PACKED {
    uint32_t crc;        // crc-32 as zlib computes it, of the whole file
    uint32_t mtime;      // the host's, unix seconds
    uint32_t generation; // the keyboard's commit counter when this version was written
    char     writer[WRITER_LEN]; // which mac wrote it, as the host names itself; not NUL-terminated if full
} file_meta_t;

// one write and one read can be open at once, each with its own cache. main ram: littlefs passes these to spi (dma)
static uint8_t write_cache[STORAGE_FS_CACHE_SIZE];
static uint8_t read_cache[STORAGE_FS_CACHE_SIZE];
static uint8_t check_buffer[STORAGE_FS_CACHE_SIZE];

static file_meta_t      write_meta;
static struct lfs_attr  write_attr        = {.type = META_ATTR, .buffer = &write_meta, .size = sizeof(write_meta)};
static struct lfs_file_config write_config = {.buffer = write_cache, .attrs = &write_attr, .attr_count = 1};
static struct lfs_file_config read_config  = {.buffer = read_cache};

// the firmware's own writes have their own cache and meta, so one can run while a host write is open
static uint8_t                own_cache[STORAGE_FS_CACHE_SIZE];
static file_meta_t            own_meta;
static struct lfs_attr        own_attr   = {.type = META_ATTR, .buffer = &own_meta, .size = sizeof(own_meta)};
static struct lfs_file_config own_config = {.buffer = own_cache, .attrs = &own_attr, .attr_count = 1};

static struct {
    bool       open;
    lfs_file_t file;
    char       name[NAME_FIELD];
    uint32_t   size, received, crc;
    systime_t  last;
} w;

static struct {
    bool       open;
    lfs_file_t file;
    char       path[PATH_MAX_LEN];
    uint32_t   pos;
    systime_t  last;
} r;

static uint32_t generation; // the last commit's; kept in /sys/generation

// what's known of /host without reading it again, as one pass over it is hundreds of flash reads. LIST is asked for one
// name after the other, so the folder stays open where the last one ended; reading it from the start for each name was
// ~22,000 reads for a list. digest is one checksum for all the files, for the halves to compare
static struct {
    lfs_dir_t dir;
    bool      open;
    uint8_t   next;                 // the index of the name that dir gives next
    bool      counted, digested;    // count and digest are of the files as they are now
    uint8_t   count;                // files listed
    uint8_t   shared;               // and those in the digest
    uint32_t  digest;
} folder;

// ---- helpers

static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint32_t get24(const uint8_t *p) {
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}
static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}
static void put24(uint8_t *p, uint32_t v) {
    p[0] = v >> 16;
    p[1] = v >> 8;
    p[2] = v;
}

// zlib's crc-32 is littlefs's with the start and end inverted
static uint32_t crc_start(void) {
    return 0xFFFFFFFF;
}
static uint32_t crc_add(uint32_t crc, const void *data, lfs_size_t len) {
    return lfs_crc(crc, data, len);
}
static uint32_t crc_end(uint32_t crc) {
    return crc ^ 0xFFFFFFFF;
}

static uint8_t lfs_status(int err) {
    switch (err) {
        case LFS_ERR_OK:
            return FILES_OK;
        case LFS_ERR_NOENT:
            return FILES_NOT_FOUND;
        case LFS_ERR_NOSPC:
            return FILES_NO_SPACE;
        default:
            return FILES_IO_ERROR;
    }
}

static bool name_char_ok(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
}

// a host file's name: 1-21 of [A-Za-z0-9._-], not starting with '.' (that's .tmp), no '~' (that's for versions)
static bool read_name(const uint8_t *field, char *name) {
    uint8_t len = 0;
    while (len < NAME_FIELD && field[len]) len++;
    if (len == 0 || len > STORAGE_FILES_NAME_MAX || field[0] == '.') return false;
    for (uint8_t i = 0; i < len; i++) {
        if (!name_char_ok(field[i])) return false;
    }
    memcpy(name, field, len);
    name[len] = 0;
    return true;
}

static bool listed(const char *name) {
    return name[0] != '.' && !strchr(name, '~');
}

static void file_path(char *path, const char *name, uint8_t version) {
    if (version) {
        snprintf(path, PATH_MAX_LEN, HOST_DIR "/%.21s~%u", name, version);
    } else {
        snprintf(path, PATH_MAX_LEN, HOST_DIR "/%.21s", name);
    }
}

static void folder_close(lfs_t *fs) {
    if (!folder.open) return;
    lfs_dir_close(fs, &folder.dir);
    folder.open = false;
}

// before anything that changes which files there are, or what's in one
static void folder_changes(lfs_t *fs) {
    folder_close(fs);
    folder.counted  = false;
    folder.digested = false;
}

static void close_read(lfs_t *fs) {
    if (!r.open) return;
    lfs_file_close(fs, &r.file);
    r.open = false;
}

static void abort_write(lfs_t *fs) {
    if (!w.open) return;
    folder_close(fs);
    lfs_file_close(fs, &w.file);
    lfs_remove(fs, TMP_PATH);
    w.open = false;
}

__attribute__((weak)) void storage_file_changed_user(lfs_t *fs, const char *name) {}
__attribute__((weak)) void storage_files_idle_user(lfs_t *fs) {}

static void save_generation(lfs_t *fs) {
    lfs_file_t file;
    static struct lfs_file_config config = {.buffer = check_buffer};
    if (lfs_file_opencfg(fs, &file, GENERATION_PATH, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &config)) return;
    lfs_file_write(fs, &file, &generation, sizeof(generation));
    lfs_file_close(fs, &file);
}

// ---- after a mount

void storage_files_reset(void) {
    // the file system is about to go away under them; nothing to close
    w.open = false;
    r.open = false;
    memset(&folder, 0, sizeof(folder));
}

void storage_files_mounted(lfs_t *fs) {
    storage_files_reset();
    lfs_mkdir(fs, HOST_DIR); // LFS_ERR_EXIST is fine
    lfs_remove(fs, TMP_PATH); // an unfinished write from before the reset
    lfs_remove(fs, OWN_TMP_PATH);

    // a commit cut off between its two renames: name~1 is there and name isn't. put the old version back
    static char         pending[8][NAME_FIELD];
    uint8_t             count = 0;
    lfs_dir_t           dir;
    static struct lfs_info info;
    if (lfs_dir_open(fs, &dir, HOST_DIR) == LFS_ERR_OK) {
        while (lfs_dir_read(fs, &dir, &info) > 0 && count < 8) {
            const size_t len = strlen(info.name);
            if (len > 2 && len - 2 <= STORAGE_FILES_NAME_MAX && strcmp(&info.name[len - 2], "~1") == 0) {
                memcpy(pending[count], info.name, len - 2);
                pending[count][len - 2] = 0;
                count++;
            }
        }
        lfs_dir_close(fs, &dir);
    }
    char base[PATH_MAX_LEN], older[PATH_MAX_LEN];
    for (uint8_t i = 0; i < count; i++) {
        file_path(base, pending[i], 0);
        if (lfs_stat(fs, base, &info) == LFS_ERR_NOENT) {
            file_path(older, pending[i], 1);
            lfs_rename(fs, older, base);
        }
    }

    lfs_file_t                    file;
    static struct lfs_file_config config = {.buffer = check_buffer};
    generation                           = 0;
    if (lfs_file_opencfg(fs, &file, GENERATION_PATH, LFS_O_RDONLY, &config) == LFS_ERR_OK) {
        if (lfs_file_read(fs, &file, &generation, sizeof(generation)) != sizeof(generation)) generation = 0;
        lfs_file_close(fs, &file);
    }
    storage_file_changed_user(fs, NULL);
}

// ---- requests

// the next host file's name, older versions and unfinished writes left out: 1, 0 at the end, or a littlefs error
static int next_listed(lfs_t *fs, lfs_dir_t *dir, struct lfs_info *info) {
    int err;
    while ((err = lfs_dir_read(fs, dir, info)) > 0) {
        if (info->type == LFS_TYPE_REG && listed(info->name)) return 1;
    }
    return err;
}

static int folder_open(lfs_t *fs) {
    folder_close(fs);
    const int err = lfs_dir_open(fs, &folder.dir, HOST_DIR);
    folder.open   = err == LFS_ERR_OK;
    folder.next   = 0;
    return err;
}

static void list(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    const uint8_t          index = req[6];
    static struct lfs_info info;
    int                    err = LFS_ERR_OK;
    reply[6]                   = index;
    if (!folder.counted) {
        uint8_t count = 0;
        err           = folder_open(fs);
        while (!err && (err = next_listed(fs, &folder.dir, &info)) > 0) {
            if (count < 255) count++;
            err = LFS_ERR_OK;
        }
        folder_close(fs);
        if (!err) {
            folder.count   = count;
            folder.counted = true;
        }
    }
    if (!err && index < folder.count) {
        if (!folder.open || folder.next > index) err = folder_open(fs);
        while (!err && folder.next <= index) {
            err = next_listed(fs, &folder.dir, &info);
            if (err <= 0) break;
            err = LFS_ERR_OK;
            folder.next++;
        }
        if (!err) memcpy(&reply[NAME_OFFSET], info.name, MIN(strlen(info.name), NAME_FIELD));
    }
    if (err) {
        folder_close(fs);
        reply[5] = lfs_status(err);
        return;
    }
    reply[7] = folder.count;
}

// the same on both halves when they have the same files: a sum, so the order they're in doesn't matter, of a crc-32 of
// each one's name and META's crc-32. mtimes are left out, as storage_replicate.c copies nothing for those alone
static void digest(lfs_t *fs, uint8_t *reply) {
    if (!folder.digested) {
        lfs_dir_t              dir;
        static struct lfs_info info;
        uint32_t               sum   = 0;
        uint8_t                count = 0;
        int                    err   = lfs_dir_open(fs, &dir, HOST_DIR);
        if (err) {
            reply[5] = lfs_status(err);
            return;
        }
        while ((err = next_listed(fs, &dir, &info)) > 0) {
            if (strncmp(info.name, STORAGE_FILES_LOCAL_PREFIX, sizeof(STORAGE_FILES_LOCAL_PREFIX) - 1) == 0) continue;
            char path[PATH_MAX_LEN];
            file_path(path, info.name, 0);
            file_meta_t       m   = {0};
            const lfs_ssize_t got = lfs_getattr(fs, path, META_ATTR, &m, sizeof(m)); // zeros without one, as META
            if (got < 0 && got != LFS_ERR_NOATTR) {
                err = got;
                break;
            }
            sum += crc_end(crc_add(crc_add(crc_start(), info.name, strlen(info.name)), &m.crc, sizeof(m.crc)));
            count++;
        }
        lfs_dir_close(fs, &dir);
        if (err) {
            reply[5] = lfs_status(err);
            return;
        }
        folder.digest   = sum;
        folder.shared   = count;
        folder.digested = true;
    }
    put32(&reply[6], folder.digest);
    reply[10] = folder.shared;
}

static void meta(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    char name[NAME_FIELD], path[PATH_MAX_LEN];
    if (!read_name(&req[NAME_OFFSET], name) || req[9] > STORAGE_FILES_VERSIONS) {
        reply[5] = FILES_BAD_REQUEST;
        return;
    }
    file_path(path, name, req[9]);
    static struct lfs_info info;
    int                    err = lfs_stat(fs, path, &info);
    if (err) {
        reply[5] = lfs_status(err);
        return;
    }
    file_meta_t m = {0};
    lfs_getattr(fs, path, META_ATTR, &m, sizeof(m)); // a file without one reports zeros
    put32(&reply[6], info.size);
    put32(&reply[10], m.crc);
    put32(&reply[14], m.mtime);
    put32(&reply[18], m.generation);
    memcpy(&reply[22], m.writer, WRITER_LEN);
}

static void begin(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    char name[NAME_FIELD];
    if (!read_name(&req[NAME_OFFSET], name)) {
        reply[5] = FILES_BAD_REQUEST;
        return;
    }
    abort_write(fs); // a new write replaces one left unfinished
    folder_close(fs);
    memset(&write_meta, 0, sizeof(write_meta));
    int err = lfs_file_opencfg(fs, &w.file, TMP_PATH, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &write_config);
    if (err) {
        reply[5] = lfs_status(err);
        return;
    }
    w.open     = true;
    w.size     = get32(&req[6]);
    w.received = 0;
    w.crc      = crc_start();
    w.last     = chVTGetSystemTimeX();
    memcpy(w.name, name, sizeof(name));
}

static void data(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    const uint32_t offset = get24(&req[6]);
    const uint8_t  len    = req[9];
    if (!w.open) {
        reply[5] = FILES_OUT_OF_ORDER;
        return;
    }
    w.last = chVTGetSystemTimeX();
    if (len == 0 || len > FILES_DATA_MAX) {
        reply[5] = FILES_BAD_REQUEST;
    } else if (offset == w.received) {
        if (w.received + len > w.size) {
            reply[5] = FILES_BAD_SIZE;
        } else {
            const lfs_ssize_t put = lfs_file_write(fs, &w.file, &req[NAME_OFFSET], len);
            if (put != len) {
                reply[5] = put < 0 ? lfs_status(put) : FILES_NO_SPACE;
                abort_write(fs);
                return;
            }
            w.crc = crc_add(w.crc, &req[NAME_OFFSET], len);
            w.received += len;
        }
    } else if (offset + len != w.received) {
        // a repeat of the last packet (its reply was lost) is fine as it is; anything else is out of order
        reply[5] = FILES_OUT_OF_ORDER;
    }
    put24(&reply[6], w.received);
}

// reads the closed .tmp back from flash, so a write the chip didn't really take is caught before it replaces anything
static bool tmp_reads_back(lfs_t *fs, const char *tmp, uint32_t want_crc) {
    lfs_file_t                    file;
    static struct lfs_file_config config = {.buffer = read_cache}; // the read below is closed first
    close_read(fs);
    if (lfs_file_opencfg(fs, &file, tmp, LFS_O_RDONLY, &config)) return false;
    uint32_t    crc = crc_start();
    lfs_ssize_t got;
    while ((got = lfs_file_read(fs, &file, check_buffer, sizeof(check_buffer))) > 0) crc = crc_add(crc, check_buffer, got);
    lfs_file_close(fs, &file);
    return got == 0 && crc_end(crc) == want_crc;
}

// a checked write in tmp becomes name: the older versions shift down (name~4 -> name~5, ..., name -> name~1), then tmp
// is renamed to name. a FILES_* status
static uint8_t install(lfs_t *fs, const char *tmp, const char *name, const file_meta_t *meta) {
    char from[PATH_MAX_LEN], to[PATH_MAX_LEN];
    int  err;
    folder_changes(fs);
    file_path(to, name, STORAGE_FILES_VERSIONS);
    lfs_remove(fs, to);
    for (uint8_t v = STORAGE_FILES_VERSIONS; v > 0; v--) {
        file_path(from, name, v - 1);
        file_path(to, name, v);
        err = lfs_rename(fs, from, to);
        if (err && err != LFS_ERR_NOENT) return lfs_status(err);
    }
    file_path(to, name, 0);
    err = lfs_rename(fs, tmp, to);
    if (err) return lfs_status(err);
    // rename should carry the attribute across; if it didn't, set it again
    file_meta_t check = {0};
    if (lfs_getattr(fs, to, META_ATTR, &check, sizeof(check)) != sizeof(check) || check.crc != meta->crc) {
        lfs_setattr(fs, to, META_ATTR, meta, sizeof(*meta));
    }
    generation++;
    save_generation(fs);
    storage_file_changed_user(fs, name);
    return FILES_OK;
}

static void commit(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    if (!w.open) {
        reply[5] = FILES_OUT_OF_ORDER;
        return;
    }
    const uint32_t size = get32(&req[6]);
    const uint32_t crc  = get32(&req[10]);
    if (size != w.size || w.received != w.size) {
        reply[5] = w.received < w.size ? FILES_OUT_OF_ORDER : FILES_BAD_SIZE;
        put24(&reply[6], w.received);
        if (reply[5] == FILES_BAD_SIZE) abort_write(fs);
        return;
    }
    if (crc != crc_end(w.crc)) {
        reply[5] = FILES_BAD_CRC;
        abort_write(fs);
        return;
    }

    folder_close(fs);
    // the attribute is written with the file when it closes
    write_meta.crc        = crc;
    write_meta.mtime      = get32(&req[14]);
    write_meta.generation = generation + 1;
    memcpy(write_meta.writer, &req[18], WRITER_LEN);
    int err = lfs_file_close(fs, &w.file);
    w.open  = false;
    if (err) {
        lfs_remove(fs, TMP_PATH);
        reply[5] = lfs_status(err);
        return;
    }
    if (!tmp_reads_back(fs, TMP_PATH, crc)) {
        lfs_remove(fs, TMP_PATH);
        reply[5] = FILES_BAD_CRC;
        return;
    }
    reply[5] = install(fs, TMP_PATH, w.name, &write_meta);
    if (reply[5] == FILES_OK) put32(&reply[6], generation);
}

bool storage_files_crc(lfs_t *fs, const char *name, uint32_t *crc) {
    char                   path[PATH_MAX_LEN];
    static struct lfs_info info;
    file_path(path, name, 0);
    if (lfs_stat(fs, path, &info) != LFS_ERR_OK) return false;
    file_meta_t m = {0};
    lfs_getattr(fs, path, META_ATTR, &m, sizeof(m));
    *crc = m.crc;
    return true;
}

bool storage_files_find(lfs_t *fs, const char *name, const uint32_t *crc, char path[STORAGE_FILES_PATH_MAX]) {
    static struct lfs_info info;
    for (uint8_t v = 0; v <= STORAGE_FILES_VERSIONS; v++) {
        file_path(path, name, v);
        if (lfs_stat(fs, path, &info) != LFS_ERR_OK) continue;
        if (!crc) return true;
        file_meta_t m = {0};
        if (lfs_getattr(fs, path, META_ATTR, &m, sizeof(m)) == sizeof(m) && m.crc == *crc) return true;
    }
    return false;
}

bool storage_files_put(lfs_t *fs, const char *name, const void *data, uint32_t len) {
    lfs_file_t file;
    folder_close(fs);
    memset(&own_meta, 0, sizeof(own_meta));
    if (lfs_file_opencfg(fs, &file, OWN_TMP_PATH, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &own_config)) return false;
    const lfs_ssize_t put = lfs_file_write(fs, &file, data, len);
    // the attribute is written with the file when it closes. mtime 0: older than any host's, so a mac's copy of the same
    // file wins when the halves are compared (storage_replicate.c)
    own_meta.crc        = crc_end(crc_add(crc_start(), data, len));
    own_meta.mtime      = 0;
    own_meta.generation = generation + 1;
    memcpy(own_meta.writer, STORAGE_FILES_FIRMWARE_WRITER, WRITER_LEN);
    const int err = lfs_file_close(fs, &file);
    if (put != (lfs_ssize_t)len || err || !tmp_reads_back(fs, OWN_TMP_PATH, own_meta.crc)) {
        lfs_remove(fs, OWN_TMP_PATH);
        return false;
    }
    return install(fs, OWN_TMP_PATH, name, &own_meta) == FILES_OK;
}

static void read_file(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    char           name[NAME_FIELD], path[PATH_MAX_LEN];
    const uint32_t offset = get24(&req[6]);
    if (!read_name(&req[NAME_OFFSET], name) || req[9] > STORAGE_FILES_VERSIONS) {
        reply[5] = FILES_BAD_REQUEST;
        return;
    }
    file_path(path, name, req[9]);
    if (!r.open || strcmp(r.path, path) != 0 || r.pos != offset) {
        close_read(fs);
        int err = lfs_file_opencfg(fs, &r.file, path, LFS_O_RDONLY, &read_config);
        if (err) {
            reply[5] = lfs_status(err);
            return;
        }
        r.open = true;
        strcpy(r.path, path);
        const lfs_soff_t at = lfs_file_seek(fs, &r.file, offset, LFS_SEEK_SET);
        if (at < 0) {
            reply[5] = lfs_status(at);
            close_read(fs);
            return;
        }
        r.pos = offset;
    }
    r.last                = chVTGetSystemTimeX();
    const lfs_ssize_t got = lfs_file_read(fs, &r.file, &reply[NAME_OFFSET], FILES_DATA_MAX);
    if (got < 0) {
        reply[5] = lfs_status(got);
        close_read(fs);
        return;
    }
    put24(&reply[6], offset);
    reply[9] = got; // 0 at the end of the file
    r.pos += got;
}

static void delete_file(lfs_t *fs, const uint8_t *req, uint8_t *reply) {
    char name[NAME_FIELD], path[PATH_MAX_LEN];
    if (!read_name(&req[NAME_OFFSET], name)) {
        reply[5] = FILES_BAD_REQUEST;
        return;
    }
    close_read(fs);
    folder_changes(fs);
    bool any = false;
    for (uint8_t v = 0; v <= STORAGE_FILES_VERSIONS; v++) {
        file_path(path, name, v);
        const int err = lfs_remove(fs, path);
        if (err == LFS_ERR_OK) {
            any = true;
        } else if (err != LFS_ERR_NOENT) {
            reply[5] = lfs_status(err);
            return;
        }
    }
    if (!any) {
        reply[5] = FILES_NOT_FOUND;
        return;
    }
    storage_file_changed_user(fs, name);
}

void storage_files_handle(lfs_t *fs, bool mounted, const uint8_t *req, uint8_t *reply) {
    if (!mounted) {
        reply[5] = FILES_NO_STORAGE;
        return;
    }
    switch (req[3]) {
        case FILES_LIST:
            list(fs, req, reply);
            break;
        case FILES_META:
            meta(fs, req, reply);
            break;
        case FILES_BEGIN:
            begin(fs, req, reply);
            break;
        case FILES_DATA:
            data(fs, req, reply);
            break;
        case FILES_COMMIT:
            commit(fs, req, reply);
            break;
        case FILES_ABORT:
            abort_write(fs);
            break;
        case FILES_READ:
            read_file(fs, req, reply);
            break;
        case FILES_DELETE:
            delete_file(fs, req, reply);
            break;
        case FILES_DIGEST:
            digest(fs, reply);
            break;
        default:
            reply[5] = FILES_BAD_REQUEST;
            break;
    }
}

void storage_files_idle(lfs_t *fs) {
    const sysinterval_t limit = TIME_MS2I(STORAGE_FILES_IDLE_TIMEOUT_MS);
    if (w.open && chVTTimeElapsedSinceX(w.last) > limit) abort_write(fs);
    if (r.open && chVTTimeElapsedSinceX(r.last) > limit) close_read(fs);
    storage_files_idle_user(fs);
}
