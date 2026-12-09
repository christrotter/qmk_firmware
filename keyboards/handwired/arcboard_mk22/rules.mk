POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER 	= pmw3360

QUANTUM_PAINTER_DRIVERS += st7789_spi
SRC += display_backlight.c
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

OPT = 2

# firmware version (semver), shown on the startup, flashing and config screens. bump it with
# claude-tools/bump-version.sh and log the release in release.md
ARCBOARD_VERSION := $(strip $(shell cat $(KEYBOARD_PATH_1)/VERSION))
OPT_DEFS += -DARCBOARD_VERSION=\"$(ARCBOARD_VERSION)\"
