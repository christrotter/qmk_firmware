POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER 	= pmw3360

QUANTUM_PAINTER_DRIVERS += st7789_spi
SRC += display_backlight.c
SRC += stuck.c stuck_places.c # says where the main loop stopped, when it does (issue 49)
# STUCK_TEST=yes ./build.sh build: the main loop stops once on purpose, for 12 s, 30 s after the start, to try stuck.c
ifeq ($(strip $(STUCK_TEST)), yes)
    OPT_DEFS += -DSTUCK_TEST
endif
SRC += cpu_stats.c # the scan telemetry's thread times (chconf.h's switch hook)
RAW_ENABLE = yes
KEYBOARD_SHARED_EP = yes

# LED settings
RGB_MATRIX_LEDMAPS_ENABLED = yes 	# turn on per-key colours

SERIAL_DRIVER = usart
AUDIO_DRIVER = dac_basic
HAPTIC_DRIVER = drv2605l

# FLASH_DRIVER = spi

# spi flash storage (W25Q128JV): a boot self-test, then littlefs on its own thread; keyboard-files.md
STORAGE_ENABLE ?= yes
ifeq ($(strip $(STORAGE_ENABLE)), yes)
    SRC += storage.c storage_flash.c storage_fs.c storage_files.c storage_split.c storage_replicate.c littlefs/lfs.c littlefs/lfs_util.c
    OPT_DEFS += -DSTORAGE_ENABLE
    # littlefs: no heap (every buffer is static, see storage_fs.c), and no logging or asserts (there's no console)
    OPT_DEFS += -DLFS_NO_MALLOC -DLFS_NO_ASSERT -DLFS_NO_DEBUG -DLFS_NO_WARN -DLFS_NO_ERROR
    SPI_DRIVER_REQUIRED = yes
endif

# settings (qmk's eeprom) on the spi flash instead of the mcu's last flash sector, whose erase freezes the mcu for ~1-2 s
# (keyboard-files.md, phases 7 and 8). on since 4.0.0. switching resets the settings once; each store keeps its own copy,
# so switching back finds the internal one as it was.
# to turn it off in an emergency (settings lost or not saving, chip failing its self-test): build and flash both halves
# with STORAGE_EEPROM=no ./build.sh flash, or for good change the line below to "STORAGE_EEPROM ?= no" (a line added
# further down is too late: the ifeq below has already been read). STORAGE_ENABLE = no needs this off too
STORAGE_EEPROM ?= yes
ifeq ($(strip $(STORAGE_EEPROM)), yes)
    ifneq ($(strip $(STORAGE_ENABLE)), yes)
        $(error STORAGE_EEPROM needs STORAGE_ENABLE)
    endif
    # in a file of its own: qmk's tools read EEPROM_DRIVER and friends from rules.mk's text, whatever the ifeq says
    include $(KEYBOARD_PATH_1)/storage_eeprom.mk
endif

OPT = 2

# firmware version (semver), shown on the startup, flashing and config screens. bump it with
# claude-tools/bump-version.sh and log the release in release.md
ARCBOARD_VERSION := $(strip $(shell cat $(KEYBOARD_PATH_1)/VERSION))
OPT_DEFS += -DARCBOARD_VERSION=\"$(ARCBOARD_VERSION)\"
