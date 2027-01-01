// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// the behaviours (custom-keycodes.md): text and macros played a step a pass, and tap / holds through qmk's tap dance;
// plus the settings they and qmk's mod-taps and one-shots follow. the master's alone: the slave has no key events.
//
// a behaviour is a number in the block from CUSTOM_BASE (factory_keycodes.h, as qmk-hid-host numbers them). its entry
// comes from the keyboard's keycodes file when it has one (layers_run.c), else the compiled factory table;
// a section can leave an index to the factory's. a tap / hold's number is looked up as TD(index)
// (custom_keycodes_translate), so qmk's tap dance runs it with one shared set of callbacks below.
//
// tap / holds decide as layers.json's hold mode says, the keyboard's setting or the keycode's own:
//   vial: a hold is the key still down at the term, nothing else
//   permissive: also a hold when another key goes down and up while it's down, before the term
// qmk's tap dance ends a dance the moment another key goes down, so while a tap / hold's key is down and undecided the
// keys after it are held back here (pre_process_record_user) and replayed in order once it's decided: the hold then
// applies to them, as qmk's own mod-taps do

#include QMK_KEYBOARD_H
#include <string.h>
#include "keymap.h"
#include "custom_keycodes.h"
#include "layers_run.h"

#define HELD_BACK_MAX 16 // key events waiting behind an undecided tap / hold; a person can't type this many in a term
#define MACRO_DOWNS_MAX 8 // keys a macro's down steps hold at once; past it a down is tapped instead
#define DANCE_HOLDS_MAX 3 // qmk's TAP_DANCE_MAX_SIMULTANEOUS

// layers.c (generated from layers.json)
extern const uint8_t  factory_keycodes[];
extern const uint16_t factory_keycodes_size;

// ---- settings (the user datablock, settings_schema.c): the tapping term and one-shot timeout stored as their value + 1,
// the hold mode as its HOLD_MODE_* byte; 0 for config.h's default either way

uint16_t   custom_keycodes_oneshot_ms = ONESHOT_TIMEOUT_DEFAULT; // config.h's ONESHOT_TIMEOUT reads it
const bool custom_keycodes_runtime    = true;                    // and this, which the preprocessor sees as 0
static uint8_t hold_mode              = HOLD_MODE_DEFAULT;       // HOLD_MODE_VIAL or HOLD_MODE_PERMISSIVE

static uint16_t setting16(uint16_t stored, uint16_t fallback, uint16_t low, uint16_t high) {
    return stored == 0 ? fallback : MIN(MAX(stored - 1, low), high);
}

// ---- the behaviours

static keycode_section_t factory;
static bool              factory_ok;

typedef struct {
    const uint8_t *entry; // KEYCODE_SECTION_ENTRY bytes
    const uint8_t *pool;  // its section's macro pool
} behaviour_t;

// the section in use: the layer file's, else the factory's (NULL if neither)
static const uint8_t *section(keycode_section_t *s) {
    const uint8_t *file = layers_keycodes(s);
    if (file) return file;
    if (!factory_ok) return NULL;
    *s = factory;
    return factory_keycodes;
}

static bool in_block(uint16_t keycode) {
    return keycode >= CUSTOM_BASE && keycode < CUSTOM_BASE + CUSTOM_KEYCODES_MAX_BEHAVIOURS;
}

static bool behaviour(uint8_t index, behaviour_t *out) {
    keycode_section_t s;
    const uint8_t    *data = section(&s);
    if (!data || index >= s.behaviours) return false;
    const uint8_t *entry = keycode_section_entry(data, &s, index);
    if (entry) {
        *out = (behaviour_t){entry, data + s.pool_at};
        return true;
    }
    if (!factory_ok || data == factory_keycodes) return false; // checked when loaded: the factory has it
    entry = keycode_section_entry(factory_keycodes, &factory, index);
    if (!entry) return false;
    *out = (behaviour_t){entry, factory_keycodes + factory.pool_at};
    return true;
}

static bool tap_hold(uint8_t index, behaviour_t *out) {
    return behaviour(index, out) && out->entry[1] == KEYCODE_ENTRY_TAP_HOLD;
}

