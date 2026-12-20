
# led animations (led_anims.c, the mk22's led-animations.md R6): the effects, the keyboard's clock and its rpc
SRC += keymaps/christrotter/led_anims.c

ifeq ($(strip $(RGB_MATRIX_LEDMAPS_ENABLED)), yes)
	SRC += keymaps/christrotter/rgb_ledmaps.c
	OPT_DEFS += -DRGB_MATRIX_LEDMAPS_ENABLED
endif

ifeq ($(strip $(RAW_ENABLE)), yes)
	SRC += keymaps/christrotter/hid_functionality.c
	# _IDENT and _FIRMWARE INFO for qmk-hid-host (ident.c, firmware.c; the mk22's ident.md)
	SRC += keymaps/christrotter/ident.c
	SRC += keymaps/christrotter/firmware.c
	# the layer block from the host, over the compiled layers (layer_block.c, layers-on-pedals.md)
	PEDAL_LAYERS_ENABLE ?= yes
	ifeq ($(strip $(PEDAL_LAYERS_ENABLE)), yes)
		SRC += keymaps/christrotter/layer_block.c
		OPT_DEFS += -DPEDAL_LAYERS_ENABLE
	endif
	# app profiles: the _APP layer, filled by qmk-hid-host (app_profile.c); needs raw hid for the pushes and the split
	# rpc for the slave's leds
	APP_PROFILE_ENABLE ?= yes
	ifeq ($(strip $(APP_PROFILE_ENABLE)), yes)
		SRC += keymaps/christrotter/app_profile.c
		OPT_DEFS += -DAPP_PROFILE_ENABLE
	endif
endif

# which half a build is for: ./build.sh builds both. EE_HANDS keeps the half in eeprom, which EE_CLR erases, so each
# half's firmware writes it back at boot (quantum/split_common/split_util.c)
ifeq ($(strip $(PEDAL_HAND)), left)
	OPT_DEFS += -DINIT_EE_HANDS_LEFT
else ifeq ($(strip $(PEDAL_HAND)), right)
	OPT_DEFS += -DINIT_EE_HANDS_RIGHT
endif

# the version (VERSION, two folders up) as numbers, for _IDENT and _FIRMWARE INFO
PEDALS_VERSION := $(subst ., ,$(strip $(shell cat $(KEYMAP_PATH)/../../VERSION)))
OPT_DEFS += -DPEDALS_VERSION_MAJOR=$(word 1,$(PEDALS_VERSION)) -DPEDALS_VERSION_MINOR=$(word 2,$(PEDALS_VERSION)) -DPEDALS_VERSION_PATCH=$(word 3,$(PEDALS_VERSION))
