
# led animations (led_anims.c, the mk22's led-animations.md R6): the effects, the keyboard's clock and its rpc
SRC += keymaps/christrotter/led_anims.c
# falling asleep and waking, the keyboard's own (its sleep-mode.md)
SRC += keyboards/handwired/arcboard_mk22/keymaps/christrotter/sleep_fade.c

ifeq ($(strip $(RGB_MATRIX_LEDMAPS_ENABLED)), yes)
	SRC += keymaps/christrotter/rgb_ledmaps.c
	OPT_DEFS += -DRGB_MATRIX_LEDMAPS_ENABLED
endif

ifeq ($(strip $(RAW_ENABLE)), yes)
	SRC += keymaps/christrotter/hid_functionality.c
	# _IDENT and _FIRMWARE for qmk-hid-host (ident.c, firmware.c; the mk22's ident.md)
	SRC += keymaps/christrotter/ident.c
	SRC += keymaps/christrotter/firmware.c
endif

# the layers, of every kind (pedal_layers.c, layers-on-pedals.md). what puts them together, tells the other foot and
# checks them is the keyboard's code, built with the pedals' parts; its claude-tools/layers-test tests both
MK22_KEYMAP := keyboards/handwired/arcboard_mk22/keymaps/christrotter
SRC += keymaps/christrotter/pedal_layers.c
SRC += $(MK22_KEYMAP)/layer_store.c
SRC += $(MK22_KEYMAP)/layers_slots.c
SRC += $(MK22_KEYMAP)/layers_split.c
OPT_DEFS += -DLAYER_PARTS=\"pedal_parts.h\"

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
