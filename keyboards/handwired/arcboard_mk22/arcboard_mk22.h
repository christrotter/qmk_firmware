// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"
#include "color.h"
#include QMK_KEYBOARD_H

// really want to have these in the keymap....
enum userspace_layers {
    _QWERTY             = 0,
    FIRST_DEFAULT_LAYER = 0,
    // a higher layer wins for keys, the layer label, the layer fin and wled. the app layer sits just above the base
    // and below everything else, because the host leaves it on whenever the focused app has a profile: above it, held
    // layers like nav would be hidden by it. mouse sits above it so it shows while the automouse is up
    _APP, // app profiles: takes on the focused app's controls from qmk-hid-host (app_profile.c)
    _MOUSE,
    _SYMBOLS,
    _NAV,
    _RECT,
    _MGMT,
};

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    #include "rgb_ledmaps.h"
#endif

#define _MACROS _MOUSE

// Just a handy defines to make our ledmaps look better
// braces work here because
#define RED \
    { HSV_RED }
#define CORAL \
    { HSV_CORAL }
#define ORANGE \
    { HSV_ORANGE }
#define GOLDEN \
    { HSV_GOLDENROD }
#define GOLD \
    { HSV_GOLD }
#define YELLOW \
    { HSV_YELLOW }
#define CHART \
    { HSV_CHARTREUSE }
#define GREEN \
    { HSV_GREEN }
#define SPRING \
    { HSV_SPRINGGREEN }
#define TURQ \
    { HSV_TURQUOISE }
#define TEAL \
    { HSV_TEAL }
#define CYAN \
    { HSV_CYAN }
#define AZURE \
    { HSV_AZURE }
#define BLUE \
    { HSV_BLUE }
#define PURPLE \
    { HSV_PURPLE }
#define MAGENT \
    { HSV_MAGENTA }
#define PINK \
    { HSV_PINK }
#define BLACK \
    { HSV_BLACK }

#if defined(POINTING_DEVICE_ENABLE)
    enum board_keycodes {
        // kept clear of SAFE_RANGE, where the keymap's own keycodes start. 0xFFF1 rather than 0xFFF0, as it was when
        // an unused hold variant sat at 0xFFF0, so app profiles that name it by number keep working
        DRAGSCROLL_MODE_TOGGLE = 0xFFF1,
    };
    #define DRG_TOG DRAGSCROLL_MODE_TOGGLE

    bool kb_get_pointer_dragscroll_enabled(void);
    void kb_set_pointer_dragscroll_enabled(bool enable);
    bool kb_get_auto_mouse_active(void);

    // the trackball cpi settings, defaulting to their config.h defines: right = mouse (PMW33XX_CPI), left = always
    // scroll (LEFT_SCROLL_CPI), dragscroll = the right trackball while DRG_TOG is on (DRAGSCROLL_CPI)
    typedef enum {
        KB_CPI_RIGHT,
        KB_CPI_LEFT,
        KB_CPI_DRAGSCROLL,
        KB_CPI_COUNT,
    } kb_cpi_t;
    // the setting in use; the slave gets the master's over the kb config sync
    uint16_t kb_get_cpi(kb_cpi_t which);
    // master: moves a setting by steps of the sensor's increment (PMW33XX_CPI_STEP), within its range, and applies it at
    // once. both halves save it in the eeprom's kb block
    void kb_step_cpi(kb_cpi_t which, int8_t steps);
#endif // POINTING_DEVICE_ENABLE

bool kb_get_super_alt_tab_state(void);
void kb_set_super_alt_tab_active(void);
void kb_set_super_alt_tab_off(void);

bool kb_get_alt_tab_state(void);
void kb_set_alt_tab_active(void);
void kb_set_alt_tab_off(void);

void keyboard_post_init_transport_sync(void);
void housekeeping_task_transport_sync(void);

void matrix_init_sub_kb(void);
void matrix_scan_sub_kb(void);

