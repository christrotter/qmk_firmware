// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "arcboard_mk22.h"
#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "hid_functionality.h"
#if defined(CLOCK_ENABLE)
#    include "clock.h"
#endif
#if defined(APP_PROFILE_ENABLE)
#    include "app_profile.h"
#endif

bool heartbeat_state = false;
uint32_t heartbeat_timer = 0; // add this line
uint8_t appsense_app = _APP_NONE;


#if defined(RAW_ENABLE)
    void cycle_pedal_layer(void) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _CYCLE_PEDAL_LAYERS;
        printf("Raw-hid: Send data: %u %u %u\n", data[0], data[1], data[2]);
        raw_hid_send(data, 32);
    }
    // send the layer half of wled: the highest layer, leaving out the mouse layer, and its colour (the layer fin's, at
    // full brightness) as rgb in data[4..6]; the host sets wled's layer segment to that colour. the mouse half is
    // wled_mouse_task's, and the host only touches the layer segment, so a layer change (e.g. an app switch) shows even
    // while the mouse is lit or fading
    void send_wled_layer(layer_state_t state) {
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
        state &= ~((layer_state_t)1 << get_auto_mouse_layer());
    #    endif
        const uint8_t layer = get_highest_layer(state);

        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED;
        data[3] = layer;
    #    if defined(RGB_MATRIX_LEDMAPS_ENABLED)
        hsv_t hsv = layer_colour(layer);
        hsv.v     = 255;
        const rgb_t rgb = hsv_to_rgb(hsv);
        data[4] = rgb.r;
        data[5] = rgb.g;
        data[6] = rgb.b;
    #    endif
        printf("Raw-hid: Send WLED layer data: %u %u %u %u rgb %u %u %u\n", data[0], data[1], data[2], data[3], data[4], data[5], data[6]);
        raw_hid_send(data, 32);
    }

    // master only: the manual sleep (UI_SLEEP) also starts the mac's screensaver; the SCREEN_TIMEOUT sleep doesn't,
    // since macos has its own idle timer
    void send_host_screensaver(void) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _SCREENSAVER;
        raw_hid_send(data, 32);
    }

    // wled's mouse segment follows the mouse fin: solid while the automouse is active (pulsing while toggled), then a fade over the rest of the
    // automouse timeout, and off if the layer drops. nothing else turns it on or off (the layer presets leave it alone),
    // so this sends every change.
    // slow trackball movement flips active on and off every few reports, so the fade is only sent once activity has
    // stopped for this long; the fade sent is shortened to match, so wled still goes dark when the layer drops
    #    ifndef WLED_MOUSE_SETTLE_MS
    #        define WLED_MOUSE_SETTLE_MS 50
    #    endif
    // type_id of a _WLED_MOUSE packet, i.e. what wled's mouse segment shows
    typedef enum { MOUSE_OFF = 0, MOUSE_ON = 1, MOUSE_TOGGLED = 2 } wled_mouse_state_t;

    static void send_wled_mouse(wled_mouse_state_t state, uint16_t fade_ms) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED_MOUSE;
        data[3] = state;
        data[4] = fade_ms >> 8;
        data[5] = fade_ms & 0xFF;
        raw_hid_send(data, 32);
    }

    // master only, called every scan. sends only when what wled should show changes
    void wled_mouse_task(void) {
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
        // MOUSE_FADING is only tracked here: on the wire it's MOUSE_OFF with a fade time
        static enum { SHOWN_OFF, SHOWN_ON, SHOWN_TOGGLED, SHOWN_FADING } shown;
        static bool     was_active;
        static uint32_t idle_since;

        if (!is_keyboard_master()) {
            return;
        }
        if (!layer_state_is(get_auto_mouse_layer())) {
            was_active = false;
            if (shown != SHOWN_OFF) {
                send_wled_mouse(MOUSE_OFF, 0); // at once: the fade is over, or the layer dropped early (a non-mouse key)
                shown = SHOWN_OFF;
            }
            return;
        }
        if (is_auto_mouse_active()) {
            // toggled (AM_Toggle) counts as active in core; wled pulses it instead of showing it solid
            const bool toggled = get_auto_mouse_toggle();
            if (shown != (toggled ? SHOWN_TOGGLED : SHOWN_ON)) {
                send_wled_mouse(toggled ? MOUSE_TOGGLED : MOUSE_ON, 0);
                shown = toggled ? SHOWN_TOGGLED : SHOWN_ON;
            }
            was_active = true;
            return;
        }
        if (was_active) {
            was_active = false;
            idle_since = timer_read32();
        }
        if (shown == SHOWN_ON) {
            const uint32_t idle = timer_elapsed32(idle_since);
            if (idle >= WLED_MOUSE_SETTLE_MS) {
                const uint16_t timeout = get_auto_mouse_timeout();
                send_wled_mouse(MOUSE_OFF, idle < timeout ? timeout - idle : 0);
                shown = SHOWN_FADING;
            }
        }
    #    endif
    }
