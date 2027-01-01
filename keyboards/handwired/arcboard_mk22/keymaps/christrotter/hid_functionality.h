// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#if defined(RAW_ENABLE)
    // raw-hid config
    typedef struct PACKED {
        uint16_t source_id;  // first two bytes == always identifier
        uint8_t type;        // 1 byte for type
        uint8_t type_id;     // 1 byte for type id
        uint8_t payload[16]; // takes up the rest of the bytes you send; 16 cuz nice number, can be up to 26
    } hid_msg_t;
    
    typedef enum {
        // 0x01 was _APPSENSE, the app ids that picked the old per-app layers; retired in 3.0.0 for _PROFILE
        _LAYER      = 0x02,
        _ONESHOT    = 0x03,
        _DRAGSCROLL = 0x04,
        _WLED       = 0x05, // type_id: highest layer, never the mouse layer (that's _WLED_MOUSE); data[4..6] is its colour as rgb
        _HEARTBEAT  = 0x06,
        _WLED_MOUSE = 0x07, // type_id 1: mouse active, wled snaps the mouse segment on; 2: toggled on, it pulses; 0: fade it out over payload[0..1] ms (big-endian)
        _SCREENSAVER = 0x08, // no data: UI_SLEEP was pressed, the host starts the macos screensaver
        _CLOCK      = 0x09, // host to keyboard: the host's local time in payload, laid out as clock.h's CLOCK_PAYLOAD_LEN says
        _PROFILE    = 0x0A, // app profiles, until 6.0.0: an app layer comes as any other, with _LAYERS
        _WLED_SLEEP = 0x0B, // type_id 1: asleep (any keyboard sleep), wled sparkles; payload[0] 1 = rainbow, payload[1..9] three palette colours as rgb, [10..11] ms to fall asleep and [12..13] to wake, big-endian (6.4.0). 0: awake, the host puts wled back
        _FILES      = 0x0C, // host files on the spi flash, both ways: type_id is the request; storage_files.h, keyboard-files.md
        _WLED_DRAGSCROLL = 0x0D, // type_id 1: drag-scroll on, wled pulses the dragscroll segment; 0: off
        _MEETING    = 0x0E, // meeting mute and camera, both ways: type_id 1/2 toggle mic/camera, 0 the host's state; meeting.c, meeting-controls.md
        _LAYERS     = 0x10, // the layers, both ways; layers_run.c, layer-files.md
        _FIRMWARE   = 0x11, // build & flash, both ways: type_id 1 info, 2 settings schema, 3/4 settings read/write, 5 reboot, 6 bootloader, 7 the other half's rom bootloader, 8 flashing it (rom_link.c), 9 a flash run under way (host to keyboard, no reply); firmware.c, build-and-flash.md
        _IDENT      = 0x12, // both ways: type_id 1, the device's version and a version per host feature; ident.c, ident.md
        _PEDAL_LAYERS = 0x13, // reserved: the foot pedals' layer block, host and pedals only (the pedals' layers-on-pedals.md); the keyboard never sees it
        _LAYER_STATE = 0x14, // keyboard to host, relayed to the pedals: payload[0..3] the layer state big-endian, without the automouse layer; payload[4] the default layer; payload[5] 1 the clock, 2 a demo, [6..9] g_rgb_timer, [10..18] the demo's preset (5.35.0); payload[5] 4 asleep, [10..23] as _WLED_SLEEP's payload. send_layer_state
        _TELEMETRY  = 0x15, // keyboard to host, once a second while the host's heartbeat is there: scans and where the main loop's time went; type_id 2, every 10 s, how many keys were pressed (6.16.0); telemetry.c
        _DEMO       = 0x16, // host to keyboard: type_id 1 starts demo mode, 2 its rainbow wave over every led (6.12.0), 0 ends it (a key press ends it too); led_anims.c, led-animations.md R5
        _HAPTIC     = 0x17, // host to keyboard: type_id 1 plays payload[0]'s effect on payload[1]'s half (0 left, 1 right, 2 both), the app's preview; haptics.c, trackball-and-haptics.md T2
        _INACTIVE   = 0x18, // host to keyboard, no data: once a second to a board the host sees but isn't using, another being the active one (multiple-boards.md); the appsense cell shows INACTIVE
        _MOTION     = 0x1A, // keyboard to host: type_id 1 a trackball's readings, 2 the mouse buttons, while the setting is on; motion.c
        _PALETTE    = 0x0F, // keyboard to host: type_id is the sparkle palette (ui.c's UI_SPARKLE_*), payload laid out as _WLED_SLEEP's first ten bytes; for the menu-bar app's colours. palette_host_task
        _VOLUME     = 0x19, // host to keyboard: the computer's volume, on a change and every 2 s; type_id 1 with payload[0] 0-255 and payload[1] 1 when muted, 0 when it has none; volume_leds.c
    } hid_types;
    
    typedef enum {
        _ONESHOT_SHIFT = 0x01,
        _ONESHOT_LGUI  = 0x02,
        _ONESHOT_LCTRL = 0x03,
        _ONESHOT_LALT  = 0x04,
    } hid_oneshot_ids;
    
    typedef enum {
        _CYCLE_PEDAL_LAYERS = 0xBA,
    } hid_commands;
    
    // refactor this code to use the native layers...
    typedef enum {
        PEDAL_LAYER_PRESS   = 0x10, // from the foot pedals: a layer key went down; payload[0] the operation (below), payload[1] the layer
        PEDAL_LAYER_RELEASE = 0x11, // and came up
        _TOGGLE_KB_RECT = 0xDF,
    } hid_layers;

    // a pedal layer key's operation, as the pedals send it; the pedals' hid_functionality.h has the same
    typedef enum {
        PEDAL_LAYER_MO  = 1, // MO(), and LT()'s hold
        PEDAL_LAYER_TG  = 2,
        PEDAL_LAYER_TO  = 3,
        PEDAL_LAYER_OSL = 4,
    } pedal_layer_ops;
#endif // RAW_ENABLE

void cycle_pedal_layer(void);
void send_wled_layer(layer_state_t layer);
void send_layer_state(layer_state_t state);
void layer_state_host_task(void);
void send_layer_state_again(void); // master: at once, for the demo (led_anims.c)
void wled_mouse_task(void);
void wled_dragscroll_task(void);
void send_host_screensaver(void);
void wled_sleep_task(bool asleep);
void palette_host_task(void);

extern bool heartbeat_state;
extern uint32_t heartbeat_timer;
extern bool host_inactive_state;   // the host's _INACTIVE arrives: it sees this board but uses another
extern uint32_t host_inactive_timer;