// a keycode's hold mode: its override, else the keyboard's
static uint8_t keycode_hold_mode(uint16_t keycode) {
    keycode_section_t s;
    const uint8_t    *data = section(&s);
    const uint8_t     mode = data ? keycode_section_override(data, &s, keycode) : HOLD_MODE_KEYBOARD;
    return mode == HOLD_MODE_KEYBOARD ? hold_mode : mode;
}

static uint8_t tap_hold_mode(const behaviour_t *b) {
    return b->entry[2] == HOLD_MODE_KEYBOARD ? hold_mode : b->entry[2];
}

uint16_t custom_keycodes_translate(uint16_t keycode) {
#if defined(TAP_DANCE_ENABLE)
    behaviour_t b;
    if (in_block(keycode) && tap_hold(keycode - CUSTOM_BASE, &b)) return QK_TAP_DANCE + (keycode - CUSTOM_BASE);
#endif
    return keycode;
}

const keycode_section_t *custom_keycodes_factory(void) {
    return factory_ok ? &factory : NULL;
}

// ---- doing a keycode: a tap / hold's action, or a macro's step

static void macro_start(const behaviour_t *b, keypos_t key);

// presses or releases keycode as a key of its own would: qmk's keycodes through their action (so MO() holds a layer),
// the keyboard's and the keymap's own through process_record_kb, a text or macro starting it (on press). a tap / hold
// does nothing here: they don't nest
static void key_event(uint16_t keycode, bool pressed, keypos_t key) {
    if (keycode == KC_NO || keycode == KC_TRNS) return;
    if (in_block(keycode)) {
        behaviour_t b;
        if (pressed && behaviour(keycode - CUSTOM_BASE, &b) && b.entry[1] == KEYCODE_ENTRY_MACRO) macro_start(&b, key);
        return;
    }
    keyrecord_t record = {.event = {.key = key, .time = timer_read() | 1, .type = KEY_EVENT, .pressed = pressed}};
    if (keycode >= QK_KB && keycode <= QK_USER_MAX) {
        process_record_kb(keycode, &record);
        return;
    }
    process_action(&record, action_for_keycode(keycode));
}

static void key_tap(uint16_t keycode, keypos_t key) {
    key_event(keycode, true, key);
    key_event(keycode, false, key);
}

// ---- macros and text: one step a pass from housekeeping, waits on a timer, so a macro never stalls the scan

static struct {
    bool           playing;
    bool           waiting;
    bool           in_text; // at points at the next character
    const uint8_t *pool;    // the section's, good until the file in use changes (custom_keycodes_file_changed)
    uint16_t       at, end;
    uint16_t       wait_from, wait_ms;
    keypos_t       key;
    uint16_t       downs[MACRO_DOWNS_MAX];
    uint8_t        down_count;
} macro;

static uint16_t get16(const uint8_t *p) {
    return ((uint16_t)p[0] << 8) | p[1];
}

static void macro_start(const behaviour_t *b, keypos_t key) {
    if (macro.playing) return; // one at a time: a second is ignored
    const uint16_t at = keycode_entry_macro_at(b->entry);
    macro              = (typeof(macro)){.playing = true, .pool = b->pool, .at = at, .end = at + keycode_entry_macro_size(b->entry), .key = key};
}

// releases what its down steps left held
static void macro_stop(void) {
    if (!macro.playing) return;
    macro.playing = false;
    while (macro.down_count > 0) key_event(macro.downs[--macro.down_count], false, macro.key);
}

