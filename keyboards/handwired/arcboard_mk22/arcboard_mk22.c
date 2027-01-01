// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "arcboard_mk22.h"
#include <string.h>
#include "display_backlight.h"
#include "cpu_stats.h"
#include "stuck.h"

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
#include <math.h>
#endif  // HAPTIC_ENABLE

typedef struct {
    bool    is_dragscroll_enabled : 1;
    bool    is_super_alt_tab_active : 1;
    bool    is_alt_tab_active     : 1;
    bool    is_auto_mouse_active  : 1; // master only knows this; synced so the slave's leds can follow
#ifdef POINTING_DEVICE_ENABLE
    bool    is_motion_recorded    : 1; // the setting, the master's, so the slave saves it too, as the cpis
    uint8_t cpi[KB_CPI_COUNT]; // in PMW33XX_CPI_STEPs, by kb_cpi_t; the master's, so the slave can show and save them
#endif  // POINTING_DEVICE_ENABLE
} __attribute__((packed)) kb_config_t;

static kb_config_t kb_config = {0};

#ifdef POINTING_DEVICE_ENABLE
// the eeprom's kb block holds the cpi settings, one byte each in sensor steps; 0 (what an eeprom reset leaves) means
// the config.h default, so an untouched setting follows config.h. its last byte: whether the host records the trackballs'
// motion, 1 off, 2 on, 0 the default, off
_Static_assert(PMW33XX_CPI_MAX / PMW33XX_CPI_STEP <= UINT8_MAX, "cpi steps don't fit a byte");
_Static_assert(KB_CPI_COUNT <= sizeof(uint32_t), "cpi settings don't fit the eeprom's kb block");
_Static_assert(LEFT_SCROLL_CPI % PMW33XX_CPI_STEP == 0 && DRAGSCROLL_CPI % PMW33XX_CPI_STEP == 0, "cpi defaults must be whole sensor steps");
static const uint16_t cpi_defaults[KB_CPI_COUNT] = {[KB_CPI_RIGHT] = PMW33XX_CPI, [KB_CPI_LEFT] = LEFT_SCROLL_CPI, [KB_CPI_DRAGSCROLL] = DRAGSCROLL_CPI};
static uint8_t        cpi_saved[KB_CPI_COUNT]; // what this half's eeprom holds, resolved, so a default isn't written back
enum { MOTION_OFF = 1, MOTION_ON };
#define MOTION_BYTE (8 * KB_CPI_COUNT) // its bit in the kb block
static uint8_t motion_saved; // that byte, as this half's eeprom has it

static void cpi_load(void) {
    const uint32_t raw = eeconfig_read_kb();
    for (uint8_t i = 0; i < KB_CPI_COUNT; i++) {
        uint8_t steps = (raw >> (8 * i)) & 0xFF;
        if (steps < PMW33XX_CPI_MIN / PMW33XX_CPI_STEP || steps > PMW33XX_CPI_MAX / PMW33XX_CPI_STEP) {
            steps = cpi_defaults[i] / PMW33XX_CPI_STEP;
        }
        kb_config.cpi[i] = cpi_saved[i] = steps;
    }
    motion_saved                 = raw >> MOTION_BYTE;
    kb_config.is_motion_recorded = motion_saved == MOTION_ON;
}

// both halves: the slave saves what the master's sync brings. here, not in the sync handler, which runs on the serial thread
static void cpi_save_task(void) {
    const bool motion_same = kb_config.is_motion_recorded == (motion_saved == MOTION_ON);
    if (motion_same && !memcmp(cpi_saved, kb_config.cpi, sizeof(cpi_saved))) return;
    memcpy(cpi_saved, kb_config.cpi, sizeof(cpi_saved));
    if (!motion_same) motion_saved = kb_config.is_motion_recorded ? MOTION_ON : MOTION_OFF;
    uint32_t raw = (uint32_t)motion_saved << MOTION_BYTE;
    for (uint8_t i = 0; i < KB_CPI_COUNT; i++) {
        raw |= (uint32_t)cpi_saved[i] << (8 * i);
    }
    eeconfig_update_kb(raw);
}

