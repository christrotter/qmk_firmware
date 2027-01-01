// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define SPI_DRIVER SPID1
#define DISPLAY_SPI_DIVISOR 2
#define DISPLAY_SPI_MODE 3
#define SPI_SCK_PIN  B3
#define SPI_MISO_PIN B4
#define SPI_MOSI_PIN B5

#define ENCODER_DEFAULT_POS 3
#define ENCODER_RESOLUTIONS { 2, 2, 2 }
// which encoder is which, by index within a half (keyboard.json's rotary order, the same on both halves)
#define ENCODER_INDEX_TOP_LOWER 0 // D8/D9, top-encoder-pcb
#define ENCODER_INDEX_TOP_UPPER 1 // D10/D11, top-encoder-pcb
#define ENCODER_INDEX_RING 2      // D12/D13, mouse-encoder-pcb
// ms a pin state must hold across consecutive scans before encoder_driver_task passes it on; filters glitches on the
// ~40cm encoder lines
#define ENCODER_FILTER_MS 1

#define DISPLAY_POWER_PIN B14
#define DISPLAY_BL_PIN B1
// backlight pwm: B1 is TIM1_CH3N (AF1). TIM3 (ws2812) and TIM8 (audio) are the pin's other timers, both taken.
// only the N output is enabled, so it follows the channel's reference directly: active high = more duty, brighter
#define DISPLAY_BL_PWM_DRIVER PWMD1
#define DISPLAY_BL_PWM_CHANNEL 3
#define DISPLAY_BL_PWM_PAL_MODE 1
#define DISPLAY_BL_PWM_OUTPUT_MODE PWM_COMPLEMENTARY_OUTPUT_ACTIVE_HIGH
#define DISPLAY_BL_PWM_COUNTER_HZ 1000000 // timer tick rate; divides TIM1's 168MHz clock evenly
#define DISPLAY_BL_PWM_PERIOD 1000        // ticks per cycle: 1kHz pwm, well above visible flicker
#define DISPLAY_RST_PIN E9
#define DISPLAY_DC_PIN A7
#define DISPLAY_CS_PIN C4

#define QUANTUM_PAINTER_DISPLAY_TIMEOUT 0
#define LCD_HEIGHT 280
#define LCD_WIDTH 240

#define RGB_POWER_ENABLE_PIN D1

#define WS2812_PIN C9
#define WS2812_PWM_DRIVER PWMD3
#define WS2812_PWM_CHANNEL 4
#define WS2812_PWM_PAL_MODE 2
#define WS2812_PWM_DMA_STREAM STM32_DMA1_STREAM2
#define WS2812_PWM_DMA_CHANNEL 5

#define RGB_MATRIX_DEFAULT_HUE 5
#define RGB_MATRIX_DEFAULT_SAT 5

#define USB_VBUS_PIN B15

// µs matrix_output_unselect_delay waits after a row with a key down, so the column lines settle before the next row
#define MATRIX_SETTLE_US 30

#define SERIAL_USART_DRIVER SD1
#define SERIAL_USART_TX_PIN A9
#define SERIAL_USART_RX_PIN A10
#define SERIAL_USART_TX_PAL_MODE 7
#define SERIAL_USART_RX_PAL_MODE 7
#define SERIAL_USART_FULL_DUPLEX
// note that F405's USART1 is not pin swap capable
#ifndef SERIAL_USART_SPEED
#    define SERIAL_USART_SPEED 1200000
#endif // SERIAL_USART_SPEED

#define FORCED_SYNC_THROTTLE_MS 500

#ifdef STORAGE_ENABLE
// spi flash (W25Q128JV, U14) on the shared spi1 bus. FLASH_CS is PB0 on the mainboard schematic (an older comment
// here said B11). the board's default pull-up on PB0 keeps the chip deselected until storage.c first uses it
#    define STORAGE_FLASH_CS_PIN B0
#    define STORAGE_FLASH_SPI_DIVISOR 4      // 84 MHz / 4 = 21 MHz; the chip is rated far higher, raise once proven
#    define STORAGE_FLASH_JEDEC_ID 0xEF4018  // winbond, W25Q JV, 128 Mbit
#    define STORAGE_TEST_SECTOR 0xFFF000     // the last 4 KB sector, kept for the boot self-test (one erase per boot)
#    define STORAGE_TEST_DELAY_MS 5000       // ms after boot before the self-test, clear of the startup sync
#    define STORAGE_ERASE_TIMEOUT_MS 1000    // ms; sector erase is ~45 ms typical, 400 ms max (datasheet, from memory)
#    define STORAGE_PROGRAM_TIMEOUT_MS 20    // ms; page program is ~0.4 ms typical, 3 ms max (datasheet, from memory)
#    define STORAGE_POLL_MS 1                // ms between status reads while the chip is busy
#    define STORAGE_ERASE_BLOCK_TIMEOUT_MS 3000 // ms; a 64 KB block erase (settings) is ~150 ms typical, 2 s max (datasheet, from memory)
#    define STORAGE_BUSY_TIMEOUT_MS (STORAGE_ERASE_TIMEOUT_MS + STORAGE_ERASE_BLOCK_TIMEOUT_MS) // the file thread's wait after
                                                 // its own program or erase: the chip may then do the other user's

