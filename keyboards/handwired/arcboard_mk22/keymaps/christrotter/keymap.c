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

#if defined(MEETING_ENABLE)
    #include "meeting.h"
#endif

#if defined(LAYERS_OVERLAY_ENABLE)
    #include "layers_overlay.h"
    #include "layers_seed.h"
#endif

#include "firmware.h"
#include "telemetry.h"
#include "rom_link.h"

#if defined(POINTING_DEVICE_ENABLE)
    #include "pointing.c"
#endif

#if defined(HAPTIC_ENABLE)
    #include "haptics.c"
#endif

#if defined(QUANTUM_PAINTER_ENABLE)
    #include "ui.c"
#endif

#if defined(AUDIO_ENABLE)
    #include "piezo.c"
#endif

uint16_t alt_tab_timer = 0;
uint16_t sup_alt_tab_timer = 0;

// each subsystem's init lives in its own file; this hook only calls them, so none is lost when another is disabled
void keyboard_post_init_user(void) {
    firmware_post_init();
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
#if defined(MEETING_ENABLE)
    meeting_post_init();
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
    layers_overlay_post_init();
#endif
}

// likewise each subsystem's per-pass task, so none stops running when another (e.g. the display) is disabled
void housekeeping_task_user(void) {
    firmware_task();
    telemetry_task();
#if defined(RAW_ENABLE)
    layer_state_host_task();
#endif
    rom_link_task();
#if defined(HAPTIC_ENABLE)
    haptics_task();
#endif
#if defined(CLOCK_ENABLE)
    clock_task();
#endif
#if defined(APP_PROFILE_ENABLE)
    app_profile_task();
#endif
#if defined(LAYERS_OVERLAY_ENABLE)
    layers_overlay_task();
#endif
#if defined(MEETING_ENABLE)
    if (is_keyboard_master()) {
        meeting_task();
    }
#endif
#if defined(QUANTUM_PAINTER_ENABLE)
    ui_task();
#endif
}


// the layers: keys, key and dpad leds, encoders and their leds. generated from layers.json by gen-layers.py (build.sh
// runs it); edit layers.json, not layers.c
#include "encoder_leds.h"
#include "layers.c"

// the layer a layer key targets, or 0xFF for any other key. LT(0, ...) is a tap-hold trick, not a layer key
static uint8_t layer_key_target(uint16_t keycode) {
    if (IS_QK_MOMENTARY(keycode)) return QK_MOMENTARY_GET_LAYER(keycode);
    if (IS_QK_ONE_SHOT_LAYER(keycode)) return QK_ONE_SHOT_LAYER_GET_LAYER(keycode);
    if (IS_QK_TOGGLE_LAYER(keycode)) return QK_TOGGLE_LAYER_GET_LAYER(keycode);
    if (IS_QK_TO(keycode)) return QK_TO_GET_LAYER(keycode);
    if (IS_QK_DEF_LAYER(keycode)) return QK_DEF_LAYER_GET_LAYER(keycode);
    if (IS_QK_LAYER_MOD(keycode)) return QK_LAYER_MOD_GET_LAYER(keycode);
    if (IS_QK_LAYER_TAP_TOGGLE(keycode)) return QK_LAYER_TAP_TOGGLE_GET_LAYER(keycode);
    if (IS_QK_LAYER_TAP(keycode) && QK_LAYER_TAP_GET_LAYER(keycode) != 0) return QK_LAYER_TAP_GET_LAYER(keycode);
    return 0xFF;
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // TG(_MGMT) locks mgmt on; any other layer key unlocks it, then does its own thing
    if (record->event.pressed && IS_LAYER_ON(_MGMT)) {
        const uint8_t target = layer_key_target(keycode);
        if (target != 0xFF && target != _MGMT) {
            layer_off(_MGMT);
        }
    }
#if defined(QUANTUM_PAINTER_ENABLE)
    if (record->event.pressed && IS_KEYEVENT(record->event)) {
        ui_keypress();
    }
#endif
    switch (keycode) {
#if defined(MEETING_ENABLE)
        case MTG_MIC:
        case MTG_CAM:
            if (record->event.pressed) {
                meeting_toggle(keycode == MTG_CAM);
            }
            return false;
#endif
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
#if defined(LAYERS_OVERLAY_ENABLE)
        case LAYERS_RESET:
            if (record->event.pressed && is_keyboard_master()) {
                layers_seed_reset();
            }
            return false;
#endif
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
        case UI_CFG_UP:
            if (record->event.pressed) {
                ui_config_move(-1);
            }
            return false;
        case UI_CFG_DOWN:
            if (record->event.pressed) {
                ui_config_move(1);
            }
            return false;
        case UI_CFG_LEFT:
            if (record->event.pressed) {
                ui_config_adjust(-1);
            }
            return false;
        case UI_CFG_RIGHT:
            if (record->event.pressed) {
                ui_config_adjust(1);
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
  wled_dragscroll_task();
#endif
  if (kb_get_alt_tab_state()) {
    if (timer_elapsed(alt_tab_timer) > ALT_TAB_TIMEOUT_MS) {
      kb_set_alt_tab_off();
      unregister_code(KC_LGUI);
    }
  }
  if (kb_get_super_alt_tab_state()) {
    if (timer_elapsed(sup_alt_tab_timer) > SUPER_ALT_TAB_TIMEOUT_MS) {
      kb_set_super_alt_tab_off();
      unregister_code(KC_LGUI);
    }
  }
}

layer_state_t layer_state_set_user(layer_state_t state) {
    #if defined(RAW_ENABLE)
        xprintf("Layer changed to: %u\n", state);
        send_layer_state(state); // first: the pedals wait on it, wled doesn't
        send_wled_layer(state);
    #endif
    return state;
}