bool kb_motion_recorded(void) {
    return kb_config.is_motion_recorded;
}

uint16_t kb_get_cpi(kb_cpi_t which) {
    return which < KB_CPI_COUNT ? kb_config.cpi[which] * PMW33XX_CPI_STEP : 0;
}

// the sensor counts per scroll step on the left trackball, when no layer says
#ifndef LEFT_SCROLL_DIVISOR
#    define LEFT_SCROLL_DIVISOR 8
#endif

#    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
#        define POINTING_AUTO_MOUSE_TIME AUTO_MOUSE_TIME
#    else
#        define POINTING_AUTO_MOUSE_TIME 0
#    endif
#    define POINTING_DEFAULTS                                                                                                                                  \
        {                                                                                                                                                      \
            .ball      = {[KB_BALL_RIGHT] = {.mode = KB_BALL_POINTER, .divisor = 1}, [KB_BALL_LEFT] = {.mode = KB_BALL_SCROLL, .divisor = LEFT_SCROLL_DIVISOR}}, \
            .automouse = true, .automouse_timeout = POINTING_AUTO_MOUSE_TIME,                                                                                  \
        }

void kb_pointing_defaults(kb_pointing_t* p) {
    *p = (kb_pointing_t)POINTING_DEFAULTS;
}

static kb_pointing_t pointing = POINTING_DEFAULTS; // in use: the layers' (kb_set_pointing), the defaults until the keymap sets them
static bool          pointing_pending; // a new one whose cpis and automouse timeout aren't applied yet

// a ball's cpi now: the layers' for scrolling while it scrolls, by its mode or by drag-scroll; then drag-scroll's global one
// on the right ball; then the layers' other cpi, then the global one for its mode
static uint16_t ball_cpi(kb_ball_t ball) {
    const kb_ball_settings_t* s       = &pointing.ball[ball];
    const bool                is_drag = ball == KB_BALL_RIGHT && kb_config.is_dragscroll_enabled;
    if (s->scroll_cpi && (is_drag || s->mode == KB_BALL_SCROLL)) return s->scroll_cpi;
    if (is_drag) return kb_get_cpi(KB_CPI_DRAGSCROLL);
    if (s->cpi) return s->cpi;
    if (s->mode == KB_BALL_SCROLL) return kb_get_cpi(ball == KB_BALL_LEFT ? KB_CPI_LEFT : KB_CPI_DRAGSCROLL);
    return kb_get_cpi(KB_CPI_RIGHT);
}

// each ball's cpi to its sensor, only when it changed: an spi write here, or the split sync's for the other half's
// ball, which resends it by itself (transactions.c)
static void maybe_update_pointing_device_cpi(kb_config_t* config) {
    static uint16_t applied[KB_BALLS];
    for (uint8_t ball = 0; ball < KB_BALLS; ball++) {
        const uint16_t cpi = ball_cpi(ball);
        if (cpi == applied[ball]) continue;
        applied[ball] = cpi;
        pointing_device_set_cpi_on_side(ball == KB_BALL_LEFT, cpi);
    }
}

void kb_set_pointing(const kb_pointing_t* p) {
    if (!memcmp(&pointing, p, sizeof(pointing))) return;
    pointing         = *p;
    pointing_pending = true;
}

// housekeeping: a new kb_set_pointing's cpis and automouse timeout, outside layer_state_set
static void pointing_apply_task(void) {
    if (!pointing_pending) return;
    pointing_pending = false;
    maybe_update_pointing_device_cpi(&kb_config);
#    if defined(POINTING_DEVICE_AUTO_MOUSE_ENABLE)
    if (pointing.automouse_timeout && get_auto_mouse_timeout() != pointing.automouse_timeout) set_auto_mouse_timeout(pointing.automouse_timeout);
#    endif
}

