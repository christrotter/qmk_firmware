// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "arcboard_mk22.h"
#include <string.h>
#include "display_backlight.h"
#include "cpu_stats.h"

#ifdef STORAGE_ENABLE
#include "storage.h"
#include "storage_split.h"
#endif  // STORAGE_ENABLE

#ifdef STORAGE_EEPROM
#include "storage_eeprom.h"
#endif  // STORAGE_EEPROM

#ifdef SPLIT_KEYBOARD
#include "transactions.h"
#endif  // SPLIT_KEYBOARD

#ifdef HAPTIC_ENABLE
#include "drv2605l.h"
#endif  // HAPTIC_ENABLE

typedef struct {
    bool    is_dragscroll_enabled : 1;
    bool    is_super_alt_tab_active : 1;
    bool    is_alt_tab_active     : 1;
    bool    is_auto_mouse_active  : 1; // master only knows this; synced so the slave's leds can follow
#ifdef POINTING_DEVICE_ENABLE
    uint8_t cpi[KB_CPI_COUNT]; // in PMW33XX_CPI_STEPs, by kb_cpi_t; the master's, so the slave can show and save them
#endif  // POINTING_DEVICE_ENABLE
} __attribute__((packed)) kb_config_t;

static kb_config_t kb_config = {0};

#ifdef POINTING_DEVICE_ENABLE
// the eeprom's kb block holds the cpi settings, one byte each in sensor steps; 0 (what an eeprom reset leaves) means
// the config.h default, so an untouched setting follows config.h
_Static_assert(PMW33XX_CPI_MAX / PMW33XX_CPI_STEP <= UINT8_MAX, "cpi steps don't fit a byte");
_Static_assert(KB_CPI_COUNT <= sizeof(uint32_t), "cpi settings don't fit the eeprom's kb block");
_Static_assert(LEFT_SCROLL_CPI % PMW33XX_CPI_STEP == 0 && DRAGSCROLL_CPI % PMW33XX_CPI_STEP == 0, "cpi defaults must be whole sensor steps");
static const uint16_t cpi_defaults[KB_CPI_COUNT] = {[KB_CPI_RIGHT] = PMW33XX_CPI, [KB_CPI_LEFT] = LEFT_SCROLL_CPI, [KB_CPI_DRAGSCROLL] = DRAGSCROLL_CPI};
static uint8_t        cpi_saved[KB_CPI_COUNT]; // what this half's eeprom holds, resolved, so a default isn't written back

static void cpi_load(void) {
    const uint32_t raw = eeconfig_read_kb();
    for (uint8_t i = 0; i < KB_CPI_COUNT; i++) {
        uint8_t steps = (raw >> (8 * i)) & 0xFF;
        if (steps < PMW33XX_CPI_MIN / PMW33XX_CPI_STEP || steps > PMW33XX_CPI_MAX / PMW33XX_CPI_STEP) {
            steps = cpi_defaults[i] / PMW33XX_CPI_STEP;
        }
        kb_config.cpi[i] = cpi_saved[i] = steps;
    }
}

// both halves: the slave saves what the master's sync brings. here, not in the sync handler, which runs on the serial thread
static void cpi_save_task(void) {
    if (!memcmp(cpi_saved, kb_config.cpi, sizeof(cpi_saved))) return;
    memcpy(cpi_saved, kb_config.cpi, sizeof(cpi_saved));
    uint32_t raw = 0;
    for (uint8_t i = 0; i < KB_CPI_COUNT; i++) {
        raw |= (uint32_t)cpi_saved[i] << (8 * i);
    }
    eeconfig_update_kb(raw);
}

uint16_t kb_get_cpi(kb_cpi_t which) {
    return which < KB_CPI_COUNT ? kb_config.cpi[which] * PMW33XX_CPI_STEP : 0;
}

static void maybe_update_pointing_device_cpi(kb_config_t* config) {
    pointing_device_set_cpi_on_side(true, kb_get_cpi(KB_CPI_LEFT));
    pointing_device_set_cpi_on_side(false, kb_get_cpi(config->is_dragscroll_enabled ? KB_CPI_DRAGSCROLL : KB_CPI_RIGHT));
}

void kb_step_cpi(kb_cpi_t which, int8_t steps) {
    if (which >= KB_CPI_COUNT) return;
    const int16_t next = kb_config.cpi[which] + steps;
    kb_config.cpi[which] = CONSTRAIN(next, PMW33XX_CPI_MIN / PMW33XX_CPI_STEP, PMW33XX_CPI_MAX / PMW33XX_CPI_STEP);
    maybe_update_pointing_device_cpi(&kb_config);
}

