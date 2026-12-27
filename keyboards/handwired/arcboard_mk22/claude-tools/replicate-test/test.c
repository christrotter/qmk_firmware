// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// tests the comparing and copying of files between the halves, and LIST (../../keyboard-files.md, "Copy to the other half")
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lfs_util.h"
#include "storage_files.h"
#include "storage_replicate.h"

typedef struct {
    int (*start)(bool wipe);
    void (*request)(const uint8_t *request, uint8_t *reply);
    bool (*put)(const char *name, const void *data, uint32_t len);
    int (*replicate)(void);
    void (*forget)(const char *name);
    uint32_t *reads, *requests;
    bool (**link)(const uint8_t *, uint8_t *);
} half_t;

static half_t usb, other;
static bool   link_up = true, other_is_old;
static int    failed;

#define CHECK(what)                                      \
    do {                                                 \
        if (!(what)) {                                   \
            printf("FAIL line %d: %s\n", __LINE__, #what); \
            failed++;                                    \
        }                                                \
    } while (0)

static bool link_request(const uint8_t *request, uint8_t *reply) {
    if (!link_up) return false;
    other.request(request, reply);
    if (other_is_old && request[3] == FILES_DIGEST) {
        memset(reply, 0, 32);
        reply[5] = FILES_BAD_REQUEST;
    }
    return true;
}

static half_t load(const char *folder, const char *file) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", folder, file);
    void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("%s\n", dlerror());
        exit(2);
    }
    half_t h = {dlsym(lib, "half_start"), dlsym(lib, "half_request"), dlsym(lib, "half_put"), dlsym(lib, "half_replicate"), dlsym(lib, "half_forget"), dlsym(lib, "half_reads"), dlsym(lib, "half_requests"), dlsym(lib, "half_link")};
    *h.link  = link_request;
    return h;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}
static uint8_t ask(half_t *h, uint8_t subtype, uint8_t index, const char *name, uint8_t *reply) {
    uint8_t request[32] = {0};
    request[3]          = subtype;
    if (subtype == FILES_LIST) request[6] = index;
    if (name) memcpy(&request[10], name, strlen(name));
    h->request(request, reply);
    return reply[5];
}

// a file as the host writes it
static void begin(half_t *h, const char *name, const char *text) {
    uint8_t request[32] = {0}, reply[32];
    request[3]          = FILES_BEGIN;
    put32(&request[6], strlen(text));
    memcpy(&request[10], name, strlen(name));
    h->request(request, reply);
    CHECK(reply[5] == FILES_OK);
    memset(request, 0, sizeof(request));
    request[3] = FILES_DATA;
    request[9] = strlen(text); // short enough for one packet
    memcpy(&request[10], text, strlen(text));
    h->request(request, reply);
    CHECK(reply[5] == FILES_OK);
}
static void save(half_t *h, const char *name, const char *text, uint32_t mtime) {
    uint8_t request[32] = {0}, reply[32];
    begin(h, name, text);
    request[3] = FILES_COMMIT;
    put32(&request[6], strlen(text));
    put32(&request[10], lfs_crc(0xFFFFFFFF, text, strlen(text)) ^ 0xFFFFFFFF);
    put32(&request[14], mtime);
    h->request(request, reply);
    CHECK(reply[5] == FILES_OK);
}
static bool has(half_t *h, const char *name, const char *text) {
    uint8_t reply[32];
    if (ask(h, FILES_READ, 0, name, reply) != FILES_OK) return false;
    return reply[9] == strlen(text) && memcmp(&reply[10], text, strlen(text)) == 0;
}
static bool same_digest(void) {
    uint8_t a[32], b[32];
    CHECK(ask(&usb, FILES_DIGEST, 0, NULL, a) == FILES_OK && ask(&other, FILES_DIGEST, 0, NULL, b) == FILES_OK);
    return memcmp(&a[6], &b[6], 5) == 0;
}
static int count(half_t *h) {
    uint8_t reply[32];
    CHECK(ask(h, FILES_LIST, 0, NULL, reply) == FILES_OK);
    return reply[7];
}
// the whole list, each name once and the same whichever order it's asked in
static void check_list(half_t *h, int files) {
    char    names[72][23] = {0};
    uint8_t reply[32];
    CHECK(count(h) == files);
    for (int i = 0; i < files; i++) {
        CHECK(ask(h, FILES_LIST, i, NULL, reply) == FILES_OK && reply[6] == i && reply[7] == files && reply[10]);
        memcpy(names[i], &reply[10], 22);
        CHECK(!strchr(names[i], '~') && names[i][0] != '.');
        for (int j = 0; j < i; j++) CHECK(strcmp(names[i], names[j]) != 0);
    }
    CHECK(ask(h, FILES_LIST, files, NULL, reply) == FILES_OK && reply[7] == files && !reply[10]);
    for (int i = files - 1; i >= 0; i -= 3) {
        ask(h, FILES_LIST, i, NULL, reply);
        CHECK(strncmp(names[i], (char *)&reply[10], 22) == 0);
    }
}

