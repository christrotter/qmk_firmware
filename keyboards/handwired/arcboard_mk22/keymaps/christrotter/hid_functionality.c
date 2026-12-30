// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "arcboard_mk22.h"
#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "hid_functionality.h"
#include "ident.h"
#include "led_anims.h"
#include "haptic_layers.h"
#if defined(STORAGE_ENABLE)
#    include "storage_fs.h"
#endif
#if defined(CLOCK_ENABLE)
#    include "clock.h"
#endif
#include "layers_run.h"
#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#endif
#if defined(MEETING_ENABLE)
#    include "meeting.h"
#endif
#if defined(VOLUME_LEDS_ENABLE)
#    include "volume_leds.h"
#endif
#include "firmware.h"

bool heartbeat_state = false;
uint32_t heartbeat_timer = 0; // add this line
bool host_inactive_state = false;
uint32_t host_inactive_timer = 0;
#if defined(RAW_ENABLE) && defined(QUANTUM_PAINTER_ENABLE)
static uint8_t palette_heartbeats; // heartbeats since palette_host_task last sent the palette
#endif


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
        // the layer's own animation when it runs on WLED (led-animations.md, R2, 5.31.0): data[7] its effect (0 none),
        // [8..9] its period (ms, big-endian), [10] its depth, [11] its flags, [12..14] colour2 as rgb; its colour, when
        // it has one (construction's yellow), in [4..6] over the layer's. the host picks WLED's nearest effect
        // demo mode's preset (R5) over the layer's own
        const led_anim_t *anim = led_anim_demo() ? led_anim_demo() : layer_anim_for(layer, LED_ANIM_TARGET_WLED);
        if (anim) {
            data[7]  = anim->effect;
            data[8]  = anim->period >> 8;
            data[9]  = anim->period & 0xFF;
            data[10] = anim->depth;
            data[11] = anim->flags;
            if (anim->flags & LED_ANIM_COLOUR) {
                const rgb_t own = hsv_to_rgb((hsv_t){anim->h, anim->s, 255});
                data[4] = own.r, data[5] = own.g, data[6] = own.b;
            }
            if (anim->flags & LED_ANIM_COLOUR2) {
                const rgb_t two = hsv_to_rgb((hsv_t){anim->h2, anim->s2, 255});
                data[12] = two.r, data[13] = two.g, data[14] = two.b;
            }
        }
    #    endif
        printf("Raw-hid: Send WLED layer data: %u %u %u %u rgb %u %u %u\n", data[0], data[1], data[2], data[3], data[4], data[5], data[6]);
        raw_hid_send(data, 32);
    }

    // the keyboard's layer state for the foot pedals, which follow it (the pedals' layers-on-pedals.md, phase 2):
    // [id][_LAYER_STATE][0][the state, 4 bytes big-endian][the default layer], then the clock (below). The automouse layer is left out, as for
    // wled, so the pedals don't change when the trackball moves. Sent from layer_state_set_user on a change of what
    // the pedals see, and every LAYER_STATE_RESEND_MS while the host is there (layer_state_host_task), so pedals that
    // connect later, or lose one, catch up; the pedals drop back to their own layers when it stops. Master only.
    #    ifndef LAYER_STATE_RESEND_MS
    #        define LAYER_STATE_RESEND_MS 2000
    #    endif
    static layer_state_t layer_state_sent;
    static uint32_t      layer_state_timer;
    static bool          layer_state_once; // sent at least once
    static bool          layer_state_asleep; // the keyboard sleeps (wled_sleep_task), so the pedals sparkle too (5.40.0)
    #    if defined(QUANTUM_PAINTER_ENABLE)
    static void put_sleep(uint8_t *out);
    #    endif

    static layer_state_t layer_state_for_pedals(layer_state_t state) {
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
        state &= ~((layer_state_t)1 << get_auto_mouse_layer());
    #    endif
        return state;
    }

    static void send_layer_state_now(layer_state_t state) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _LAYER_STATE;
        data[4] = (uint8_t)((uint32_t)state >> 24);
        data[5] = (uint8_t)((uint32_t)state >> 16);
        data[6] = (uint8_t)((uint32_t)state >> 8);
        data[7] = (uint8_t)state;
        data[8] = get_highest_layer(default_layer_state);
        // the clock and the demo, so the pedals animate in step (led-animations.md, R6, 5.35.0): [9] 1 the clock, 2 a
        // demo, 4 asleep (5.40.0); [10..13] g_rgb_timer; in a demo [14..22] its preset running now; asleep [14..27] the
        // sparkle palette and the fades' times as _WLED_SLEEP has them (put_sleep), for the pedals. sleeping ends a demo
        const led_anim_t *demo = layer_state_asleep ? NULL : led_anim_demo();
        data[9]  = 1 | (demo ? 2 : 0) | (layer_state_asleep ? 4 : 0);
        data[10] = (uint8_t)(g_rgb_timer >> 24);
        data[11] = (uint8_t)(g_rgb_timer >> 16);
        data[12] = (uint8_t)(g_rgb_timer >> 8);
        data[13] = (uint8_t)g_rgb_timer;
        if (demo) {
            data[14] = demo->effect;
            data[15] = demo->depth;
            data[16] = demo->period >> 8;
            data[17] = demo->period & 0xFF;
            data[18] = demo->h;
            data[19] = demo->s;
            data[20] = demo->h2;
            data[21] = demo->s2;
            data[22] = demo->flags;
        }
    #    if defined(QUANTUM_PAINTER_ENABLE)
        if (layer_state_asleep) {
            put_sleep(&data[14]);
        }
    #    endif
        raw_hid_send(data, 32);
        layer_state_sent  = state;
        layer_state_timer = timer_read32();
        layer_state_once  = true;
    }

    void send_layer_state(layer_state_t state) {
        if (!is_keyboard_master()) {
            return;
        }
        state = layer_state_for_pedals(state);
        if (layer_state_once && state == layer_state_sent) {
            return;
        }
        send_layer_state_now(state);
    }

    // master: sends it now, whatever it was: the demo started, stepped on or ended (led_anims.c)
    void send_layer_state_again(void) {
        if (is_keyboard_master()) {
            send_layer_state_now(layer_state_for_pedals(layer_state));
        }
    }

    // master: the resend; call every loop
    void layer_state_host_task(void) {
        if (!is_keyboard_master() || !heartbeat_state || timer_elapsed32(layer_state_timer) < LAYER_STATE_RESEND_MS) {
            return;
        }
        send_layer_state_now(layer_state_for_pedals(layer_state));
    }

    // a layer key on a foot pedal: the pedals send it here (_LAYER, PEDAL_LAYER_PRESS or _RELEASE, then the operation
    // and the layer), and it does what the same key would on the keyboard. The pedals then follow the new state
    static void pedal_layer_key(bool pressed, uint8_t op, uint8_t layer) {
        if (layer >= MAX_LAYER) {
            return;
        }
        switch (op) {
            case PEDAL_LAYER_MO:
                if (pressed) {
                    layer_on(layer);
                } else {
                    layer_off(layer);
                }
                break;
            case PEDAL_LAYER_TG:
                if (pressed) {
                    layer_invert(layer);
                }
                break;
            case PEDAL_LAYER_TO:
                if (pressed) {
                    layer_move(layer);
                }
                break;
            case PEDAL_LAYER_OSL:
                if (pressed) {
                    set_oneshot_layer(layer, ONESHOT_START);
                } else {
                    clear_oneshot_layer_state(ONESHOT_PRESSED);
                }
                break;
        }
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

    // set on waking from a wled sleep: the host has put back what wled showed before, so wled_mouse_task resends what
    // the mouse fin shows now
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
    static bool wled_mouse_resend;
    #    endif
    // the same for wled_dragscroll_task
    #    if defined(POINTING_DEVICE_ENABLE)
    static bool wled_dragscroll_resend;
    #    endif

    // wled segments hold three colours, and the host's sleep sparkle twinkles in those
    #    define WLED_SLEEP_COLOURS 3

    #    if defined(QUANTUM_PAINTER_ENABLE)
    // the sparkle palette into a packet, for _PALETTE (at data[4]) and in put_sleep:
    // out[0] 1 for rainbow (which wled has its own palette for), out[1..9] ui_palette_step's gradient (the boot fins'
    // colours) at full brightness, as rgb
    static void put_palette(uint8_t *out) {
        out[0] = ui_palette_rainbow();
        for (uint8_t i = 0; i < WLED_SLEEP_COLOURS; i++) {
            hsv_t hsv = ui_palette_step(i, WLED_SLEEP_COLOURS);
            hsv.v     = 255;
            const rgb_t rgb = hsv_to_rgb(hsv);
            out[1 + 3 * i] = rgb.r;
            out[2 + 3 * i] = rgb.g;
            out[3 + 3 * i] = rgb.b;
        }
    }

    // how it sleeps into a packet, for _WLED_SLEEP (at data[4]) and _LAYER_STATE asleep (at data[14]), so the strip and the
    // pedals do the same: put_palette's ten bytes, then SLEEP_FADE_MS and SLEEP_WAKE_MS, big-endian (6.4.0)
    static void put_sleep(uint8_t *out) {
        put_palette(out);
        out[10] = (uint8_t)(SLEEP_FADE_MS >> 8);
        out[11] = (uint8_t)(SLEEP_FADE_MS & 0xFF);
        out[12] = (uint8_t)(SLEEP_WAKE_MS >> 8);
        out[13] = (uint8_t)(SLEEP_WAKE_MS & 0xFF);
    }
    #    endif

    // master only, from wled_sleep_task. asleep: the host saves wled's state and sparkles the
    // whole strip in the sparkle palette, over the fade's time (put_sleep). awake: the host puts the saved state back.
    // it ignores layer and mouse packets while asleep, so waking resends both, after the wake so they land on top
    static void send_wled_sleep(bool asleep) {
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED_SLEEP;
        data[3] = asleep;
    #    if defined(QUANTUM_PAINTER_ENABLE)
        if (asleep) {
            put_sleep(&data[4]);
        }
    #    endif
        raw_hid_send(data, 32);
        if (!asleep) {
            send_wled_layer(layer_state);
    #    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
            wled_mouse_resend = true;
    #    endif
    #    if defined(POINTING_DEVICE_ENABLE)
            wled_dragscroll_resend = true;
    #    endif
        }
    }

    // master: wled's strip sleeps with the keyboard, however it went to sleep (SCREEN_TIMEOUT, UI_SLEEP or KC_MACLOCK),
    // and wakes with it. sends only on a change; call every loop
    void wled_sleep_task(bool asleep) {
        static bool was_asleep;

        if (asleep == was_asleep) {
            return;
        }
        was_asleep = asleep;
        send_wled_sleep(asleep);
        layer_state_asleep = asleep;
        send_layer_state_again(); // the pedals sleep and wake with it
    }

    // the menu-bar app in qmk-hid-host can take its colours from the sparkle palette, so the master sends it on a
    // change, when the host's heartbeat starts, and again every PALETTE_RESEND_HEARTBEATS heartbeats, so a host that
    // restarts within UI_HEARTBEAT_TIMEOUT still gets it. heartbeats do the counting, so this reads no timer; call
    // every loop
    #    ifndef PALETTE_RESEND_HEARTBEATS
    #        define PALETTE_RESEND_HEARTBEATS 10 // heartbeats (qmk-hid-host sends one a second) between resends of an unchanged palette
    #    endif
    void palette_host_task(void) {
    #    if defined(QUANTUM_PAINTER_ENABLE)
        static uint8_t sent = UINT8_MAX; // the palette last sent; none yet
        static bool    host;             // the host's heartbeat was there last time

        if (!heartbeat_state) {
            host = false;
            return;
        }
        const uint8_t palette = ui_palette();
        if (host && palette == sent && palette_heartbeats < PALETTE_RESEND_HEARTBEATS) {
            return;
        }
        host               = true;
        sent               = palette;
        palette_heartbeats = 0;

        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _PALETTE;
        data[3] = palette;
        put_palette(&data[4]);
        raw_hid_send(data, 32);
    #    endif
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
        if (wled_mouse_resend) {
            // a fade in progress is cut short to off: rare, and it's ending anyway
            wled_mouse_resend = false;
            send_wled_mouse(shown == SHOWN_TOGGLED ? MOUSE_TOGGLED : shown == SHOWN_ON ? MOUSE_ON : MOUSE_OFF, 0);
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

    // master only, called every scan. wled's dragscroll segment pulses while drag-scroll is on. the state is read here
    // rather than sent from DRG_TOG, so anything that changes it shows; it isn't saved, so it boots off, as wled does
    void wled_dragscroll_task(void) {
    #    if defined(POINTING_DEVICE_ENABLE)
        static bool shown;

        if (!is_keyboard_master()) {
            return;
        }
        const bool enabled = kb_get_pointer_dragscroll_enabled();
        if (enabled == shown && !wled_dragscroll_resend) {
            return;
        }
        wled_dragscroll_resend = false;
        shown                  = enabled;
        uint8_t data[32];
        memset(data, 0, 32);
        data[0] = (uint8_t)(PRODUCT_ID >> 8) & 0xFF;
        data[1] = (uint8_t)(PRODUCT_ID & 0xFF);
        data[2] = _WLED_DRAGSCROLL;
        data[3] = enabled;
        raw_hid_send(data, 32);
    #    endif
    }
#endif

// probably should separate this out into another file
#if defined(RAW_ENABLE)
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
#    if defined(QUANTUM_PAINTER_ENABLE)
                if (palette_heartbeats < UINT8_MAX) {
                    palette_heartbeats++;
                }
#    endif
                break;
            case _INACTIVE: // multiple-boards.md: the host has another board as its active one; ui_sync_task times it out as the heartbeat
                host_inactive_state = true;
                host_inactive_timer = timer_read32();
                break;
            case _LAYER:
                switch (msg->type_id) {
                    case _TOGGLE_KB_RECT:
                        set_oneshot_layer(_RECT, ONESHOT_START);
                        clear_oneshot_layer_state(ONESHOT_PRESSED);
                        break;
                    case PEDAL_LAYER_PRESS:
                    case PEDAL_LAYER_RELEASE:
                        pedal_layer_key(msg->type_id == PEDAL_LAYER_PRESS, msg->payload[0], msg->payload[1]);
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
            case _FILES:
#    if defined(STORAGE_ENABLE)
                storage_hid_receive(data);
#    endif
                break;
            case _MEETING:
#    if defined(MEETING_ENABLE)
                meeting_receive(data);
#    endif
                break;
            case _VOLUME:
#    if defined(VOLUME_LEDS_ENABLE)
                volume_leds_receive(data);
#    endif
                break;
            case _LAYERS:
                layers_run_receive(data);
                break;
            case _FIRMWARE:
                firmware_receive(data);
                break;
            case _IDENT:
                ident_receive(data);
                break;
            case _DEMO: // led-animations.md R5: data[3] 1 starts demo mode, 2 its rainbow wave, 0 ends it
                if (data[3]) {
                    led_anim_demo_start(data[3] == LED_DEMO_WAVE ? LED_DEMO_WAVE : LED_DEMO_PRESETS);
                } else {
                    led_anim_demo_stop();
                }
                break;
            case _HAPTIC: // trackball-and-haptics.md T2: the menu-bar app's preview of an effect
#if defined(HAPTIC_ENABLE)
                if (data[3] == 1) haptics_preview(data[4], data[5]);
                if (data[3] == 2) haptics_try_motor(data[4], data[5], &data[6]);
#endif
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