void pointing_device_init_kb(void) {
    cpi_load(); // pointing_device_init runs after quantum_init has checked the eeprom
    pointing_device_init_user(); // set auto mouse layer
    maybe_update_pointing_device_cpi(&kb_config);
}

bool kb_get_pointer_dragscroll_enabled(void) {
    return kb_config.is_dragscroll_enabled;
}
void kb_set_pointer_dragscroll_enabled(bool enable) {
    kb_config.is_dragscroll_enabled = enable;
    maybe_update_pointing_device_cpi(&kb_config);
}
bool kb_get_auto_mouse_active(void) {
    return kb_config.is_auto_mouse_active;
}
#endif  // POINTING_DEVICE_ENABLE

// super-alt-tab functionality
bool kb_get_super_alt_tab_state(void) {
    return kb_config.is_super_alt_tab_active;
}
void kb_set_super_alt_tab_active(void) {
    kb_config.is_super_alt_tab_active = true;
}
void kb_set_super_alt_tab_off(void) {
    kb_config.is_super_alt_tab_active = false;
}

// alt-tab functionality
bool kb_get_alt_tab_state(void) {
    return kb_config.is_alt_tab_active;
}
void kb_set_alt_tab_active(void) {
    kb_config.is_alt_tab_active = true;
}
void kb_set_alt_tab_off(void) {
    kb_config.is_alt_tab_active = false;
}

#ifdef POINTING_DEVICE_ENABLE
#    ifdef CONSOLE_ENABLE
static void debug_kb_config_to_console(kb_config_t* config) {
    dprintf("(arcboard) process_record_kb: config = {\n"
            "\tis_dragscroll_enabled=%u\n"
            "\tis_super_alt_tab_active=%u\n"
            "\tis_alt_tab_active=%u\n"
            "}\n",
            config->is_dragscroll_enabled, config->is_super_alt_tab_active, config->is_alt_tab_active);
}
#    endif // CONSOLE_ENABLE

// the sensor can't go below 100 cpi, which is still far too many counts per scroll step; divide them down, keeping the remainder
#ifndef LEFT_SCROLL_DIVISOR
#    define LEFT_SCROLL_DIVISOR 8
#endif

static void convert_to_scroll(report_mouse_t* mouse_report, bool reverse) {
    if (reverse) {
        static int16_t acc_x = 0, acc_y = 0;
        acc_x += mouse_report->x;
        acc_y += mouse_report->y;
        mouse_report->h += acc_x / LEFT_SCROLL_DIVISOR;
        mouse_report->v = -(acc_y / LEFT_SCROLL_DIVISOR);
        acc_x %= LEFT_SCROLL_DIVISOR;
        acc_y %= LEFT_SCROLL_DIVISOR;
    } else {
        mouse_report->h -= mouse_report->x; // -= to invert x-axis
        mouse_report->v =  mouse_report->y;
    }
    mouse_report->x = 0;
    mouse_report->y = 0;
}

// auto mouse only sees the combined report, so remember the right-side movement for it
static report_mouse_t right_report_for_auto_mouse;

report_mouse_t pointing_device_task_combined_kb(report_mouse_t left_report, report_mouse_t right_report) {
    convert_to_scroll(&left_report, true); // left trackball is always scroll
    if (kb_config.is_dragscroll_enabled) {
        convert_to_scroll(&right_report, false);
    }
    right_report_for_auto_mouse = right_report;
    return pointing_device_combine_reports(left_report, right_report);
}

// only the right trackball (and buttons) may activate the auto mouse layer; left scrolling is ignored
bool auto_mouse_activation(report_mouse_t mouse_report) {
    static int16_t total_x, total_y, total_h, total_v;
    total_x += right_report_for_auto_mouse.x;
    total_y += right_report_for_auto_mouse.y;
    total_h += right_report_for_auto_mouse.h;
    total_v += right_report_for_auto_mouse.v;
    bool activated = abs(total_x) > AUTO_MOUSE_THRESHOLD || abs(total_y) > AUTO_MOUSE_THRESHOLD || abs(total_h) > AUTO_MOUSE_THRESHOLD || abs(total_v) > AUTO_MOUSE_THRESHOLD || mouse_report.buttons;
    if (activated) {
        total_x = total_y = total_h = total_v = 0;
    }
    return activated;
}

