// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "layer_store.h"
#include <string.h>

uint32_t layer_crc(uint32_t crc, const void *data, size_t size) {
    static const uint32_t table[16] = {
        0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
        0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
    };
    const uint8_t *p = data;
    crc              = ~crc;
    while (size--) {
        crc = (crc >> 4) ^ table[(crc ^ *p) & 0xf];
        crc = (crc >> 4) ^ table[(crc ^ (*p++ >> 4)) & 0xf];
    }
    return ~crc;
}

void layer_empty(layer_t *layer) {
    memset(layer, 0xFF, sizeof(*layer)); // unset, for all but these
    for (uint8_t i = 0; i < LAYER_KEYS; i++) layer->keys[i] = LAYER_KEY_UNSET;
    for (uint8_t i = 0; i < LAYER_ENCODERS; i++) layer->encoders[i][0] = layer->encoders[i][1] = LAYER_KEY_UNSET;
    memset(layer->anims, 0, sizeof(layer->anims));
    memset(layer->encoder_turns, 0, sizeof(layer->encoder_turns));
    memset(layer->label, 0, sizeof(layer->label));
    layer->layer_anim_targets = 0;
}

// ---- cells

static bool take_led(uint8_t led[2], const uint8_t *cell) {
    led[0] = cell[4];
    led[1] = cell[5];
    return true;
}

static bool take_haptic(uint8_t *field, uint16_t value, bool when) {
    if (value != 0xFFFF && value >= (when ? HAPTIC_WHENS : LAYER_HAPTIC_EFFECTS)) return false;
    *field = value == 0xFFFF ? HAPTIC_NONE : value;
    return true;
}

static bool take_anim_field(led_anim_t *anim, uint8_t field, const uint8_t *cell) {
    const uint16_t value = (uint16_t)cell[4] << 8 | cell[5];
    switch (field) {
        case ANIM_EFFECT:
            if (value < LED_ANIM_BREATHE || value >= LED_ANIM_EFFECTS) return false;
            anim->effect = value;
            return true;
        case ANIM_PERIOD:
            if (value == 0) return false;
            anim->period = value;
            return true;
        case ANIM_DEPTH:
            if (value > 100) return false;
            anim->depth = value;
            return true;
        case ANIM_COLOUR:
            anim->h = cell[4];
            anim->s = cell[5];
            return true;
        case ANIM_COLOUR2:
            anim->h2 = cell[4];
            anim->s2 = cell[5];
            return true;
        case ANIM_FLAGS:
            if (value > LED_ANIM_VOLUME_REST_MAX) return false; // the others use the low three bits
            anim->flags = value;
            return true;
        case ANIM_REST:
            if (value == 0) return false; // white is 1, 0
            anim->h4 = cell[4];
            anim->s4 = cell[5];
            return true;
        default:
            return false;
    }
}

bool layer_take(layer_t *l, const uint8_t *cell) {
    const uint8_t  kind = cell[1], index = cell[2], sub = cell[3];
    const uint16_t value = (uint16_t)cell[4] << 8 | cell[5];
    switch (kind) {
        case CELL_KEY:
            if (index >= LAYER_KEYS || sub) return false;
            l->keys[index] = value;
            return true;
        case CELL_LED:
            return index < LAYER_KEY_LEDS && !sub && take_led(l->leds[index], cell);
        case CELL_DPAD_LED:
            return index < LAYER_DPAD_LEDS && !sub && take_led(l->dpad_leds[index], cell);
        case CELL_ENCODER:
            if (index >= LAYER_ENCODERS || sub > 1) return false;
            l->encoders[index][sub] = value;
            return true;
        case CELL_ENCODER_LED:
            return index < LAYER_ENCODERS && sub < ENCODER_LEDS && take_led(l->encoder_leds[index][sub], cell);
        case CELL_COLOUR:
            return !index && !sub && take_led(l->colour, cell);
        case CELL_LABEL:
            if (index >= LAYER_LABEL_LEN / 2 || sub) return false;
            for (uint8_t i = 0; i < 2; i++) {
                const uint8_t c = cell[4 + i];
                if (c != 0 && (c < 32 || c > 126)) return false; // the screens' font has printable ascii only
                l->label[index * 2 + i] = c;
            }
            return true;
        case CELL_PANEL_LED:
            return index < LAYER_PANEL_LEDS && !sub && take_led(l->panel_leds[index], cell);
        case CELL_ANIM: {
            if ((cell[4] >= LED_ANIMS_MAX && cell[4] != LED_ANIM_NONE) || cell[5]) return false;
            if (sub == 0 && index < LAYER_KEY_LEDS) {
                l->led_anims[index] = cell[4];
            } else if (sub == 1 && index < LAYER_DPAD_LEDS) {
                l->dpad_anims[index] = cell[4];
            } else if (sub == 2 && index < LAYER_ENCODERS) {
                l->encoder_anims[index] = cell[4];
            } else {
                return false;
            }
            return true;
        }
        case CELL_ANIM_FIELD:
            return index < LED_ANIMS_MAX && take_anim_field(&l->anims[index], sub, cell);
        case CELL_LAYER_ANIM:
            if (index || sub || (cell[4] >= LED_ANIMS_MAX && cell[4] != LED_ANIM_NONE) || cell[5] > LED_ANIM_TARGETS) return false;
            l->layer_anim         = cell[4];
            l->layer_anim_targets = cell[5];
            return true;
        case CELL_ENCODER_TURN:
            if (index >= LAYER_ENCODERS || sub || value > LED_ANIM_TURN_METER) return false;
            l->encoder_turns[index] = value;
            return true;
        case CELL_TRACKBALL: {
            if (index >= TB_INDEXES || sub >= (index == TB_AUTOMOUSE ? TB_AUTOMOUSE_FIELDS : TB_BALL_FIELDS)) return false;
            const uint8_t field = TB_FIELD(index, sub);
            if (!tb_valid(field, value)) return false;
            l->trackball[field] = value;
            return true;
        }
        case CELL_LAYER_HAPTIC:
            return index < LAYER_HAPTIC_FIELDS && !sub && take_haptic(&l->haptics[index], value, index == LAYER_HAPTIC_WHEN);
        case CELL_KEY_HAPTIC:
            return index < LAYER_KEYS && sub < HAPTIC_CELL_FIELDS && take_haptic(&l->key_haptics[index][sub], value, sub == HAPTIC_CELL_WHEN);
        case CELL_ENCODER_HAPTIC:
            return index < LAYER_ENCODERS && sub < 2 && take_haptic(&l->encoder_haptics[index][sub], value, false);
        case CELL_ENCODER_VOLUME:
            return index < LAYER_ENCODERS && !sub && value <= 1;
        default:
            return false;
    }
}

