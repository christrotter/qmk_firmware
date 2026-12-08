// Copyright 2023 QMK
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "arcboard_mk22.h"
#include "keymap.h"

#if defined(RAW_ENABLE)
    #include "hid_functionality.h"
#endif

#if defined(CLOCK_ENABLE)
    #include "clock.h"
#endif

#if defined(APP_PROFILE_ENABLE)
    #include "app_profile.h"
#endif

#if defined(POINTING_DEVICE_ENABLE)
    #include "pointing.c"
#endif

#if defined(HAPTIC_ENABLE)
    #include "haptics.c"
#endif

#if defined(QUANTUM_PAINTER_ENABLE)
    #include "ui.c"
#endif

#if defined(ENCODER_MAP_ENABLE)
    #include "encoders.c"
#endif

#if defined(AUDIO_ENABLE)
    #include "piezo.c"
#endif

uint16_t alt_tab_timer = 0;
uint16_t sup_alt_tab_timer = 0;

// each subsystem's init lives in its own file; this hook only calls them, so none is lost when another is disabled
void keyboard_post_init_user(void) {
#if defined(HAPTIC_ENABLE)
    haptics_post_init();
#endif
#if defined(QUANTUM_PAINTER_ENABLE)
    ui_post_init();
#endif
#if defined(CLOCK_ENABLE)
    clock_post_init();
#endif
#if defined(APP_PROFILE_ENABLE)
    app_profile_post_init();
#endif
}