// littlefs (storage_fs.c): the first 4 MB of the chip. the rest is free for later (settings storage, keyboard-files.md);
// the self-test's sector is the chip's last
#    define STORAGE_FS_START 0
#    define STORAGE_FS_BLOCKS 1024           // 4 KB sectors, so 4 MB
#    define STORAGE_FS_CACHE_SIZE 256        // bytes per littlefs cache (read, program, open file): one flash page
#    define STORAGE_FS_LOOKAHEAD_SIZE 32     // bytes of free-block bitmap; 32 tracks 256 blocks per scan
#    define STORAGE_FS_STACK_SIZE 4096       // bytes, the file thread's stack (main ram); littlefs recurses a little
#    define STORAGE_FS_PAGE_GAP_MS 2         // ms the file thread rests after each page it writes; spreads writes out
#    define STORAGE_FS_RUN_US 1000           // us the file thread works before it rests, when nothing else has made it wait
#    define STORAGE_FS_REST_US 250           // us it rests then: one main loop pass (~0.3 ms) gets in
#    define STORAGE_FS_RETRIES 10            // tries at a flash command before littlefs sees an io error
#    define STORAGE_FS_IDLE_MS 50            // ms between the idle thread's checks for work
#    define STORAGE_FS_TEST_SIZE 8192        // bytes in /sys/test, written and checked after each mount
#    define STORAGE_FS_MOUNT_TRIES 3         // mount attempts before a chip with littlefs on it is reported as failed
#    define STORAGE_FILES_IDLE_TIMEOUT_MS 10000 // ms without a packet before a half-sent write is dropped (or a read closed)

// copying the host's files to the other half (storage_replicate.c, storage_split.c)
#    define STORAGE_SPLIT_RPC_MS 10          // ms between split rpcs while copying; each blocks the main loop ~0.7 ms
#    define STORAGE_SPLIT_TIMEOUT_MS 5000    // ms the file thread waits for the other half's reply before giving up; a COMMIT
                                             // (read-back, 6 renames, generation) can take over 1 s (issue 34)
#    define STORAGE_SPLIT_SETTLE_MS 2000     // ms with no host request before a host change is copied across
#    define STORAGE_SPLIT_CHECK_MS 60000     // ms between checks that both halves still match
#    define STORAGE_SPLIT_RETRY_MS 10000     // ms before trying again after the other half didn't answer

// a host sync's progress (SYNC_BEGIN .. SYNC_END), for the keymap's fins and messages
#    define STORAGE_SYNC_TIMEOUT_MS 10000    // ms without a host request before an unfinished sync counts as failed

// STORAGE_EEPROM (rules.mk): qmk's settings on this chip instead of the mcu's last flash sector (storage_eeprom.c)
#    ifdef STORAGE_EEPROM
#        define STORAGE_EEPROM_ADDR 0x400000       // the 64 KB block just after littlefs's 4 MB
#        define WEAR_LEVELING_BACKING_SIZE 65536   // bytes of log: one block erase every few hundred settings writes
#        define WEAR_LEVELING_LOGICAL_SIZE 1024    // bytes of settings, as the internal store has, so the same ones fit
#        define BACKING_STORE_WRITE_SIZE 8         // bytes per log write, as qmk's spi flash driver uses
#        define STORAGE_WIPE_MARKER_ADDR 0x1000FFF8u // the factory wipe's marker (storage_wipe.c): ccm ram's next-to-last word, beside rom_link.c's last
#    endif // STORAGE_EEPROM
#endif // STORAGE_ENABLE