report_mouse_t pointing_device_task_kb(report_mouse_t mouse_report) {
    return pointing_device_task_user(mouse_report);
}

bool is_mouse_record_kb(uint16_t keycode, keyrecord_t* record) {
    switch(keycode) {
        case QK_LAYER_LOCK:
            return true;
        case DRAGSCROLL_MODE_TOGGLE:
            return true;
        default:
            break;
    }
    return  is_mouse_record_user(keycode, record);
}
#endif  // POINTING_DEVICE_ENABLE

bool process_record_kb(uint16_t keycode, keyrecord_t* record) {
#ifdef POINTING_DEVICE_ENABLE
    switch (keycode) {
        case DRAGSCROLL_MODE_TOGGLE:
            if (record->event.pressed) {
                kb_set_pointer_dragscroll_enabled(!kb_get_pointer_dragscroll_enabled());
                #ifdef CONSOLE_ENABLE
                    xprintf("process_record_kb: DRAGSCROLL_MODE_TOGGLE");
                    debug_kb_config_to_console(&kb_config);
                #endif // CONSOLE_ENABLE
            }
            break;
    }
#endif  // POINTING_DEVICE_ENABLE
    return process_record_user(keycode, record);
}

#ifdef SPLIT_KEYBOARD
void kb_config_sync_handler(uint8_t initiator2target_buffer_size, const void* initiator2target_buffer, uint8_t target2initiator_buffer_size, void* target2initiator_buffer) {
    if (initiator2target_buffer_size == sizeof(kb_config)) {
        memcpy(&kb_config, initiator2target_buffer, sizeof(kb_config));
    }
}
#endif  // SPLIT_KEYBOARD

#ifdef ENCODER_ENABLE
// the encoder pcbs pull A/B up themselves and feed them out through 10k into 10nF. the mcu's own ~40k pull-up would
// divide a closed contact's low up to ~0.7V, which loom ground offset (led current) and crosstalk then push past VIL.
void encoder_quadrature_init_pin(uint8_t index, bool pad_b) {
    const pin_t pads_a[] = ENCODER_A_PINS;
    const pin_t pads_b[] = ENCODER_B_PINS;
    gpio_set_pin_input(pad_b ? pads_b[index] : pads_a[index]);
}

// the encoder lines are ~40cm long (mainboard + ffc loom) and run alongside ws2812 data; only hand a reading to the
// quadrature decoder once it's been seen on consecutive scans spanning ENCODER_FILTER_MS, so sub-scan glitches never count.
extern uint8_t encoder_quadrature_read_pin(uint8_t index, bool pad_b);
extern void    encoder_quadrature_handle_read(uint8_t index, uint8_t pin_a_state, uint8_t pin_b_state);

void encoder_driver_task(void) {
    static uint8_t  pending[NUM_ENCODERS_MAX_PER_SIDE];
    static uint16_t pending_since[NUM_ENCODERS_MAX_PER_SIDE];
#    ifdef SPLIT_KEYBOARD
    const uint8_t count = is_keyboard_left() ? NUM_ENCODERS_LEFT : NUM_ENCODERS_RIGHT;
#    else
    const uint8_t count = NUM_ENCODERS;
#    endif

    for (uint8_t i = 0; i < count; i++) {
        uint8_t state = encoder_quadrature_read_pin(i, false) | (encoder_quadrature_read_pin(i, true) << 1);
        if (state != pending[i]) {
            pending[i]       = state;
            pending_since[i] = timer_read();
        } else if (timer_elapsed(pending_since[i]) >= ENCODER_FILTER_MS) {
            encoder_quadrature_handle_read(i, state & 1, state >> 1);
        }
    }
}
#endif // ENCODER_ENABLE