static void macro_task(void) {
    if (!macro.playing) return; // idle: no timer read
    if (macro.waiting) {
        if (timer_elapsed(macro.wait_from) < macro.wait_ms) return;
        macro.waiting = false;
    }
    if (macro.in_text) {
        const char c = (char)macro.pool[macro.at++];
        if (c) {
            send_char(c);
        } else {
            macro.in_text = false;
        }
        return;
    }
    if (macro.at >= macro.end) {
        macro_stop();
        return;
    }
    const uint8_t tag = macro.pool[macro.at++];
    if (tag == MACRO_STEP_TEXT) {
        macro.in_text = true;
        return;
    }
    const uint16_t value = get16(&macro.pool[macro.at]); // checked when loaded: every other step has two bytes
    macro.at += 2;
    switch (tag) {
        case MACRO_STEP_TAP:
            key_tap(value, macro.key);
            break;
        case MACRO_STEP_DOWN:
            if (macro.down_count < MACRO_DOWNS_MAX) {
                key_event(value, true, macro.key);
                macro.downs[macro.down_count++] = value;
            } else {
                key_tap(value, macro.key);
            }
            break;
        case MACRO_STEP_UP:
            for (uint8_t i = 0; i < macro.down_count; i++) {
                if (macro.downs[i] == value) {
                    macro.downs[i] = macro.downs[--macro.down_count];
                    break;
                }
            }
            key_event(value, false, macro.key);
            break;
        case MACRO_STEP_WAIT:
            macro.wait_ms   = value;
            macro.wait_from = timer_read();
            macro.waiting   = true;
            break;
    }
}

void custom_keycodes_file_changed(void) {
    macro_stop();
}

bool custom_keycodes_process(uint16_t keycode, keyrecord_t *record) {
    if (!in_block(keycode)) return true;
    // a text or macro (a tap / hold arrives as its TD()); a number past the behaviours in use does nothing
    behaviour_t b;
    if (record->event.pressed && behaviour(keycode - CUSTOM_BASE, &b) && b.entry[1] == KEYCODE_ENTRY_MACRO) {
        macro_start(&b, record->event.key);
    }
    return false;
}

// ---- tap / holds: qmk's tap dance, and the keys held back behind one

// set when qmk's tap dance has taken a tap / hold's press (its on_each_tap), not when the press arrives: qmk's tapping
// can still be holding it behind a mod-tap then (a roll from a home-row mod), and holding keys back here meanwhile would
// keep that mod-tap from deciding
static struct {
    bool     down; // a tap / hold's key is down and it isn't decided: the keys after it are held back
    keypos_t key;
    uint8_t  index;
} dance;

static keypos_t   dance_keys[CUSTOM_KEYCODES_MAX_BEHAVIOURS]; // each tap / hold's key, as its press arrived
static uint8_t    dance_serial; // counts the tap / holds started, so a replay can tell a new one from the one it decides
static keyevent_t held_back[HELD_BACK_MAX];
static uint8_t    held_count;
static bool       replaying;
static bool       decide_now;        // permissive: a key went down and up inside the hold
static bool       hold_on_interrupt; // the replay deciding it: the interrupt is a hold (else it's a tap)

static bool held_back_press(keypos_t key) {
    for (uint8_t i = 0; i < held_count; i++) {
        if (held_back[i].pressed && KEYEQ(held_back[i].key, key)) return true;
    }
    return false;
}

bool custom_keycodes_is_replay(void) {
#if defined(TAP_DANCE_ENABLE)
    return replaying;
#else
    return false;
#endif
}

bool custom_keycodes_pre_process(uint16_t keycode, keyrecord_t *record) {
#if defined(TAP_DANCE_ENABLE)
    const keyevent_t event = record->event;
    if (!IS_EVENT(event)) return true;
    if (event.pressed && IS_QK_TAP_DANCE(keycode) && QK_TAP_DANCE_GET_INDEX(keycode) < CUSTOM_KEYCODES_MAX_BEHAVIOURS) {
        dance_keys[QK_TAP_DANCE_GET_INDEX(keycode)] = event.key;
    }
    if (dance.down && KEYEQ(event.key, dance.key)) return true; // its release goes on to the tap dance, which decides
    // keys after an undecided tap / hold wait for it, and the ones after them too, so they stay in order. a person can't
    // type HELD_BACK_MAX in a term; past it a key goes straight on
    if (!replaying && (dance.down || held_count > 0) && held_count < HELD_BACK_MAX) {
        held_back[held_count++] = event;
        if (dance.down && !event.pressed && held_back_press(event.key)) {
            behaviour_t b;
            if (tap_hold(dance.index, &b) && tap_hold_mode(&b) == HOLD_MODE_PERMISSIVE) decide_now = true;
        }
        return false;
    }
#endif
    return true;
}

