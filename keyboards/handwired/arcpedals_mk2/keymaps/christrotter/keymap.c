// Copyright 2023 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "arcpedals_mk2.h"
#include "keymap.h"
#if defined(RAW_ENABLE)
    #include "hid_functionality.h"
    #include "firmware.h"
#endif
#if defined(APP_PROFILE_ENABLE)
    #include "app_profile.h"
#endif
#if defined(PEDAL_LAYERS_ENABLE)
    #include "layer_block.h"
#endif

#if defined(RGB_MATRIX_LEDMAPS_ENABLED)
    #include "rgb_ledmaps.h"
#endif
#include "led_anims.h"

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
#if defined(PEDAL_LAYERS_ENABLE)
    layer_block_post_init();
#endif
    led_anims_post_init();
#if defined(RAW_ENABLE)
    firmware_post_init();
#endif
}

// only calls each subsystem's task, for the same reason
void housekeeping_task_user(void) {
#if defined(APP_PROFILE_ENABLE)
    app_profile_task();
#endif
#if defined(RAW_ENABLE)
    follow_keyboard_layers_task();
#endif
#if defined(PEDAL_LAYERS_ENABLE)
    layer_block_task();
#endif
    led_anims_task();
#if defined(RAW_ENABLE)
    firmware_task();
#endif
}

void pedal_layer_move(uint8_t layer) {
    const layer_state_t app_bit = (layer_state_t)1 << _APP;
    layer_state_set(((layer_state_t)1 << layer) | (layer_state & app_bit));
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

__attribute__((weak)) bool process_record_keymap(uint16_t keycode, keyrecord_t *record) { return true; }
__attribute__((weak)) void post_process_record_keymap(uint16_t keycode, keyrecord_t *record) {}
void                       post_process_record_user(uint16_t keycode, keyrecord_t *record) { post_process_record_keymap(keycode, record); }

// the keymap and the ledmaps, generated from the mk22's layers.json: its layers, with each one's pedal parts
// (layers-on-pedals.md). _APP's keycodes come from the host's profile (app_profile.c)
#include "layers.c"


bool process_record_user(uint16_t keycode, keyrecord_t *record) {
#if defined(RAW_ENABLE)
    // following the keyboard, a pedal's layer key changes the keyboard's layers, and these follow them
    if (layer_key_to_keyboard(keycode, record)) {
        return false;
    }
#endif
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
                    pedal_layer_move(_QWERTY);
                    return false;
                }
            return true;
    }
    #endif // end CUSTOM_KEYCODES (for troubleshooting)
    return true;
}