typedef struct {
    layer_cell_fn fn;
    void         *context;
    uint8_t       layer;
} each_t;

static void put(const each_t *e, uint8_t kind, uint8_t index, uint8_t sub, uint8_t high, uint8_t low) {
    const uint8_t cell[LAYER_CELL] = {e->layer, kind, index, sub, high, low};
    e->fn(e->context, cell);
}
static void put16(const each_t *e, uint8_t kind, uint8_t index, uint8_t sub, uint16_t value, uint16_t unset) {
    if (value != unset) put(e, kind, index, sub, value >> 8, value);
}
static void put_led(const each_t *e, uint8_t kind, uint8_t index, uint8_t sub, const uint8_t led[2]) {
    if (led[0] != 255 || led[1] != 255) put(e, kind, index, sub, led[0], led[1]);
}

void layer_each(const layer_t *l, uint8_t number, bool shown, layer_cell_fn fn, void *context) {
    const each_t each = {fn, context, number}, *e = &each;
    for (uint8_t i = 0; !shown && i < LAYER_KEYS; i++) put16(e, CELL_KEY, i, 0, l->keys[i], LAYER_KEY_UNSET);
    for (uint8_t i = 0; i < LAYER_KEY_LEDS; i++) put_led(e, CELL_LED, i, 0, l->leds[i]);
    for (uint8_t i = 0; i < LAYER_DPAD_LEDS; i++) put_led(e, CELL_DPAD_LED, i, 0, l->dpad_leds[i]);
    for (uint8_t i = 0; !shown && i < LAYER_ENCODERS * 2; i++) put16(e, CELL_ENCODER, i / 2, i % 2, l->encoders[i / 2][i % 2], LAYER_KEY_UNSET);
    for (uint8_t i = 0; i < LAYER_ENCODERS * ENCODER_LEDS; i++) {
        put_led(e, CELL_ENCODER_LED, i / ENCODER_LEDS, i % ENCODER_LEDS, l->encoder_leds[i / ENCODER_LEDS][i % ENCODER_LEDS]);
    }
    put_led(e, CELL_COLOUR, 0, 0, l->colour);
    for (uint8_t i = 0; i < LAYER_LABEL_LEN; i += 2) {
        if (l->label[i] || l->label[i + 1]) put(e, CELL_LABEL, i / 2, 0, l->label[i], l->label[i + 1]);
    }
    for (uint8_t i = 0; i < LAYER_PANEL_LEDS; i++) put_led(e, CELL_PANEL_LED, i, 0, l->panel_leds[i]);
    for (uint8_t i = 0; i < LAYER_KEY_LEDS; i++) {
        if (l->led_anims[i] != LED_ANIM_NONE) put(e, CELL_ANIM, i, 0, l->led_anims[i], 0);
        if (i < LAYER_DPAD_LEDS && l->dpad_anims[i] != LED_ANIM_NONE) put(e, CELL_ANIM, i, 1, l->dpad_anims[i], 0);
        if (i < LAYER_ENCODERS && l->encoder_anims[i] != LED_ANIM_NONE) put(e, CELL_ANIM, i, 2, l->encoder_anims[i], 0);
    }
    for (uint8_t i = 0; i < LED_ANIMS_MAX; i++) {
        const led_anim_t *a = &l->anims[i];
        if (!a->effect) continue; // all of an entry's fields, or none
        put(e, CELL_ANIM_FIELD, i, ANIM_EFFECT, 0, a->effect);
        put(e, CELL_ANIM_FIELD, i, ANIM_PERIOD, a->period >> 8, a->period);
        put(e, CELL_ANIM_FIELD, i, ANIM_DEPTH, 0, a->depth);
        put(e, CELL_ANIM_FIELD, i, ANIM_COLOUR, a->h, a->s);
        put(e, CELL_ANIM_FIELD, i, ANIM_COLOUR2, a->h2, a->s2);
        put(e, CELL_ANIM_FIELD, i, ANIM_FLAGS, 0, a->flags);
        if (a->h4 || a->s4) put(e, CELL_ANIM_FIELD, i, ANIM_REST, a->h4, a->s4);
    }
    if (l->layer_anim != LED_ANIM_NONE) put(e, CELL_LAYER_ANIM, 0, 0, l->layer_anim, l->layer_anim_targets);
    for (uint8_t i = 0; i < LAYER_ENCODERS; i++) put16(e, CELL_ENCODER_TURN, i, 0, l->encoder_turns[i], 0);
    if (shown) return;
    for (uint8_t i = 0; i < TB_FIELDS; i++) put16(e, CELL_TRACKBALL, i / TB_BALL_FIELDS, i % TB_BALL_FIELDS, l->trackball[i], TB_UNSET);
    for (uint8_t i = 0; i < LAYER_HAPTIC_FIELDS; i++) put16(e, CELL_LAYER_HAPTIC, i, 0, l->haptics[i], HAPTIC_NONE);
    for (uint8_t i = 0; i < LAYER_KEYS * HAPTIC_CELL_FIELDS; i++) {
        put16(e, CELL_KEY_HAPTIC, i / HAPTIC_CELL_FIELDS, i % HAPTIC_CELL_FIELDS, l->key_haptics[i / HAPTIC_CELL_FIELDS][i % HAPTIC_CELL_FIELDS], HAPTIC_NONE);
    }
    for (uint8_t i = 0; i < LAYER_ENCODERS * 2; i++) put16(e, CELL_ENCODER_HAPTIC, i / 2, i % 2, l->encoder_haptics[i / 2][i % 2], HAPTIC_NONE);
}