/*
template
    [_LAYER] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
*/

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_QWERTY] = LAYOUT(
        KC_TILD, LGUI(KC_1), _______, KC_TAB_L, _______, AM_Toggle,        KC_MACSHOT,KC_CHROMEWIN,KC_TAB_R,MAGIPLAY, LGUI(KC_9), KC_EQUAL,
        KC_TAB, KC_Q, KC_W, KC_E, KC_R, KC_T,                           KC_Y, KC_U, KC_I, KC_O, KC_P, KC_MINUS,
        _______, KC_A, KC_S, KC_D, KC_F, KC_G,                          KC_H, KC_J, KC_K, HOME_L, KC_QUOT, KC_SCLN,
        DRG_TOG, KC_Z, KC_X, KC_C, KC_V, KC_B,               LT(0,KC_N),HOME_M,KC_COMM,KC_DOT,KC_SLASH,OSM(MOD_LGUI),
        KC_BSPC, MO(_NAV), KC_DEL, KC_ESC, INPUT_CHG,                  KC_SPACE,  KC_ENTER,   MO(_SYMBOLS), MO(_NAV), OSL(_RECT),
        KC_L, AM_Toggle, SUP_ALT_TAB,                                               KC_CHROMEWIN, AM_Toggle, SUP_ALT_TAB,
        WHISP_REC, KC_ESC, OSM(MOD_LSFT), KC_FINDER, _______,           KC_UP, KC_RIGHT, KC_DOWN, KC_LEFT, _______
    ),
    [_MOUSE] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           KC_CHRMBACK,KC_CHRMFWD, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, MS_BTN1, MS_BTN3, MS_BTN2, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_SYMBOLS] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, KC_EXLM, KC_AT,   KC_LPRN, KC_RPRN, KC_AMPR,           KC_PPLS, KC_1,    KC_2,    KC_3,    KC_PMNS, KC_EQUAL,
        _______, KC_HASH, KC_DLR,  KC_LCBR, KC_RCBR, KC_GRV,            KC_PAST, KC_4,    KC_5,    KC_6,    KC_0,    KC_COMM,
        _______, KC_PERC, KC_CIRC, KC_LBRC, KC_RBRC, KC_PIPE,           KC_DOT,  KC_7,    KC_8,    KC_9,    KC_BSLS, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_NAV] = LAYOUT(
        OSL(_MGMT), _______, _______, _______, _______, _______,        _______, _______, KC_SFTARROW_U, _______, _______, OSL(_MGMT),
        _______, _______, _______, _______, _______, LT(0,KC_YAY),      KC_HOME, KC_ITRMSPCE_L, KC_UP, KC_ITRMSPCE_R, KC_END, _______,
        _______, _______, _______, _______, _______, _______,           KC_ALTARROW_L, KC_LEFT, KC_DOWN, KC_RIGHT, KC_ALTARROW_R, _______,
        _______, _______, _______, _______, _______, _______,           KC_SFTGUIARROW_L, KC_SFTALTARROW_L, KC_SFTARROW_D, KC_SFTALTARROW_R, KC_SFTGUIARROW_R, _______,
        _______, _______, _______, _______, KC_MACLOCK,                 _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_RECT] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           REC_6TH_TL, REC_6TH_TM, REC_6TH_TR, _______, REC_MINIMIZE, REC_MAXIMIZE,
        _______, _______, _______, _______, _______, _______,           REC_6TH_BL, REC_6TH_BM, REC_6TH_TR, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           REC_33_LEFT, REC_66_LEFT, REC_33_MID, REC_66_RIGHT, REC_33_RIGHT, _______,
        _______, _______, _______, _______, _______, _______,           REC_50_LEFT, REC_50_RIGHT, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_VSCODE] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, KC_MULTILNE, _______,                _______, _______, _______, _______, _______
    ),
    [_FUSION] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_CHROME] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, LGUI(KC_TILD), _______,              _______, _______, _______, _______, _______
    ),
    [_KICAD] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, KC_KICAD_INSPECT, _______,           _______, _______, _______, _______, _______
    ),
    // all transparent here: app_profile.c's keymap_key_to_keycode fills it from the live profile
    [_APP] = LAYOUT(
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______,           _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
    [_MGMT] = LAYOUT(
        EE_CLR,  QK_BOOT, _______, _______, _______, _______,           _______, _______, _______, _______, QK_BOOT, EE_CLR,
        _______, _______, _______, _______, UI_PALETTE, _______,        _______, _______, _______, _______, _______, _______,
        _______, _______, UI_SLEEP, _______, UI_MODE, _______,          _______, _______, _______, _______, _______, _______,
        _______, _______, _______, UI_CONFIG, _______, _______,         _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______, 
        _______, _______, _______,                                      _______, _______, _______,
        _______, _______, _______, _______, _______,                    _______, _______, _______, _______, _______
    ),
};