// replays the held-back keys once the tap / hold is decided (or, permissive, to decide it: the first press interrupts
// it while its key is down, which is a hold). stops if a replayed key starts another undecided tap / hold
static void held_back_task(void) {
    if (held_count == 0 || (dance.down && !decide_now)) return;
    hold_on_interrupt = decide_now;
    decide_now        = false;
    replaying         = true;
    const uint8_t serial = dance_serial;
    uint8_t       done   = 0;
    while (done < held_count) {
        action_exec(held_back[done++]);
        if (!dance.down || dance_serial != serial) hold_on_interrupt = false; // decided: only that interrupt holds it
        if (dance.down && dance_serial != serial) break; // a replayed key started another tap / hold: the rest wait for it
    }
    replaying         = false;
    hold_on_interrupt = false;
    memmove(&held_back[0], &held_back[done], (held_count - done) * sizeof(held_back[0]));
    held_count -= done;
}

#if defined(TAP_DANCE_ENABLE)
// what each tap / hold holds while its key is down, by behaviour, so its reset releases that even if the file changed
static struct {
    bool     in_use;
    uint8_t  index;
    uint16_t keycode;
} holds[DANCE_HOLDS_MAX];

// held while the key is down: a modifier or a layer key (MO() holds the layer), or the keyboard's own. anything else is
// tapped once when it's decided, so a shortcut doesn't repeat while the key is held
static bool holdable(uint16_t keycode) {
    return IS_MODIFIER_KEYCODE(keycode) || IS_QK_MOMENTARY(keycode) || IS_QK_LAYER_MOD(keycode) || IS_QK_MOD_TAP(keycode) || IS_QK_LAYER_TAP(keycode) ||
           (IS_QK_MODS(keycode) && QK_MODS_GET_BASIC_KEYCODE(keycode) == KC_NO) || (keycode >= QK_KB && keycode < CUSTOM_BASE);
}

static void decide(tap_dance_state_t *state, bool held) {
    behaviour_t b;
    if (!tap_hold(state->index, &b)) return;
    const uint16_t tap = keycode_entry_action(b.entry, TAP_HOLD_TAP), hold = keycode_entry_action(b.entry, TAP_HOLD_HOLD);
    const uint16_t twice = keycode_entry_action(b.entry, TAP_HOLD_DOUBLE_TAP), tap_then_hold = keycode_entry_action(b.entry, TAP_HOLD_TAP_THEN_HOLD);
    uint16_t       action = tap;
    uint8_t        taps   = 1;
    if (state->count == 1 && held && hold) {
        action = hold;
    } else if (state->count == 2 && held && tap_then_hold) {
        action = tap_then_hold;
    } else if (state->count == 2 && twice) {
        action = twice;
    } else if (state->count >= 2) {
        taps = state->count; // no action of its own: the tap, as many times as it was tapped
        held = false;
    } else {
        held = false; // tapped, or held with no hold
    }
    if (held && holdable(action)) {
        for (uint8_t i = 0; i < DANCE_HOLDS_MAX; i++) {
            if (!holds[i].in_use) {
                holds[i] = (typeof(holds[i])){true, state->index, action};
                key_event(action, true, dance.key);
                return;
            }
        }
    }
    while (taps--) key_tap(action, dance.key);
}

// its press: undecided while its key is down, so the keys after it wait (custom_keycodes_pre_process)
void custom_keycodes_dance_tap(tap_dance_state_t *state, void *user_data) {
    if (state->index >= CUSTOM_KEYCODES_MAX_BEHAVIOURS) return;
    dance = (typeof(dance)){.down = true, .key = dance_keys[state->index], .index = state->index};
    dance_serial++;
}

