// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "arcboard_mk22.h"
#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "hid_functionality.h"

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
    // send a wled layer change
    void send_wled_layer(layer_state_t layer) {
        // we need to convert the layer from a bitmask to an integer
        layer = get_highest_layer(layer);
        if (is_auto_mouse_active()) { 
            layer = 1;
        };

        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED;
        data[3] = layer;
        printf("Raw-hid: Send WLED layer data: %u %u %u %u\n", data[0], data[1], data[2], data[3]);
        raw_hid_send(data, 32);
    }

    // wled's mouse segment follows the mouse fin: solid while the automouse is active, then a linear fade over the rest of
    // the automouse timeout. wled only hears about layer changes, and the layer only drops once the fade is over, so tell
    // it when to start fading and when activity resumes.
    // slow trackball movement flips active on and off every few reports, so the fade is only sent once activity has
    // stopped for this long; the fade sent is shortened to match, so wled still goes dark when the layer drops
    #    ifndef WLED_MOUSE_SETTLE_MS
    #        define WLED_MOUSE_SETTLE_MS 50
    #    endif
    static void send_wled_mouse(bool active, uint16_t fade_ms) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED_MOUSE;
        data[3] = active;
        data[4] = fade_ms >> 8;
        data[5] = fade_ms & 0xFF;
        raw_hid_send(data, 32);
    }

    // master only, called every scan. sends nothing until a fade is due or one that was sent gets interrupted
    void wled_mouse_task(void) {
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
        static bool     was_active, fading;
        static uint32_t idle_since;

        if (!is_keyboard_master()) {
            return;
        }
        const bool on_layer = layer_state_is(get_auto_mouse_layer());
        if (on_layer && is_auto_mouse_active()) {
            if (fading) {
                send_wled_mouse(true, 0);
                fading = false;
            }
            was_active = true;
            return;
        }
        if (was_active) {
            was_active = false;
            idle_since = timer_read32();
        }
        if (!on_layer) {
            fading = false; // the layer change sent wled the next preset, which has the mouse segment off
            return;
        }
        const uint32_t idle = timer_elapsed32(idle_since);
        if (!fading && idle >= WLED_MOUSE_SETTLE_MS) {
            const uint16_t timeout = get_auto_mouse_timeout();
            send_wled_mouse(false, idle < timeout ? timeout - idle : 0);
            fading = true;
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
                        layer_move(0);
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