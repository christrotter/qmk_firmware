// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include QMK_KEYBOARD_H

#define XXX KC_NO
#define __LED__ KC_NO

#define KC_CAD	LALT(LCTL(KC_DEL))
#define KC_MACLOCK	LGUI(LCTL(KC_Q))
#define KC_MACSHOT	LGUI(LSFT(KC_4))
// move between mac workspaces
#define KC_SPCLEFT	LCTL(KC_LEFT)
#define KC_SPCRGHT	LCTL(KC_RIGHT)
#define KC_ITRMSPCE_L  LGUI(KC_LEFT) // iterm switch spaces left
#define KC_ITRMSPCE_R  LGUI(KC_RIGHT) // iterm switch spaces right
#define KC_ITRMPANE_L  LGUI(LSFT(KC_LEFT)) // iterm switch panes left
#define KC_ITRMPANE_R  LGUI(LSFT(KC_RIGHT)) // iterm switch panes right
// move between tabs // this sort of worked...
#define KC_TAB_L	LGUI(LALT(KC_LEFT))
#define KC_TAB_R	LGUI(LALT(KC_RIGHT))
#define KC_CHROMEWIN LGUI(KC_TILD)


#define KC_CHRMBACK LGUI(KC_LBRC)
#define KC_CHRMFWD  LGUI(KC_RBRC)

#define INPUT_CHG LCTL(LALT(LSFT(KC_V)))

// rectangle macros; for moving things around on the monitors
// #define REC_LEFT_HALF       LCTL(LALT(KC_LEFT))
// #define REC_RIGHT_HALF      LCTL(LALT(KC_RIGHT))
#define REC_MAXIMIZE        LCTL(LALT(KC_ENTER))
#define REC_MINIMIZE        LGUI(KC_M)
#define REC_33_LEFT         LCTL(LALT(KC_D))
#define REC_50_LEFT         LCTL(LALT(KC_LEFT))
#define REC_66_LEFT         LCTL(LALT(KC_E))
#define REC_33_MID          LCTL(LALT(KC_F))
#define REC_33_RIGHT        LCTL(LALT(KC_G))
#define REC_50_RIGHT        LCTL(LALT(KC_RIGHT))
#define REC_66_RIGHT        LCTL(LALT(KC_T))

// rectangle quadrants
#define REC_TOP_RIGHT        LCTL(LALT(KC_W))
#define REC_BOT_RIGHT        LCTL(LALT(KC_W))
#define REC_TOP_LEFT        LCTL(LALT(KC_W))
#define REC_BOT_LEFT        LCTL(LALT(KC_W))

// rectangle sixths
#define REC_6TH_TL        LGUI(LALT(LSFT(KC_1)))
#define REC_6TH_TM        LGUI(LALT(LSFT(KC_2)))
#define REC_6TH_TR        LGUI(LALT(LSFT(KC_3)))
#define REC_6TH_BL        LGUI(LALT(LSFT(KC_4)))
#define REC_6TH_BM        LGUI(LALT(LSFT(KC_5)))
#define REC_6TH_BR        LGUI(LALT(LSFT(KC_6)))

// #define REC_LEFT_HALF       LCTL(LALT(KC_LEFT))
// #define REC_PREV_MONITOR    LCTL(LALT(LGUI(KC_LEFT)))
// #define REC_NEXT_MONITOR    LCTL(LALT(LGUI(KC_RIGHT)))

// we want to handle word movement (nav) and word select (symbols) on the arrow cluster
// KC_LEFT, KC_UP, KC_DOWN, KC_RIGHT
#define KC_SFTGUIARROW_L    LGUI(LSFT(KC_LEFT))
#define KC_SFTGUIARROW_R    LGUI(LSFT(KC_RIGHT))
#define KC_ALTARROW_L       LALT(KC_LEFT)
#define KC_ALTARROW_R       LALT(KC_RIGHT)
#define KC_SFTALTARROW_L    LALT(LSFT(KC_LEFT))
#define KC_SFTALTARROW_R    LALT(LSFT(KC_RIGHT))
#define KC_SFTARROW_U       LSFT(KC_UP)
#define KC_SFTARROW_D       LSFT(KC_DOWN)

#define ZOOM_IN LGUI(KC_PLUS)
#define ZOOM_OUT LGUI(KC_MINUS)

#define SHEET_LEFT LALT(KC_UP)
#define SHEET_RIGHT LALT(KC_DOWN)

#define ZOOM_MUTE   LSFT(LGUI(KC_COMM))
#define ZOOM_VID    LSFT(LGUI(KC_DOT))

#define MEET_HAND   LGUI(LCTL(KC_H))
#define MEET_MUTE   LGUI(KC_D)
#define MEET_VID    LGUI(KC_E)


// single button to reset layer
#define KC_LAYRST TO(_QWERTY)