int main(int argc, char **argv) {
    usb   = load(argv[1], "half-a.so");
    other = load(argv[1], "half-b.so");
    CHECK(usb.start(true) == 0 && other.start(true) == 0);
    check_list(&usb, 0);
    CHECK(same_digest() && usb.replicate() == STORAGE_REPLICA_SAME);

    // 40 files with 5 older versions each, all copied over
    char name[22], text[23];
    for (int v = 0; v < 6; v++) {
        for (int i = 0; i < 40; i++) {
            snprintf(name, sizeof(name), "l-a-layer-%02d-%04x", i, i * 977);
            snprintf(text, sizeof(text), "file %d version %d", i, v);
            save(&usb, name, text, 100 + v);
        }
    }
    CHECK(!same_digest());
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && same_digest());
    check_list(&usb, 40);
    check_list(&other, 40);
    CHECK(has(&other, name, text));

    // nothing changed: next to no work
    *usb.reads = *other.reads = *usb.requests = 0;
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME);
    printf("a check with nothing changed: %u and %u chip reads, %u requests\n", *usb.reads, *other.reads, *usb.requests);
    CHECK(*usb.reads == 0 && *other.reads == 0 && *usb.requests == 1);

    // and right after a start, when both have to read their files
    CHECK(usb.start(false) == 0 && other.start(false) == 0);
    *usb.reads = *other.reads = *usb.requests = 0;
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME);
    printf("the first after a start: %u and %u chip reads, %u requests\n", *usb.reads, *other.reads, *usb.requests);
    CHECK(*usb.requests == 1);

    // an other half with older firmware: every file is compared, as before, and that's no failure
    other_is_old = true;
    *usb.reads = *other.reads = *usb.requests = 0;
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME);
    printf("comparing every file: %u and %u chip reads, %u requests\n", *usb.reads, *other.reads, *usb.requests);
    save(&usb, name, "to an old half", 200);
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&other, name, "to an old half"));
    other_is_old = false;

    // the newer one wins, either way
    save(&usb, name, "newer here", 300);
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&other, name, "newer here") && same_digest());
    save(&other, name, "newer there", 400);
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&usb, name, "newer there") && same_digest());
    // the same text again with another time isn't a difference
    save(&usb, name, "newer there", 500);
    CHECK(same_digest());
    // the firmware's own write counts too
    CHECK(usb.put("factory", "own", 3) && !same_digest());
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&other, "factory", "own"));

    // two files with each other's text differ
    save(&usb, "one", "x", 1);
    save(&usb, "two", "y", 1);
    save(&other, "one", "y", 1);
    save(&other, "two", "x", 1);
    CHECK(!same_digest());
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&other, "one", "x") && has(&other, "two", "y"));

    // a deleted one goes on both, and one deleted only there comes back
    uint8_t reply[32];
    CHECK(ask(&usb, FILES_DELETE, 0, "one", reply) == FILES_OK && !same_digest());
    usb.forget("one");
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && ask(&other, FILES_META, 0, "one", reply) == FILES_NOT_FOUND && same_digest());
    CHECK(ask(&other, FILES_DELETE, 0, "two", reply) == FILES_OK);
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && has(&other, "two", "y"));

    // this half's own files aren't compared or copied, but are listed
    save(&usb, "fw-other.bin", "firmware", 1);
    CHECK(same_digest() && usb.replicate() == STORAGE_REPLICA_SAME && ask(&other, FILES_META, 0, "fw-other.bin", reply) == FILES_NOT_FOUND);

    // a list with writes in the middle: each answer is right for the files there are then
    const int files = count(&usb);
    for (int i = 0; i < 10; i++) ask(&usb, FILES_LIST, i, NULL, reply);
    begin(&usb, "unfinished", "text");
    check_list(&usb, files);
    ask(&usb, FILES_LIST, 5, NULL, reply);
    ask(&usb, FILES_ABORT, 0, NULL, reply);
    check_list(&usb, files);
    ask(&usb, FILES_LIST, 5, NULL, reply);
    save(&usb, "a-new-one", "text", 1);
    CHECK(ask(&usb, FILES_LIST, 6, NULL, reply) == FILES_OK && reply[7] == files + 1);
    check_list(&usb, files + 1);
    ask(&usb, FILES_LIST, 5, NULL, reply);
    CHECK(ask(&usb, FILES_DELETE, 0, "a-new-one", reply) == FILES_OK);
    check_list(&usb, files);

    // the other half isn't there, then it is
    link_up = false;
    CHECK(usb.replicate() == STORAGE_REPLICA_FAILED);
    link_up = true;
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME);

    // a wiped half gets everything back
    CHECK(other.start(true) == 0 && !same_digest());
    CHECK(usb.replicate() == STORAGE_REPLICA_SAME && same_digest());

    printf("%d failed\n", failed);
    return failed != 0;
}