void kb_step_cpi(kb_cpi_t which, int8_t steps) {
    if (which >= KB_CPI_COUNT) return;
    const int16_t next = kb_config.cpi[which] + steps;
    kb_config.cpi[which] = CONSTRAIN(next, PMW33XX_CPI_MIN / PMW33XX_CPI_STEP, PMW33XX_CPI_MAX / PMW33XX_CPI_STEP);
    maybe_update_pointing_device_cpi(&kb_config);
}

void pointing_device_init_kb(void) {
    cpi_load(); // pointing_device_init runs after quantum_init has checked the eeprom
    pointing_device_init_user(); // set auto mouse layer, and the layers' settings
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

// the sensor can't go below 100 cpi, which is still far too many counts per scroll step for the left ball; divide them
// down by the ball's divisor, keeping the remainder. the balls scroll with different signs, as they always have: the
// right (drag-scroll) with its x inverted, the left with its y
static void convert_to_scroll(report_mouse_t* mouse_report, kb_ball_t ball, uint8_t divisor) {
    static int16_t acc_x[KB_BALLS], acc_y[KB_BALLS];
    if (divisor < 1) divisor = 1;
    acc_x[ball] += mouse_report->x;
    acc_y[ball] += mouse_report->y;
    const int16_t h = acc_x[ball] / divisor, v = acc_y[ball] / divisor;
    acc_x[ball] %= divisor;
    acc_y[ball] %= divisor;
    if (ball == KB_BALL_LEFT) {
        mouse_report->h += h;
        mouse_report->v = -v;
    } else {
        mouse_report->h -= h; // -= to invert x-axis
        mouse_report->v = v;
    }
    mouse_report->x = 0;
    mouse_report->y = 0;
}

// one ball's report by the layers' settings: off, scroll or the pointer, then its axes flipped and swapped
static void apply_ball(report_mouse_t* report, kb_ball_t ball) {
    const kb_ball_settings_t* s    = &pointing.ball[ball];
    const uint8_t             mode = ball == KB_BALL_RIGHT && kb_config.is_dragscroll_enabled ? KB_BALL_SCROLL : s->mode;
    if (mode == KB_BALL_OFF) {
        report->x = report->y = 0;
        report->h = report->v = 0;
        return;
    }
    if (mode == KB_BALL_SCROLL) {
        convert_to_scroll(report, ball, s->divisor);
        if (s->invert_x) report->h = -report->h;
        if (s->invert_y) report->v = -report->v;
        if (s->swap) {
            const mouse_hv_report_t h = report->h;
            report->h                 = report->v;
            report->v                 = h;
        }
    } else {
        if (s->invert_x) report->x = -report->x;
        if (s->invert_y) report->y = -report->y;
        if (s->swap) {
            const mouse_xy_report_t x = report->x;
            report->x                 = report->y;
            report->y                 = x;
        }
    }
}

// auto mouse only sees the combined report, so remember the movement that may raise it
static report_mouse_t report_for_auto_mouse;

__attribute__((weak)) bool kb_ball_report_user(kb_ball_t ball, uint16_t cpi, const report_mouse_t* report) {
    return true;
}

// a ball the keymap doesn't want this time moves nothing
static void ball_hook(report_mouse_t* report, kb_ball_t ball) {
    if (kb_ball_report_user(ball, ball_cpi(ball), report)) return;
    report->x = report->y = 0;
    report->h = report->v = 0;
}

report_mouse_t pointing_device_task_combined_kb(report_mouse_t left_report, report_mouse_t right_report) {
    ball_hook(&left_report, KB_BALL_LEFT);
    ball_hook(&right_report, KB_BALL_RIGHT);
    apply_ball(&left_report, KB_BALL_LEFT);
    apply_ball(&right_report, KB_BALL_RIGHT);
    // the right ball raises it as before, scrolling or not; the left only as a pointer (a layer's)
    report_for_auto_mouse = right_report;
    if (pointing.ball[KB_BALL_LEFT].mode == KB_BALL_POINTER) {
        report_for_auto_mouse.x += left_report.x;
        report_for_auto_mouse.y += left_report.y;
    }
    return pointing_device_combine_reports(left_report, right_report);
}

// the right trackball (and buttons) may activate the auto mouse layer, the left one only when a layer makes it a
// pointer, and nothing on a layer whose automouse is off
bool auto_mouse_activation(report_mouse_t mouse_report) {
    static int16_t total_x, total_y, total_h, total_v;
    if (!pointing.automouse) {
        total_x = total_y = total_h = total_v = 0;
        return false;
    }
    total_x += report_for_auto_mouse.x;
    total_y += report_for_auto_mouse.y;
    total_h += report_for_auto_mouse.h;
    total_v += report_for_auto_mouse.v;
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
    stuck_init();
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

#ifdef HAPTIC_ENABLE
// stops the auto-calibration that drv2605l_init() starts, and leaves the rest of its settings; keyboard_post_init_kb says why
static void haptic_abort_calibration(void) {
    drv2605l_write(DRV2605L_REG_MODE, 0x40);
    drv2605l_write(DRV2605L_REG_MODE, 0x00);
}

// a saved voltage in volts: 1 more than its steps of 50 mV, 0 and more than the board has being the config.h's
static float haptic_volts(uint8_t saved, float otherwise) {
    const float volts = (saved - 1) * 0.05f;
    return saved > 1 && volts <= HAPTIC_V_MAX ? volts : otherwise;
}

// a saved number for some bits of a register: 1 more than it is, 0 and more than the bits hold being the config.h's
static uint8_t haptic_bits(uint8_t saved, uint8_t most, uint8_t otherwise) {
    return saved && saved <= most + 1 ? saved - 1 : otherwise;
}

static uint8_t haptic_register(float value) {
    return value <= 0 ? 0 : value >= 255 ? 255 : (uint8_t)value;
}

void kb_set_haptic_motor(const kb_haptic_t *motor) {
    static kb_haptic_t current = {.kind = KB_HAPTIC_LRA}; // what qmk's init is built for (config.h)
    if (motor->kind >= KB_HAPTIC_MOTORS || !memcmp(motor, &current, sizeof(current))) return;
    current              = *motor;
    const uint8_t *drive = motor->drive;

    // only what depends on the motor: qmk's init has written the rest, which both kinds share. the erm is open loop
    // already (DRV2605L_ERM_OPEN_LOOP's default), and then the chip ignores the rated voltage. the formulas are its too
    drv2605l_reg_feedback_ctrl_t feedback = {.bits = {.BRAKE_FACTOR = DRV2605L_FB_BRAKEFACTOR, .LOOP_GAIN = DRV2605L_FB_LOOPGAIN}};
    drv2605l_reg_ctrl1_t         ctrl1    = {.bits = {.C1_AC_COUPLE = DRV2605L_AC_COUPLE, .C1_STARTUP_BOOST = DRV2605L_STARTUP_BOOST}};
    // what follows the motor's own swing between two drives. an erm runs open loop, so it has the config.h's
    drv2605l_reg_ctrl2_t         ctrl2    = {.bits = {.C2_BIDIR_INPUT = DRV2605L_BIDIR_INPUT, .C2_BRAKE_STAB = DRV2605L_BRAKE_STAB, .C2_SAMPLE_TIME = DRV2605L_SAMPLE_TIME, .C2_BLANKING_TIME = DRV2605L_BLANKING_TIME, .C2_IDISS_TIME = DRV2605L_IDISS_TIME}};
    uint8_t                      clamp, library, overdrive = 0, braking = 0;
    drv2605l_write(DRV2605L_REG_GO, 0x00);
    if (motor->kind == KB_HAPTIC_LRA) {
        const uint8_t  saved_hz  = drive[KB_HAPTIC_LRA_RESONANCE];
        const uint16_t resonance = saved_hz ? saved_hz + 99 : DRV2605L_F_LRA;
        const bool     in_range  = resonance >= HAPTIC_LRA_HZ_MIN && resonance <= HAPTIC_LRA_HZ_MAX;
        const float    hz        = in_range ? resonance : DRV2605L_F_LRA;
        const float    rated     = haptic_volts(drive[KB_HAPTIC_LRA_RATED], DRV2605L_V_RMS);
        ctrl2.bits.C2_SAMPLE_TIME   = haptic_bits(drive[KB_HAPTIC_LRA_SAMPLE], 3, DRV2605L_SAMPLE_TIME);
        ctrl2.bits.C2_BLANKING_TIME = haptic_bits(drive[KB_HAPTIC_LRA_BLANKING], 3, DRV2605L_BLANKING_TIME);
        ctrl2.bits.C2_IDISS_TIME    = haptic_bits(drive[KB_HAPTIC_LRA_DISSIPATION], 3, DRV2605L_IDISS_TIME);
        // the rated voltage's register depends on the sample time, so the motor still gets what it's rated for
        const float    sampled   = 4 * (150 + ctrl2.bits.C2_SAMPLE_TIME * 50) * 0.000001f + 0.0003f;
        drv2605l_write(DRV2605L_REG_RATED_VOLTAGE, haptic_register(rated * sqrtf(1 - sampled * hz) / 0.02071f));
        clamp                    = haptic_register(haptic_volts(drive[KB_HAPTIC_LRA_PEAK], DRV2605L_V_PEAK) / sqrtf(1 - hz * 0.0008f) / 0.02133f);
        // where nothing's saved it's half the resonant period: n * 0.1ms + 0.5ms
        ctrl1.bits.C1_DRIVE_TIME = haptic_bits(drive[KB_HAPTIC_LRA_DRIVE], 31, haptic_register((500 / hz - 0.5f) * 10));
        feedback.bits.ERM_LRA    = 1;
        const uint8_t saved      = drive[KB_HAPTIC_LRA_FEEDBACK];
        if (saved && saved <= 32) { // the brake factor's 3 bits, then the loop gain's 2
            feedback.bits.BRAKE_FACTOR = (saved - 1) >> 2;
            feedback.bits.LOOP_GAIN    = (saved - 1) & 3;
        }
        library = DRV2605L_LIBRARY;
    } else {
        clamp                    = haptic_register(haptic_volts(drive[KB_HAPTIC_ERM_VOLTS], HAPTIC_ERM_V_PEAK) / 0.02196f);
        ctrl1.bits.C1_DRIVE_TIME = HAPTIC_ERM_DRIVE_TIME;
        library                  = drive[KB_HAPTIC_ERM_LIBRARY];
        if (library < 2 || library > 5) library = HAPTIC_ERM_LIBRARY;
        overdrive = drive[KB_HAPTIC_ERM_OVERDRIVE]; // signed, in steps of 5 ms, as the chip has them
        braking   = drive[KB_HAPTIC_ERM_BRAKING];
    }
    drv2605l_write(DRV2605L_REG_OVERDRIVE_CLAMP_VOLTAGE, clamp);
    drv2605l_write(DRV2605L_REG_FEEDBACK_CTRL, feedback.raw);
    drv2605l_write(DRV2605L_REG_CTRL1, ctrl1.raw);
    drv2605l_write(DRV2605L_REG_CTRL2, ctrl2.raw);
    drv2605l_write(DRV2605L_REG_LIBRARY_SELECTION, library);
    drv2605l_write(DRV2605L_REG_OVERDRIVE_TIME_OFFSET, overdrive);
    drv2605l_write(DRV2605L_REG_BRAKE_TIME_OFFSET, braking);
}
#endif // HAPTIC_ENABLE

void keyboard_post_init_kb(void) {
    cpu_stats_init(); // before the file thread starts, so its time is counted from the first switch
#ifdef HAPTIC_ENABLE
    // drv2605l_init() kicks off auto-calibration and switches modes without waiting for it. left to run, it fails
    // (DIAG_RESULT set) and that drv won't play; the slave only worked because split sync traffic happened to cut it short.
    // standby aborts it immediately on both halves, keeping the rest of the init's settings.
    haptic_abort_calibration();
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
    stuck_task();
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
    pointing_apply_task();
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
