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
    _APP, // app profiles: takes on the focused app's controls from the computer (layers_run.c)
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
    // whether the host gets the trackballs' own motion to keep (the keymap's motion.c). off unless it's set in the app
    bool kb_motion_recorded(void);

    // what the layers set for the trackballs (trackball-and-haptics.md, T1): the keymap works it out on a layer change
    // and hands it over with kb_set_pointing; the CPIs and the automouse timeout are applied on the next housekeeping
    // pass, outside layer_state_set
    typedef enum { KB_BALL_RIGHT, KB_BALL_LEFT, KB_BALLS } kb_ball_t;
    typedef enum { KB_BALL_POINTER, KB_BALL_SCROLL, KB_BALL_OFF, KB_BALL_MODES } kb_ball_mode_t;
    typedef struct {
        uint8_t  mode;    // kb_ball_mode_t
        uint16_t cpi;     // 0: the global setting for the mode (kb_cpi_t: pointer RIGHT; scroll LEFT or DRAGSCROLL)
        uint16_t scroll_cpi; // while it scrolls; 0: cpi, or the global one (ball_cpi)
        uint8_t  divisor; // sensor counts per scroll step, 1 or more
        bool     invert_x, invert_y, swap; // after the mode: the pointer's x and y, or the scroll's
    } kb_ball_settings_t;
    typedef struct {
        kb_ball_settings_t ball[KB_BALLS];
        bool               automouse;         // a ball in pointer mode raises the automouse layer
        uint16_t           automouse_timeout; // ms
    } kb_pointing_t;
    // the settings with no layer setting anything: right pointer, left scroll, config.h's divisor and automouse
    void kb_pointing_defaults(kb_pointing_t *p);
    void kb_set_pointing(const kb_pointing_t *p);
    // each ball's report on the master, before the layers' settings, with its sensor's cpi now. false empties it: no
    // pointer, scroll or auto mouse from that ball (the keymap's input test). the default keeps every report
    bool kb_ball_report_user(kb_ball_t ball, uint16_t cpi, const report_mouse_t *report);
#endif // POINTING_DEVICE_ENABLE

#ifdef HAPTIC_ENABLE
    // the kind of haptic motor on this board, the same on both halves. an erm driven as an lra hardly moves
    typedef enum { KB_HAPTIC_LRA, KB_HAPTIC_ERM, KB_HAPTIC_MOTORS } kb_haptic_motor_t;
    // and what it needs from the drv2605l, as it's saved and sent (haptics.md, "the motors' values"). a byte that's 0, or
    // out of range, is the keyboard config.h's value for that kind
    typedef enum { KB_HAPTIC_LRA_RATED, KB_HAPTIC_LRA_PEAK, KB_HAPTIC_LRA_RESONANCE, KB_HAPTIC_LRA_FEEDBACK, KB_HAPTIC_LRA_DRIVE, KB_HAPTIC_LRA_SAMPLE, KB_HAPTIC_LRA_BLANKING, KB_HAPTIC_LRA_DISSIPATION } kb_haptic_lra_t;
    typedef enum { KB_HAPTIC_ERM_VOLTS, KB_HAPTIC_ERM_LIBRARY, KB_HAPTIC_ERM_OVERDRIVE, KB_HAPTIC_ERM_BRAKING } kb_haptic_erm_t;
    typedef struct {
        uint8_t kind; // kb_haptic_motor_t
        uint8_t drive[8]; // by kb_haptic_lra_t or kb_haptic_erm_t. a plain number, so the split link's fingerprint has it (build_info.py)
    } kb_haptic_t;
    // sets this half's drv2605l up for it: a few ms of i2c when it changes, else nothing
    void kb_set_haptic_motor(const kb_haptic_t *motor);
#endif // HAPTIC_ENABLE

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