// the keymap's own keycodes, numbered from SAFE_RANGE in this order. a list macro, so app_profile.c can report each
// one's name and number to qmk-hid-host, and profiles can use them by name even after the order changes
#define CUSTOM_KEYCODE_LIST(X) \
    X(KC_YAY)                  \
    X(ALT_TAB)                 \
    X(SFT_ALT_TAB)             \
    X(SUP_ALT_TAB)             \
    X(KC_PD_LAYER)             \
    X(KC_FINDER)               \
    X(AM_Toggle)               \
    X(UI_MODE)    /* cycles the display's middle panel */ \
    X(UI_CONFIG)  /* shows the config screen on the displays; again, or leaving _MGMT, goes back */ \
    X(UI_PALETTE) /* cycles the sparkle panel's colour palette; saved to eeprom */ \
    X(UI_SLEEP)   /* sleeps the displays now (fins sparkle) instead of waiting for SCREEN_TIMEOUT; any input wakes */ \
    X(UI_CFG_UP)    /* config screen (_MGMT, right dpad): highlights the line above */ \
    X(UI_CFG_DOWN)  /* config screen: highlights the line below */ \
    X(UI_CFG_LEFT)  /* config screen: the highlighted setting's previous value */ \
    X(UI_CFG_RIGHT) /* config screen: the highlighted setting's next value */ \
    X(MTG_MIC)    /* mutes or unmutes the live meeting (zoom, teams, slack, meet) through qmk-hid-host; meeting.c */ \
    X(MTG_CAM)    /* turns the live meeting's camera on or off, likewise */ \
    X(LAYERS_RESET) /* the layers back to the factory file: deletes layers.json and layers.bin; layers_seed.c */

#define CUSTOM_KEYCODE_ENUM(name) name,
enum custom_keycodes {
    CUSTOM_KEYCODE_BEFORE_FIRST = SAFE_RANGE - 1, // so the first in the list is SAFE_RANGE
    CUSTOM_KEYCODE_LIST(CUSTOM_KEYCODE_ENUM)
    CUSTOM_KEYCODE_END
};
#undef CUSTOM_KEYCODE_ENUM

// Left-hand home row mods
#define HOME_E LCTL_T(KC_E)
#define HOME_S LALT_T(KC_S)
#define HOME_D LGUI_T(KC_D)
#define HOME_F LSFT_T(KC_F)
// Right-hand home row mods
#define HOME_J RSFT_T(KC_J)
#define HOME_K RGUI_T(KC_K)
#define HOME_L LALT_T(KC_L)
#define HOME_M RCTL_T(KC_M)

// Media keys
#define MAGIPLAY LT(0,KC_MPLY)

// google docs zoom
#define GDOCZMIN LGUI(LALT(KC_PPLS))
#define GDOCZMOU LGUI(LALT(KC_PMNS))

// superwhisper
#define WHISP_REC   LSFT(LGUI(LALT(KC_R)))

#define BACKGROUND_SILVER 25, 25, 255
#define LAYER_QWERTY_COLOUR  BACKGROUND_SILVER
#define LAYER_APP_COLOUR     HSV_WHITE // _APP when the profile has no colour of its own
#define LAYER_MOUSE_COLOUR   HSV_ORANGE
#define LAYER_SYMBOLS_COLOUR HSV_PINK
#define LAYER_NAV_COLOUR     HSV_CHARTREUSE
#define LAYER_RECT_COLOUR    HSV_RED
#define LAYER_MGMT_COLOUR    HSV_RED

// constants across all layers, vs. setting key-led-slots individually
// note: these cannot have braces e.g. #define HRM_SFT {GREEN} blows up the evaluation of the [3] part of the int[KEYS_COUNT][3]; sees it as one item
#define ___n___ {0, 0, 0}
#define TOG_MSE BLUE
#define TOG_NAV CHART
#define TOG_RECT PURPLE
#define TOG_SYM PINK
#define DRAG ORANGE
#define MAGIPLY PINK
#define HOME GREEN
#define END RED
#define PGUP GREEN
#define PGDN RED
#define SPACE GREEN
#define ENTER CYAN
#define SHIFT GREEN
#define BCKSPC RED
#define DEL RED
#define ESC RED
#define CMD PURPLE
#define HRM_CTL BLUE
#define HRM_ALT YELLOW
#define HRM_GUI PURPLE
#define HRM_SFT GREEN
#define KICAD_INSPECT {92, 172, 240}

// what has a haptic effect of its own (haptics.c), in the config screen's order; both halves' encoders share a setting
enum haptic_device {
    HAPTIC_RING,
    HAPTIC_TOP_UPPER,
    HAPTIC_TOP_LOWER,
    HAPTIC_KEYS, // every key, and combos
    HAPTIC_DEVICE_COUNT,
};

// the keymap's eeprom, qmk's user datablock (EECONFIG_USER_DATA_SIZE). each subsystem reads and writes only its own
// field, with eeconfig_read/update_user_datablock_field. every setting is stored as its value + 1, so 0, what an eeprom
// reset leaves, means the config.h default. a new field goes on the end, where it reads as 0 until set
typedef struct {
    uint8_t sparkle_palette;                    // ui.c
    uint8_t haptic_effect[HAPTIC_DEVICE_COUNT]; // haptics.c, by enum haptic_device
} user_eeprom_t;
_Static_assert(sizeof(user_eeprom_t) <= EECONFIG_USER_DATA_SIZE, "user_eeprom_t doesn't fit the user datablock");
