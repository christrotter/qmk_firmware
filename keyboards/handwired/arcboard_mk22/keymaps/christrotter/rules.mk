ifeq ($(strip $(RAW_ENABLE)), yes)
	SRC += keymaps/christrotter/hid_functionality.c
endif

# the self-test: chips, the split link and stuck keys, at boot and from DIAG; see selftest.c and input-test.md
SRC += keymaps/christrotter/selftest.c
# the input test: every input drawn on the screens with input to the mac off; see input_test.c and input-test.md
SRC += keymaps/christrotter/input_test.c

ifeq ($(strip $(RGB_MATRIX_LEDMAPS_ENABLED)), yes)
	SRC += keymaps/christrotter/rgb_ledmaps.c
	SRC += keymaps/christrotter/encoder_leds.c
	SRC += keymaps/christrotter/led_anims.c
	OPT_DEFS += -DRGB_MATRIX_LEDMAPS_ENABLED
endif

# the slave's clock, kept in the rtc and set from qmk-hid-host; see clock.c
CLOCK_ENABLE = yes
ifeq ($(strip $(CLOCK_ENABLE)), yes)
	SRC += keymaps/christrotter/clock.c
	OPT_DEFS += -DCLOCK_ENABLE
endif

# app profiles: the _APP layer, pushed by qmk-hid-host over raw hid; see app_profile.c and app-profiles.md
APP_PROFILE_ENABLE = yes
ifeq ($(strip $(RAW_ENABLE)), yes)
ifeq ($(strip $(APP_PROFILE_ENABLE)), yes)
	SRC += keymaps/christrotter/app_profile.c
	OPT_DEFS += -DAPP_PROFILE_ENABLE
endif
endif

# the layers overlay: layer edits from qmk-hid-host kept on the spi flash, read over the compiled layers; see
# layers_overlay.c and layers-overlay.md. its lookups go through app_profile.c's keymap_key_to_keycode
LAYERS_OVERLAY_ENABLE = yes
ifeq ($(strip $(RAW_ENABLE)), yes)
ifeq ($(strip $(APP_PROFILE_ENABLE)), yes)
ifeq ($(strip $(STORAGE_ENABLE)), yes)
ifeq ($(strip $(LAYERS_OVERLAY_ENABLE)), yes)
	SRC += keymaps/christrotter/layers_overlay.c
	# the factory layers on the flash, and layers.json seeded from them (layers-on-keyboard.md)
	SRC += keymaps/christrotter/layers_seed.c
	OPT_DEFS += -DLAYERS_OVERLAY_ENABLE
endif
endif
endif
endif

# meeting mute and camera keys, toggled through qmk-hid-host; see meeting.c and meeting-controls.md
MEETING_ENABLE = yes
ifeq ($(strip $(RAW_ENABLE)), yes)
ifeq ($(strip $(MEETING_ENABLE)), yes)
	SRC += keymaps/christrotter/meeting.c
	OPT_DEFS += -DMEETING_ENABLE
endif
endif

# what this firmware is, for the menu-bar app's Build & Flash: each half's version and image crc, swapped between the
# halves (the FW MISMATCH banner), the settings schema, and _FIRMWARE over raw hid; see firmware.c, settings_schema.c
# and build-and-flash.md. build_info.py works out the settings formats and the split fingerprint from the source on
# every compile; when it fails, firmware.c's #error stops the build
SRC += keymaps/christrotter/firmware.c
# the other half's rom bootloader over the split link, a spike (rom_link.c, build-and-flash.md)
SRC += keymaps/christrotter/rom_link.c
SRC += keymaps/christrotter/settings_schema.c
# _IDENT: the version and each host feature's version, for qmk-hid-host on connect; see ident.c and ident.md
SRC += keymaps/christrotter/ident.c
# the custom keycodes the keyboard runs (text, macros, tap / holds) and the tapping settings; see custom_keycodes.c and
# custom-keycodes.md. a tap / hold is qmk's tap dance; the tapping term is a setting (g_tapping_term)
TAP_DANCE_ENABLE = yes
DYNAMIC_TAPPING_TERM_ENABLE = yes
SRC += keymaps/christrotter/custom_keycodes.c
SRC += keymaps/christrotter/keycode_section.c
# _TELEMETRY: the master's scans and where its time went, once a second to qmk-hid-host; see telemetry.c
SRC += keymaps/christrotter/telemetry.c
OPT_DEFS += $(shell python3 $(KEYMAP_PATH)/build_info.py --defs)

# a host sync's progress on the fins and the slave's message area; see sync_ui.c (needs the keyboard's STORAGE_ENABLE)
SRC += keymaps/christrotter/sync_ui.c

# custom effects, incl. the sleep sparkle; see rgb_matrix_user.inc
RGB_MATRIX_CUSTOM_USER = yes

ENCODER_MAP_ENABLE = yes
AUDIO_ENABLE = yes
HAPTIC_ENABLE = yes
WPM_ENABLE = yes

# display assets, see ui.c
ifeq ($(strip $(QUANTUM_PAINTER_ENABLE)), yes)
SRC += graphics/vt323-24.qff.c
SRC += graphics/vt323-54.qff.c
SRC += graphics/qmk-logo-mono.qgf.c
SRC += graphics/bongo-base.qgf.c
SRC += graphics/bongo-left-up.qgf.c
SRC += graphics/bongo-left-down.qgf.c
SRC += graphics/bongo-right-up.qgf.c
SRC += graphics/bongo-right-down.qgf.c
endif