// the dpad isn't next in line after the keys, so it gets its own map: 4 leds per half, left half first
// ___t___ inherits from the layer below; base layer is blue
// visually they go counter-clockwise around the dpad, starting at 12 o'clock
const dpadmap dpadmaps[] = {
    [_QWERTY] = DPADMAP(___t___, SPRING, GREEN, RED,                         GREEN, GREEN, GREEN, GREEN),
    [_MOUSE]  = DPADMAP(___t___, ___t___, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_SYMBOLS] = DPADMAP(___t___, ___t___, ___t___, ___t___,            ___t___, ___t___, ___t___, ___t___),
    [_NAV]    = DPADMAP(___t___, ___t___, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_RECT]   = DPADMAP(___t___, ___t___, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_VSCODE] = DPADMAP(___t___, PURPLE, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_FUSION] = DPADMAP(___t___, ORANGE, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_CHROME] = DPADMAP(___t___, CYAN, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_KICAD]  = DPADMAP(___t___, PINK, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
    [_APP]    = DPADMAP(___t___, ___t___, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___), // from the profile, in rgb_ledmaps.c
    [_MGMT]   = DPADMAP(___t___, ___t___, ___t___, ___t___,             ___t___, ___t___, ___t___, ___t___),
};

const ledmap ledmaps[] = {
    [_QWERTY] = LEDMAP(
        CYAN, CYAN, ___t___, RED, SPRING, SPRING,                       ORANGE,   SPRING,   GREEN,    PINK,    CYAN,    CYAN,
        GOLD, ___t___, ___t___, ___t___, ___t___, ___t___,              ___t___, ___t___, ___t___, ___t___, ___t___, CYAN,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, HRM_ALT, ___t___, ___t___,
        ORANGE, ___t___, ___t___, ___t___, ___t___, ___t___,            ___t___, HRM_CTL, ___t___, ___t___, ___t___, HRM_GUI,
        RED, TOG_NAV, RED, RED, SPRING,                                 SPACE, ENTER, TOG_SYM, TOG_NAV, TOG_RECT
    ),
    [_MOUSE] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           RED,     GREEN, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, PINK,    PURPLE,  BLUE, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___,                    ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_SYMBOLS] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, GOLD, GREEN, PURPLE, PURPLE, GREEN,                    GREEN, CYAN, CYAN, CYAN, ___t___, ___t___,
        ___t___, CYAN, YELLOW, MAGENT, MAGENT, BLUE,                    GREEN, CYAN, CYAN, CYAN, CYAN, ___t___,
        ___t___, GOLD, GREEN, PINK, PINK, CYAN,                         RED, CYAN, CYAN, CYAN, GOLD, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___,                    ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_NAV] = LEDMAP(
        RED, ___t___, ___t___, ___t___, ___t___, ___t___,               ___t___, ___t___, ___t___, ___t___, ___t___, RED,
        ___t___, ___t___, ___t___, ___t___, ___t___, PURPLE,            GREEN,    CYAN,   GREEN,    CYAN,     RED, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           YELLOW,   GREEN,   GREEN,   GREEN,  YELLOW, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           PURPLE,  ORANGE,  ORANGE,  ORANGE,  PURPLE, ___t___,
        ___t___, ___t___, ___t___, ___t___, YELLOW,                     ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_RECT] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           GREEN, ORANGE, RED, ___t___, RED,    BLUE,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           GREEN, ORANGE, RED, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           RED, YELLOW, GREEN, YELLOW, RED, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           CYAN, PINK, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___,                    ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_VSCODE] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, PURPLE, ___t___,                     ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_FUSION] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ORANGE, ___t___,                     ___t___, ___t___, ___t___, ___t___, ___t___

    ),
    [_CHROME] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, CYAN, ___t___,                       ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_KICAD] = LEDMAP(
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, PINK, ___t___,                        ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_APP] = LEDMAP( // key leds don't take profile colours yet
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,           ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___,                    ___t___, ___t___, ___t___, ___t___, ___t___
    ),
    [_MGMT] = LEDMAP(
        RED, ORANGE, ___t___, ___t___, ___t___, ___t___,                ___t___, ___t___, ___t___, ___t___, ORANGE, RED,
        ___t___, ___t___, ___t___, ___t___, MAGENT, ___t___,            ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, BLUE, ___t___, CYAN, ___t___,                 ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, PURPLE, ___t___, ___t___,            ___t___, ___t___, ___t___, ___t___, ___t___, ___t___,
        ___t___, ___t___, ___t___, ___t___, ___t___,                    ___t___, ___t___, ___t___, ___t___, ___t___
    ),
};

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
#if defined(QUANTUM_PAINTER_ENABLE)
    if (record->event.pressed && IS_KEYEVENT(record->event)) {
        ui_keypress(keycode);
    }