#endif

// probably should separate this out into another file
#if defined(RAW_ENABLE)
#define APPSENSE_LAYERS                                                                                              \
    (((layer_state_t)1 << _VSCODE) | ((layer_state_t)1 << _FUSION) | ((layer_state_t)1 << _CHROME) |                    \
     ((layer_state_t)1 << _KICAD))

// swap the app layer in one layer_state_set, so layer_state_set_user (and wled) only sees the final state. a layer_off
// then layer_on reported layer 0 in between, which flashed the base layer's colour on every app switch.
// only the app layers are touched, so a held momentary layer stays on
static void set_appsense_layer(uint8_t layer) {
    layer_state_set((layer_state & ~APPSENSE_LAYERS) | ((layer_state_t)1 << layer));
}

// [2byte src identifier][1byte type][1byte type id][n bytes data]
    void raw_hid_receive(uint8_t *data, uint8_t length) {
        const hid_msg_t *msg = (hid_msg_t *)data;
        uint16_t incoming_pid = __builtin_bswap16(msg->source_id);

        if (incoming_pid == PRODUCT_ID) {
            xprintf("Raw-hid: we sent this, dropping rebroadcast packet. \n");
            return;
        }

        // if the current layer is not the first layer, we want to layer_off that layer
        switch (msg->type) {
            case _HEARTBEAT:
                // xprintf("Raw-hid: received heartbeat.\n");
                heartbeat_state = true;
                heartbeat_timer = timer_read32(); // reset timer on heartbeat
                break;
            case _APPSENSE:
                appsense_app = msg->type_id;
                switch (msg->type_id) {
                    case _APP_VSCODE:
                        set_appsense_layer(_VSCODE);
                        break;

                    case _APP_FUSION:
                        set_appsense_layer(_FUSION);
                        break;

                    case _APP_CHROME:
                        set_appsense_layer(_CHROME);
                        break;

                    case _APP_KICAD:
                        set_appsense_layer(_KICAD);
                        break;
                                
                    case _APP_OTHER:
                        // only the app layers, like set_appsense_layer: layer_move(0) also dropped the mouse layer
                        layer_state_set(layer_state & ~APPSENSE_LAYERS);
                        break;
                    
                    default:
                        xprintf("Raw-hid: unknown app command: %02x \n", data[1]);
                        xprintf("Raw-hid: 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x \n", data[0], data[1], data[2], data[3], data[4]);
                        break;
                }
                break;
            case _LAYER:
                switch (msg->type_id) {
                    case _TOGGLE_KB_RECT:
                        set_oneshot_layer(4, ONESHOT_START);
                        clear_oneshot_layer_state(ONESHOT_PRESSED);
                        break;
                }
                break;
            case _ONESHOT:
                switch (msg->type_id) {
                    case _ONESHOT_LGUI:
                        set_oneshot_mods(MOD_LGUI);
                        break;
                }
                break;
            case _CLOCK:
#    if defined(CLOCK_ENABLE)
                clock_set_from_host(msg->payload);
#    endif
                break;
            case _PROFILE:
#    if defined(APP_PROFILE_ENABLE)
                app_profile_receive(data);
#    endif
                break;
            // case _DRAGSCROLL:
            //     kb_set_pointer_dragscroll_enabled(!kb_get_pointer_dragscroll_enabled());
            //     break;

            default:
                xprintf("Raw-hid: received unexpected type: %02x \n", msg->type);
                xprintf("Raw-hid: 0x%02x 0x%02x 0x%02x 0x%02x 0x%02x \n", data[0], data[1], data[2], data[3], data[4]);
                break;
        }
    }
#endif // RAW_ENABLE