static void sum_cell(void *context, const uint8_t *cell) {
    uint32_t *crc = context;
    *crc          = layer_crc(*crc, cell, LAYER_CELL);
}

uint32_t layer_sum(const layer_t *layer, uint8_t number, bool shown) {
    uint32_t crc = 0;
    layer_each(layer, number, shown, sum_cell, &crc);
    return crc;
}

// ---- files

static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void layer_file_name(const char *layer, char name[LAYER_FILE_NAME]) {
    static const char hex[] = "0123456789abcdef";
    const uint16_t    crc   = layer_crc(0, layer, strlen(layer));
    uint8_t           at    = 0;
    name[at++]              = 'l';
    name[at++]              = '-';
    for (uint8_t i = 0; i < 14 && layer[i]; i++) {
        const char c     = layer[i];
        const bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        name[at++]       = plain ? c : '-';
    }
    name[at++] = '-';
    for (int8_t shift = 12; shift >= 0; shift -= 4) name[at++] = hex[(crc >> shift) & 0xf];
    name[at] = '\0';
}

bool layer_file_header(const uint8_t h[LAYER_FILE_HEADER], uint8_t kind, layer_file_t *file) {
    if (memcmp(h, "ARCL", 4) != 0 || h[4] != LAYER_FILE_FORMAT || h[5] != kind) return false;
    file->kind   = kind;
    file->size   = (uint16_t)h[6] << 8 | h[7];
    file->layout = get32(&h[8]);
    file->crc    = get32(&h[12]);
    return true;
}

bool layer_file_cells(const layer_file_t *file, uint8_t number, layer_read_fn read, void *context, layer_t *layer) {
    uint8_t  cell[LAYER_CELL];
    uint32_t crc  = 0;
    bool     good = file->kind == LAYER_FILE_LAYER && file->size % LAYER_CELL == 0;
    layer_empty(layer);
    for (uint16_t at = 0; good && at < file->size; at += LAYER_CELL) {
        good = read(context, cell, LAYER_CELL);
        if (!good) break;
        crc  = layer_crc(crc, cell, LAYER_CELL);
        good = cell[0] == number && layer_take(layer, cell);
    }
    good = good && crc == file->crc;
    if (!good) layer_empty(layer);
    return good;
}

bool layer_setup_find(const uint8_t *setup, uint16_t size, const char *name, uint32_t *crc) {
    const uint32_t want = layer_crc(0, name, strlen(name));
    for (uint16_t at = 0; at + LAYER_SETUP_ENTRY <= size; at += LAYER_SETUP_ENTRY) {
        if (get32(&setup[at]) != want) continue;
        *crc = get32(&setup[at + 4]);
        return true;
    }
    return false;
}