// the thread that says where the main loop stopped (stuck.c)
#define STUCK_LOOK_MS 250      // ms between its looks, each a few instructions
#define STUCK_MS 5000          // ms without a pass that count as stopped; the longest on purpose is the factory wipe's ~3 s
#define STUCK_AGAIN_MS 10000   // ms until it's printed again, for a computer that wasn't listening
#define STUCK_TELL_MS 8000     // ms after the start until an earlier one's is printed, once the computer listens
#define STUCK_STACK_SIZE 1024  // bytes, for xprintf
#define STUCK_KEPT_ADDR 0x1000FF80u // ccm ram, below the input test's, the wipe's and rom_link.c's markers


// config sync settings
#define SPLIT_TRANSACTION_IDS_KB RPC_ID_KB_CONFIG_SYNC, RPC_ID_KB_STORAGE
#define KB_CONFIG_SYNC_MS 500 // ms between resends of kb_config to the slave when nothing has changed

#if defined(POINTING_DEVICE_ENABLE)
    #define PMW33XX_CS_PIN E8

    #define PMW33XX_SPI_DIVISOR 16
    #define POINTING_DEVICE_TASK_THROTTLE_MS 10 // this ensures that the trackball sensor polling happens only every 10ms
    #define MOUSE_EXTENDED_REPORT
    #define SPLIT_POINTING_ENABLE               // required for telling the master side about slave trackball state, i.e. if usb left, and tb right
    #define POINTING_DEVICE_COMBINED            // trackballs on both halves; both use CS pin E8 on their own half
    #define POINTING_DEVICE_INVERT_Y
    #define POINTING_DEVICE_INVERT_Y_RIGHT      // combined mode needs the right half's inversion set separately
    #define ROTATIONAL_TRANSFORM_ANGLE 90
    #define DRAGSCROLL_BUFFER_SIZE 0
    #define PMW33XX_CPI 600       // your mouse cpi (DPI) setting (how fast the ball tracks); note when usb main is on the left half this config needs to be 900
    #define DRAGSCROLL_CPI 100    // dragscroll cpi - interestingly, can't be set below 100?
    #define LEFT_SCROLL_CPI 100   // the left trackball is always scroll
    #define LEFT_SCROLL_DIVISOR 8 // sensor counts per scroll step on the left trackball; higher = slower
#endif

#if defined(AUDIO_ENABLE)
    // PAM8302 amp, fed differentially from both DAC pins
    #define AUDIO_PIN A4                // AMP_IN+
    #define AUDIO_PIN_ALT A5            // AMP_IN-
    #define AUDIO_PIN_ALT_AS_NEGATIVE
    #define AUDIO_POWER_CONTROL_PIN A6  // AMP_SD, the amp's active-low SD#; the audio core only wakes the amp while a sound plays
    #define AMP_POWER_PIN C7            // AMP_ON, the TPS22918 load switch feeding the amp's VDD
#endif

#define I2C_DRIVER I2CD2
#define I2C1_SCL_PIN B10
#define I2C1_SDA_PIN B11
#define I2C1_SCL_PAL_MODE 4
#define I2C1_SDA_PAL_MODE 4

#if defined(HAPTIC_ENABLE)
    // DRV2605L, one per half; its VDD and EN both sit behind the HAPTIC_ON load switch
    #define HAPTIC_POWER_PIN C8         // HAPTIC_ON, the TPS22918 load switch feeding the DRV2605L
    #define HAPTIC_POWER_OFF_MS 100     // ms the DRV2605L is held off at boot with SDA/SCL low, for a clean reset; 50 was the shortest that worked
    #define HAPTIC_TRIG_PIN D14         // HAPTIC_PWM, the DRV2605L's IN/TRIG; unused in internal trigger mode, so held low
    #define SPLIT_HAPTIC_ENABLE
    // Vybronics VG0832012 LRA: 1.8 Vrms rated, 1.85 Vrms max, 235 Hz resonant
    #define DRV2605L_FB_ERM_LRA 1
    #define DRV2605L_V_RMS 1.8
    #define DRV2605L_V_PEAK 1.85
    #define DRV2605L_F_LRA 235
    #define DRV2605L_DRIVE_TIME 16      // half the resonant period: 16 * 0.1ms + 0.5ms = 2.1ms
    // for a board set to erm motors (kb_set_haptic_motor). a 10mm coin one (type 1020-1034), checked on a board
    // 2026-12-26: rated 3V, used at 2.5-4V, starts at 2.3V, 70mA at most, 12000rpm. it runs open loop, so it needs no calibration
    #define HAPTIC_ERM_V_PEAK 3.0       // volts at full strength
    #define HAPTIC_ERM_LIBRARY 3        // 2-5 = ti's libraries B-E, for 3V motors that take 40-60, 60-80, 100-140, >140ms to spin up
    #define HAPTIC_ERM_DRIVE_TIME 25    // qmk's default for an erm
    // what the app can save for a motor (kb_haptic_t) is only used within these. the app keeps to its motors' ratings
    #define HAPTIC_V_MAX 3.3f           // volts: the DRV2605L's supply
    #define HAPTIC_LRA_HZ_MIN 140       // below this the chip's drive time doesn't fit its 5 bits
    #define HAPTIC_LRA_HZ_MAX 300
