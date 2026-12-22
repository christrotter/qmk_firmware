# settings (qmk's eeprom) on the spi flash: included by rules.mk when STORAGE_EEPROM = yes (keyboard-files.md, phase 7).
# kept out of rules.mk itself because qmk's tools read EEPROM_DRIVER and WEAR_LEVELING_DRIVER from rules.mk's text, ifeq
# or not, which turned this on in every build. qmk's spi_flash wear-leveling driver isn't used: it forces qmk's spi flash
# driver, which has no lock, and the file thread shares the chip, so storage_eeprom.c is a custom backing store instead
EEPROM_DRIVER = wear_leveling
WEAR_LEVELING_DRIVER = custom
SRC += storage_eeprom.c storage_wipe.c # the factory wipe runs from its backing_store_init
OPT_DEFS += -DSTORAGE_EEPROM
