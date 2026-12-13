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
        _PROFILE    = 0x0A, // app profiles, both ways: type_id is begin/entries/commit/ack; app_profile.c, app-profiles.md
        _WLED_SLEEP = 0x0B, // type_id 1: asleep (any keyboard sleep), wled sparkles; payload[0] 1 = rainbow, payload[1..9] three palette colours as rgb. 0: awake, the host puts wled back
        _FILES      = 0x0C, // host files on the spi flash, both ways: type_id is the request; storage_files.h, keyboard-files.md
        _WLED_DRAGSCROLL = 0x0D, // type_id 1: drag-scroll on, wled pulses the dragscroll segment; 0: off
        _MEETING    = 0x0E, // meeting mute and camera, both ways: type_id 1/2 toggle mic/camera, 0 the host's state; meeting.c, meeting-controls.md
        _LAYERS     = 0x10, // the layers overlay, both ways: type_id 1 info, 2 a layer's name; layers_overlay.c, layers-overlay.md
        _FIRMWARE   = 0x11, // build & flash, both ways: type_id 1 info, 2 settings schema, 3/4 settings read/write, 5 reboot, 6 bootloader, 7 the other half's rom bootloader, 8 flashing it (rom_link.c), 9 a flash run under way (host to keyboard, no reply); firmware.c, build-and-flash.md
        _IDENT      = 0x12, // both ways: type_id 1, the device's version and a version per host feature; ident.c, ident.md
        _PALETTE    = 0x0F, // keyboard to host: type_id is the sparkle palette (ui.c's UI_SPARKLE_*), payload laid out as _WLED_SLEEP's; for the menu-bar app's colours. palette_host_task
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
        _TOGGLE_KB_RECT = 0xDF,
    } hid_layers;
#endif // RAW_ENABLE

void cycle_pedal_layer(void);
void send_wled_layer(layer_state_t layer);
void wled_mouse_task(void);
void wled_dragscroll_task(void);
void send_host_screensaver(void);
void wled_sleep_task(bool asleep);
void palette_host_task(void);

extern bool heartbeat_state;
extern uint32_t heartbeat_timer;