#endif

// ws2812 chain, per half; the right half's leds follow the left's, so add RGB_LEDS_PER_HALF on the right
#define RGB_KEYS_START      0
#define RGB_KEYS_COUNT      24 // 4 rows x 6 cols
#define RGB_THUMBS_START    (RGB_KEYS_START + RGB_KEYS_COUNT)
#define RGB_THUMBS_COUNT    5
#define RGB_RING_START      (RGB_THUMBS_START + RGB_THUMBS_COUNT)
#define RGB_RING_COUNT      16
#define RGB_ENC1_START      (RGB_RING_START + RGB_RING_COUNT)
#define RGB_ENC1_COUNT      4
#define RGB_DPAD_START      (RGB_ENC1_START + RGB_ENC1_COUNT)
#define RGB_DPAD_COUNT      4
#define RGB_ENC2_START      (RGB_DPAD_START + RGB_DPAD_COUNT)
#define RGB_ENC2_COUNT      4
#define RGB_INDICATOR_START (RGB_ENC2_START + RGB_ENC2_COUNT)
#define RGB_INDICATOR_COUNT 16 // 4 rows of 4
#define RGB_PANEL_START     (RGB_INDICATOR_START + RGB_INDICATOR_COUNT)
#define RGB_PANEL_COUNT     60 // wing insert, logo included
#define RGB_LEDS_PER_HALF   (RGB_PANEL_START + RGB_PANEL_COUNT) // 133, must match split_count in keyboard.json

// logo leds within the panel (0-based offsets from RGB_PANEL_START): two runs of 10
#define RGB_PANEL_LOGO_A_START   17
#define RGB_PANEL_LOGO_B_START   33
#define RGB_PANEL_LOGO_RUN_COUNT 10

// which led segment lights which encoder: on the loom, ENC1's connector carries ENCODER1 (D8/D9) and ENC2's carries
// ENCODER2 (D10/D11), so enc1 is the top lower encoder and enc2 the top upper (netlists, 2026-12-11)
// the two sides of each encoder's leds, as masks of chain offsets within its segment. the top encoder pcb chains its
// four leds U8, U1, U3, U2 round a 2x2 square, so 0 + 3 sit on one side of the wheel's roll and 1 + 2 on the other;
// the ring led pcb is an arc chained end to end (U1 to U16), so its sides are its two ends, a quarter each
#define RGB_ENC_SIDE_A  0x9    // chain 0 + 3 (U8, U2)
#define RGB_ENC_SIDE_B  0x6    // chain 1 + 2 (U1, U3)
#define RGB_RING_SIDE_A 0x000F // chain 0-3, the U1 end
#define RGB_RING_SIDE_B 0xF000 // chain 12-15, the U16 end
// how each half's encoders are mounted, a bit per encoder index (ENCODER_INDEX_*). checked on the board 2026-12-11:
// UP_CW: set if a turn up is the encoder map's clockwise (second) keycode. from the keymap, the left ring's volume up
// is anticlockwise and the right top upper's page up clockwise; the rest assume each half mirrors the other
// TOP_A: set if side A (above) is the encoder's top, clear if side B is
#define LEFT_ENCODER_UP_CW   0
#define RIGHT_ENCODER_UP_CW  ((1 << ENCODER_INDEX_TOP_LOWER) | (1 << ENCODER_INDEX_TOP_UPPER) | (1 << ENCODER_INDEX_RING))
#define LEFT_ENCODER_TOP_A   ((1 << ENCODER_INDEX_TOP_LOWER) | (1 << ENCODER_INDEX_TOP_UPPER) | (1 << ENCODER_INDEX_RING))
#define RIGHT_ENCODER_TOP_A  ((1 << ENCODER_INDEX_TOP_LOWER) | (1 << ENCODER_INDEX_TOP_UPPER) | (1 << ENCODER_INDEX_RING))

// ledmaps[] covers keys + thumbs: the left half's entries, then the right half's
#define RGB_LEDMAP_PER_HALF (RGB_KEYS_COUNT + RGB_THUMBS_COUNT)