#endif
    switch (keycode) {
        case ALT_TAB:
            if (record->event.pressed) {
              if (!kb_get_alt_tab_state()) {
                kb_set_alt_tab_active();
                register_code(KC_LGUI);
              }
              alt_tab_timer = timer_read();
              register_code(KC_TAB);
            } else {
              unregister_code(KC_TAB);
            }
            break;
        case SFT_ALT_TAB:
            if (record->event.pressed) {
              if (!kb_get_alt_tab_state()) {
                kb_set_alt_tab_active();
                register_code(KC_LGUI);
              }
              alt_tab_timer = timer_read();
              register_code(KC_LSFT);
              register_code(KC_TAB);
            } else {
              unregister_code(KC_TAB);
              unregister_code(KC_LSFT);
            }
            break;
        case SUP_ALT_TAB:
            if (record->event.pressed) {
              if (!kb_get_super_alt_tab_state()) {
                kb_set_super_alt_tab_active();
                register_code(KC_LGUI);
              }
              sup_alt_tab_timer = timer_read();
              register_code(KC_TAB);
            } else {
              unregister_code(KC_TAB);
            }
            break;
        case LT(0,KC_YAY):
            if (record->event.pressed) {
                SEND_STRING("\\o/");
                return false;
            }
            return true;
        case LT(0,KC_N):
            if (!record->tap.count && record->event.pressed) {
                tap_code16(LCMD(LSFT(KC_N))); // hold for command+letter
                return false;
            }
            return true;
        case LT(0,KC_MPLY):
            if (!record->tap.count && record->event.pressed) {
                tap_code16(KC_MNXT); // hold for command+letter
                return false;
            }
            return true;
        case KC_PD_LAYER:
            if (record->event.pressed) {
                // xprintf("KC_PD_LAYER pressed\n");
                #if defined(RAW_ENABLE)
                    cycle_pedal_layer();
                #endif
                return false;
            }
            return true;
        case KC_FINDER:
            if (record->event.pressed) {
                tap_code16(LCMD(KC_SPACE));
                return false;
            }
            return true;
        case AM_Toggle:
            if(record->event.pressed) { // key down
                auto_mouse_toggle();
                // unlocking only clears the toggle; core would then wait AUTO_MOUSE_TIME before dropping the layer,
                // so drop it now the way any non-mouse key does (also starts AUTO_MOUSE_DELAY so a ball nudge can't relatch it)
                if (!get_auto_mouse_toggle()) {
                    auto_mouse_reset_trigger(true);
                }
                return false;
            } // do nothing on key up
            return true; // prevent further processing of keycode
#if defined(QUANTUM_PAINTER_ENABLE)
        case UI_MODE:
            if (record->event.pressed) {
                ui_cycle_panel_mode();
            }
            return false;
        case UI_CONFIG:
            if (record->event.pressed) {
                ui_toggle_config();
            }
            return false;
        case UI_PALETTE:
            if (record->event.pressed) {
                ui_cycle_sparkle_palette();
            }
            return false;
        case UI_SLEEP:
            if (!record->event.pressed) {
                ui_sleep(true);
            }
            return false;
        case KC_MACLOCK:
            // the mac locks itself, so no screensaver; the key still goes through
            if (!record->event.pressed) {
                ui_sleep(false);
            }
            return true;
#endif
    }
    return true;
}

// the slave's only per-scan user hook: it plays its part of the chime
void matrix_slave_scan_user(void) {
#if defined(AUDIO_ENABLE)
  piezo_task();
#endif
}

void matrix_scan_user(void) {
#if defined(AUDIO_ENABLE)
  piezo_task();
#endif
#if defined(RAW_ENABLE)
  wled_mouse_task();
#endif
  if (kb_get_alt_tab_state()) {
    if (timer_elapsed(alt_tab_timer) > 1000) {
      kb_set_alt_tab_off();
      unregister_code(KC_LGUI);
    }
  }
  if (kb_get_super_alt_tab_state()) {
    if (timer_elapsed(sup_alt_tab_timer) > 50) {
      kb_set_super_alt_tab_off();
      unregister_code(KC_LGUI);
    }
  }
}

layer_state_t layer_state_set_user(layer_state_t state) {
    #if defined(RAW_ENABLE)
        xprintf("Layer changed to: %u\n", state);
        send_wled_layer(state);
    #endif
    return state;
}