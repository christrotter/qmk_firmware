// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H

// the config.h define has to be a plain number (core uses it without the layer enum), so catch it drifting from _MOUSE
_Static_assert(AUTO_MOUSE_DEFAULT_LAYER == _MOUSE, "AUTO_MOUSE_DEFAULT_LAYER must equal _MOUSE");

#include "pointing_layers.h"
#include "layers_run.h"
#include "input_test.h"
#include "motion.h"

// a field's value on the highest active layer that sets it, TB_UNSET when none does
static uint16_t pointing_field(layer_state_t state, uint8_t field) {
    const layer_state_t active = state | default_layer_state;
    for (int8_t layer = get_highest_layer(active); layer >= 0; layer--) {
        if (!(active & ((layer_state_t)1 << layer)) && layer != 0) continue;
        const uint16_t value = layer_at(layer)->trackball[field];
        if (value != TB_UNSET) return value;
    }
    return TB_UNSET;
}

static layer_state_t pointing_state; // the last state worked out, for a change of a layer

// the trackballs' settings for a layer state, over the defaults, to arcboard_mk22.c (which applies them outside
// layer_state_set). cheap: a walk of the active layers per field, on a layer change
void pointing_layers_update(layer_state_t state) {
    pointing_state = state;
    kb_pointing_t p;
    kb_pointing_defaults(&p);
    for (uint8_t ball = 0; ball < KB_BALLS; ball++) {
        const uint8_t       index = ball == KB_BALL_RIGHT ? TB_RIGHT : TB_LEFT;
        kb_ball_settings_t *b     = &p.ball[ball];
        uint16_t            v;
        if ((v = pointing_field(state, TB_FIELD(index, TB_MODE))) != TB_UNSET) b->mode = v;
        if ((v = pointing_field(state, TB_FIELD(index, TB_CPI))) != TB_UNSET) b->cpi = v * 100;
        if ((v = pointing_field(state, TB_FIELD(index, TB_SCROLL_CPI))) != TB_UNSET) b->scroll_cpi = v * 100;
        if ((v = pointing_field(state, TB_FIELD(index, TB_DIVISOR))) != TB_UNSET) b->divisor = v;
        if ((v = pointing_field(state, TB_FIELD(index, TB_INVERT_X))) != TB_UNSET) b->invert_x = v;
        if ((v = pointing_field(state, TB_FIELD(index, TB_INVERT_Y))) != TB_UNSET) b->invert_y = v;
        if ((v = pointing_field(state, TB_FIELD(index, TB_SWAP))) != TB_UNSET) b->swap = v;
    }
    uint16_t v;
    if ((v = pointing_field(state, TB_FIELD(TB_AUTOMOUSE, TB_AUTOMOUSE_ON))) != TB_UNSET) p.automouse = v;
    if ((v = pointing_field(state, TB_FIELD(TB_AUTOMOUSE, TB_AUTOMOUSE_TIMEOUT))) != TB_UNSET) p.automouse_timeout = v;
    kb_set_pointing(&p);
}

void pointing_layers_changed(void) {
    pointing_layers_update(pointing_state);
}

void pointing_device_init_user(void) {
    set_auto_mouse_layer(AUTO_MOUSE_DEFAULT_LAYER);
    set_auto_mouse_enable(true);
    pointing_layers_update(layer_state);
}

// each ball's report before the layers' settings: the input test's while that's on, else a copy for the recording
bool kb_ball_report_user(kb_ball_t ball, uint16_t cpi, const report_mouse_t *report) {
    if (!input_test_ball(ball, cpi, report->x, report->y)) return false;
    motion_ball(ball, cpi, report->x, report->y);
    return true;
}

// each poll, after both balls
report_mouse_t pointing_device_task_user(report_mouse_t report) {
    motion_poll();
    return report;
}

#if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
// alt-tab leaves the automouse alone: it neither ends it (a non-mouse key would, blanking its fin and wled) nor keeps
// it going (a mouse key would, while held, then restart the timeout). so while the mouse layer is up it's reported as
// a mouse key, which skips the reset, and core's mouse key count is moved the other way first, as process_auto_mouse
// calls auto_mouse_keyevent (+1 on press, -1 on release) straight after this returns true. with the layer down it
// stays a normal key, so it can't raise the layer
bool is_mouse_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case ALT_TAB:
        case SFT_ALT_TAB:
        case SUP_ALT_TAB:
            if (!layer_state_is(get_auto_mouse_layer())) {
                return false;
            }
            set_auto_mouse_key_tracker(get_auto_mouse_key_tracker() + (record->event.pressed ? -1 : 1));
            return true;
        default:
            return false;
    }
}
#endif