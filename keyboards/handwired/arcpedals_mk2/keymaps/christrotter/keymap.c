// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "arcpedals_mk2.h"
#include "keymap.h"
#if defined(RAW_ENABLE)
    #include "hid_functionality.h"
#endif
#if defined(APP_PROFILE_ENABLE)
    #include "app_profile.h"
#endif

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    #include "rgb_ledmaps.h"
#endif

#if defined(POINTING_DEVICE_ENABLE)
    #include "pointing.c"
#endif

#if defined(CONSOLE_ENABLE)
    #include "print.h"
#endif

// only calls each subsystem's post init, so turning one feature off doesn't drop another's
void keyboard_post_init_user(void) {
#if defined(CONSOLE_ENABLE)
    // Customise these values to desired behaviour
    debug_enable=true;
    // debug_matrix=true;
    // debug_keyboard=true;
    // debug_mouse=true;
#endif
#if defined(APP_PROFILE_ENABLE)
    app_profile_post_init();
#endif
}

// only calls each subsystem's task, for the same reason
void housekeeping_task_user(void) {
#if defined(APP_PROFILE_ENABLE)
    app_profile_task();
#endif
}

static const uint8_t cycle_layers[] = PEDAL_CYCLE_LAYERS;

void pedal_layer_move(uint8_t layer) {
    const layer_state_t app_bit = (layer_state_t)1 << _APP;
    layer_state_set(((layer_state_t)1 << layer) | (layer_state & app_bit));
}

void pedal_layer_cycle(void) {
    const uint8_t current = get_highest_layer(layer_state & ~((layer_state_t)1 << _APP));
    uint8_t       next    = cycle_layers[0]; // from a layer that isn't on the cycle, start it again
    for (uint8_t i = 0; i < ARRAY_SIZE(cycle_layers); i++) {
        if (cycle_layers[i] == current) {
            next = cycle_layers[(i + 1) % ARRAY_SIZE(cycle_layers)];
            break;
        }
    }
    pedal_layer_move(next);
}

#if defined(TAP_DANCE_ENABLE)
// Tap Dance definitions
enum {
    TD_SHIFT
};
tap_dance_action_t tap_dance_actions[] = {
    // we want to tap for oneshot, double tap to hold on, double tap to hold off
    // so tap= oneshot shift, doubletap= toggle shift on
    [TD_SHIFT] = ACTION_TAP_DANCE_DOUBLE(OSM(MOD_LSFT), KC_CAPS),
};
#endif

enum keycodes {
  KC_CYCLE_LAYERS = QK_USER,
  KC_PD_LAYER,
  KC_TEST,
    KC_KB_DRAGSCROLL,
    KC_KB_ONESHOT_GUI,
    KC_KB_RECT,
};
__attribute__((weak)) bool process_record_keymap(uint16_t keycode, keyrecord_t *record) { return true; }
__attribute__((weak)) void post_process_record_keymap(uint16_t keycode, keyrecord_t *record) {}
void                       post_process_record_user(uint16_t keycode, keyrecord_t *record) { post_process_record_keymap(keycode, record); }

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
[_SCROLL] = LAYOUT(
    // physical layout is:
    //      (LEFT)                                                   (RIGHT)
    // left, toe, ball, right                              -    left, toe, ball, right
    MS_BTN1, MS_WHLD, KC_CYCLE_LAYERS, MS_WHLR,      MS_WHLL, MS_WHLU, KC_CYCLE_LAYERS, MS_BTN3
),
[_MOUSE] = LAYOUT(
    KC_NO, MS_BTN3, KC_CYCLE_LAYERS, MS_BTN1,                            KC_NO, MS_BTN1, KC_CYCLE_LAYERS, MS_BTN2
),
// _APP has no keymap here: its keycodes come from the host's profile (app_profile.c)
[_MGMT] = LAYOUT(
    KC_KB_DRAGSCROLL, EE_CLR, KC_CYCLE_LAYERS, KC_KB_ONESHOT_GUI,       KC_KB_RECT, QK_BOOT, KC_CYCLE_LAYERS, KC_NO
)
};

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
// the indicator LEDs are mapped using the flags and for loop.
const ledmap ledmaps[] = {
    [_SCROLL]   = LEDMAP(
      ORANGE, RED, CYAN, PINK, LAYER_SCROLL, LAYER_SCROLL, LAYER_SCROLL, LAYER_SCROLL,          PINK, GREEN, WHITE, SPRING, LAYER_SCROLL, LAYER_SCROLL, LAYER_SCROLL, LAYER_SCROLL
   ),
   [_MOUSE]     = LEDMAP(
      WHITE, WHITE, WHITE, PINK, LAYER_MOUSE, LAYER_MOUSE, LAYER_MOUSE, LAYER_MOUSE,            WHITE, PINK, WHITE, PURPLE, LAYER_MOUSE, LAYER_MOUSE, LAYER_MOUSE, LAYER_MOUSE
   ),
   [_MGMT]     = LEDMAP(
      WHITE, RED, RED, WHITE, LAYER_MGMT, LAYER_MGMT, LAYER_MGMT, LAYER_MGMT,                   WHITE, RED, RED, WHITE, LAYER_MGMT, LAYER_MGMT, LAYER_MGMT, LAYER_MGMT
   )
};
#endif // RGB_MATRIX_LEDMAPS_ENABLED


bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (!(process_record_keymap(keycode, record)
        #if defined(RGB_MATRIX_LEDMAPS_ENABLED)
            && process_record_user_rgb_matrix(keycode, record)
        #endif
        #if defined(CUSTOM_POINTING_DEVICE)
            && process_record_pointing(keycode, record)
        #endif
          && true)) {
        return false;
    }

    // now we check for specific keycodes...
    #if defined(CUSTOM_KEYCODES)
        switch (keycode) {
            case KC_CYCLE_LAYERS:
              // Our logic will happen on presses, nothing is done on releases
              if (!record->event.pressed) {
                // We've already handled the keycode (doing nothing), let QMK know so no further code is run unnecessarily
                // dprintf("KC_CYCLE_LAYERS released\n");
                return false;
              }
              pedal_layer_cycle();
              return false;
            case KC_PD_LAYER:
              if (record->event.pressed) {
                  // print("KC_PD_LAYER pressed\n");
                  // change_pedal_layer();
                  return false;
              }
              return true;
            case KC_KB_DRAGSCROLL:
              if (record->event.pressed) {
                  #if defined(RAW_ENABLE)
                    send_keyboard_dragscroll();
                  #endif
                  return false;
              }
              return true;
            case KC_KB_ONESHOT_GUI:
              if (record->event.pressed) {
                  #if defined(RAW_ENABLE)
                    send_keyboard_oneshot_gui();
                  #endif
                  return false;
              }
              return true;
            case KC_KB_RECT:
              if (record->event.pressed) {
                  #if defined(RAW_ENABLE)
                    send_keyboard_rect();
                  #endif
                  return false;
              }
              return true;
            case KC_TEST:
                if (record->event.pressed) {
                    pedal_layer_move(_SCROLL);
                    return false;
                }
            return true;
    }
    #endif // end CUSTOM_KEYCODES (for troubleshooting)
    return true;
}