void keyboard_pre_init_kb(void) {
#ifdef STORAGE_EEPROM
    storage_eeprom_boot_done(); // qmk's settings playback (keyboard_setup) is over: issue 35's counters stop there
#endif
#ifdef HAPTIC_ENABLE
    // haptic_init() talks to the drv2605l over i2c, so its supply has to come up first.
    // the load switch's CT cap gives a ~12ms ramp, well inside protocol_pre_init()'s 50ms wait.
    gpio_set_pin_output_push_pull(HAPTIC_TRIG_PIN);
    gpio_write_pin_low(HAPTIC_TRIG_PIN);
    // the i2c pull-ups are on the always-on 3v3, so with only HAPTIC_ON low the drv is still fed through SDA/SCL and
    // doesn't reset. a soft reset (EE_CLR) left the right half's drv half-powered and stuck (mode 0x03, ignoring writes)
    // until the board was unplugged. holding SDA/SCL low too gives every boot a clean power-on; i2c_init() takes the
    // pins back later
    gpio_set_pin_output_push_pull(HAPTIC_POWER_PIN);
    gpio_write_pin_low(HAPTIC_POWER_PIN);
    gpio_set_pin_output_push_pull(I2C1_SCL_PIN);
    gpio_write_pin_low(I2C1_SCL_PIN);
    gpio_set_pin_output_push_pull(I2C1_SDA_PIN);
    gpio_write_pin_low(I2C1_SDA_PIN);
    wait_ms(HAPTIC_POWER_OFF_MS);
    gpio_set_pin_input(I2C1_SCL_PIN);
    gpio_set_pin_input(I2C1_SDA_PIN);
    gpio_write_pin_high(HAPTIC_POWER_PIN);
#endif  // HAPTIC_ENABLE
    keyboard_pre_init_user();
}

void keyboard_post_init_kb(void) {
    cpu_stats_init(); // before the file thread starts, so its time is counted from the first switch
#ifdef HAPTIC_ENABLE
    // drv2605l_init() kicks off auto-calibration and switches modes without waiting for it. left to run, it fails
    // (DIAG_RESULT set) and that drv won't play; the slave only worked because split sync traffic happened to cut it short.
    // standby aborts it immediately on both halves, keeping the rest of the init's settings.
    drv2605l_write(DRV2605L_REG_MODE, 0x40);
    drv2605l_write(DRV2605L_REG_MODE, 0x00);
#endif  // HAPTIC_ENABLE

    // Turn on the RGB
    gpio_set_pin_output(RGB_POWER_ENABLE_PIN);
    gpio_write_pin_high(RGB_POWER_ENABLE_PIN);
    gpio_set_pin_output(DISPLAY_POWER_PIN);
    gpio_write_pin_high(DISPLAY_POWER_PIN);
    display_backlight_init(); // off until the keymap turns it up
    
    #ifdef POINTING_DEVICE_ENABLE
    maybe_update_pointing_device_cpi(&kb_config);
    #endif  // POINTING_DEVICE_ENABLE

    #ifdef SPLIT_KEYBOARD
    transaction_register_rpc(RPC_ID_KB_CONFIG_SYNC, kb_config_sync_handler);
    #ifdef STORAGE_ENABLE
    storage_split_init();
    #endif  // STORAGE_ENABLE
    #endif  // SPLIT_KEYBOARD

    keyboard_post_init_user();
}

void housekeeping_task_kb(void) {
    cpu_stats_pass();
    #if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
    if (is_keyboard_master()) {
        kb_config.is_auto_mouse_active = is_auto_mouse_active();
    }
    #endif  // POINTING_DEVICE_AUTO_MOUSE_ENABLE

    #ifdef STORAGE_ENABLE
    storage_task(); // both halves: each tests its own chip
    #endif  // STORAGE_ENABLE

    #ifdef POINTING_DEVICE_ENABLE
    cpi_save_task();
    #endif  // POINTING_DEVICE_ENABLE

    #ifdef SPLIT_KEYBOARD
    if (is_keyboard_master()) {
        // Keep track of the last state, so that we can tell if we need to propagate to slave.
        static kb_config_t last_kb_config = {0};
        static uint32_t           last_sync             = 0;
        bool                      needs_sync            = false;

        // Check if the state values are different.
        if (memcmp(&kb_config, &last_kb_config, sizeof(kb_config))) {
            needs_sync = true;
            memcpy(&last_kb_config, &kb_config, sizeof(kb_config));
        }
        // Send to slave every KB_CONFIG_SYNC_MS regardless of state change.
        if (timer_elapsed32(last_sync) > KB_CONFIG_SYNC_MS) {
            needs_sync = true;
        }

        if (needs_sync) {
            // this is one of those one-way data transfers mentioned in the docs; does not need SPLIT_TRANSPORT=custom
            if (transaction_rpc_send(RPC_ID_KB_CONFIG_SYNC, sizeof(kb_config), &kb_config)) {
                last_sync = timer_read32();
            }
        }
    }
    #endif  // SPLIT_KEYBOARD
}

void matrix_output_unselect_delay(uint8_t line, bool key_pressed) {
    if (key_pressed) {
        wait_us(MATRIX_SETTLE_US);
    }
}