// released: decided at once when nothing can follow (no double tap or tap-then-hold, or this was the second tap), so a
// plain tap / hold's tap doesn't wait out the term
void custom_keycodes_dance_release(tap_dance_state_t *state, void *user_data) {
    if (dance.index == state->index) dance.down = false; // up: the keys after it go on (one interrupts a double tap's wait)
    if (state->finished) return; // decided already (held past the term, or interrupted): qmk still calls this on its release
    behaviour_t b;
    if (!tap_hold(state->index, &b)) {
        state->finished = true;
        return;
    }
    const bool more = keycode_entry_action(b.entry, TAP_HOLD_DOUBLE_TAP) || keycode_entry_action(b.entry, TAP_HOLD_TAP_THEN_HOLD);
    if (state->count >= 2 || !more) {
        // as qmk's own finish does: the mods held and the one-shot mods pending when it went down apply to it; its reset
        // takes them off again
        add_weak_mods(state->weak_mods);
#    ifndef NO_ACTION_ONESHOT
        add_mods(state->oneshot_mods);
#    endif
        send_keyboard_report();
        decide(state, false);
        state->finished = true;
    }
}

// the term passed (held if its key is still down), or another key went down: a key not held back (one qmk's tapping
// let through with it) taps it, as qmk's own tap dance examples do; the replay deciding it (permissive) holds it
void custom_keycodes_dance_finished(tap_dance_state_t *state, void *user_data) {
    decide(state, state->pressed && (!state->interrupted || hold_on_interrupt));
    if (dance.index == state->index) dance.down = false;
}

void custom_keycodes_dance_reset(tap_dance_state_t *state, void *user_data) {
    for (uint8_t i = 0; i < DANCE_HOLDS_MAX; i++) {
        if (holds[i].in_use && holds[i].index == state->index) {
            holds[i].in_use = false;
            key_event(holds[i].keycode, false, dance.key);
        }
    }
}

// every number in the block is a tap dance as far as qmk can tell, so a dance under way when the file changes never
// loses its state; the callbacks do nothing for one that isn't a tap / hold
uint16_t tap_dance_count(void) {
    return CUSTOM_KEYCODES_MAX_BEHAVIOURS;
}

extern tap_dance_action_t tap_dance_actions[]; // keymap.c

tap_dance_action_t *tap_dance_get(uint16_t tap_dance_idx) {
    return &tap_dance_actions[0];
}
#endif

// ---- qmk's per-key hooks

uint16_t get_tapping_term(uint16_t keycode, keyrecord_t *record) {
    behaviour_t b;
    if (IS_QK_TAP_DANCE(keycode) && tap_hold(QK_TAP_DANCE_GET_INDEX(keycode), &b) && keycode_entry_term(b.entry)) {
        return keycode_entry_term(b.entry);
    }
    return g_tapping_term;
}

bool get_permissive_hold(uint16_t keycode, keyrecord_t *record) {
    return keycode_hold_mode(keycode) == HOLD_MODE_PERMISSIVE;
}

// ---- main loop

void custom_keycodes_post_init(void) {
    factory_ok = keycode_section_check(factory_keycodes, factory_keycodes_size, CUSTOM_KEYCODES_MAX_BEHAVIOURS, CUSTOM_KEYCODES_MAX_OVERRIDES,
                                       CUSTOM_KEYCODES_MAX_POOL, NULL, &factory);
    user_eeprom_t eeprom;
    eeconfig_read_user_datablock_field(eeprom, tapping_term);
    eeconfig_read_user_datablock_field(eeprom, oneshot_timeout);
    eeconfig_read_user_datablock_field(eeprom, hold_mode);
    g_tapping_term             = setting16(eeprom.tapping_term, TAPPING_TERM, TAPPING_TERM_MIN, TAPPING_TERM_MAX);
    custom_keycodes_oneshot_ms = setting16(eeprom.oneshot_timeout, ONESHOT_TIMEOUT_DEFAULT, ONESHOT_TIMEOUT_MIN, ONESHOT_TIMEOUT_MAX);
    if (eeprom.hold_mode == HOLD_MODE_VIAL || eeprom.hold_mode == HOLD_MODE_PERMISSIVE) hold_mode = eeprom.hold_mode;
}

void custom_keycodes_task(void) {
    held_back_task();
    macro_task();
}
