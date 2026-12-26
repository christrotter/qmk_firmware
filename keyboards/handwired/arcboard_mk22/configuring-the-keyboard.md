# Configuring the keyboard: the template and your layers

How the arcboard's keys, encoders and lights are configured, where that lives, and what to do when something goes wrong. It's for firmware 6.0.0 and later with Arc Host. (Before 6.0.0: this file's git history, at firmware 5.50.)

## In short

- **The keyboard has your setup.** Every layer, your own keycodes, app layers and settings are on it, so it works the same on every computer with Arc Host.
- **You change it in Arc Host,** and Save puts it on the keyboard within a second or so, without flashing.
- **The template is what the firmware was built with.** It's compiled in, and nothing you do in the app removes it. The keyboard uses it for whatever isn't there or can't be read.
- **An app layer is a layer like any other.** It has the same fields, and is on while its app or site is in front. Arc Host sends it at each switch.
- **The foot pedals share the keyboard's layers.** They're set on the same page.
- **You can't lock yourself out:** see "Layers that lock you out" and the bootloader below.

## What decides a keypress

The keyboard looks at the layers that are on from the top down, as QMK does. The first one that has something for the key counts. Leds, animations, haptics and the trackballs go the same way. `_APP` is the layer that the app in front fills, and it's empty when that app has none.

Where a whole layer comes from: what the computer sent last, else the file on the keyboard, else the template.

## Where everything lives

| What | Where | Survives |
|---|---|---|
| The template | the firmware, built from `board-templates/` | everything except flashing firmware with another one |
| Your layers and app layers | a file for each on the keyboard's flash chip, on both halves (`layer-files.md`) | unplugging, power cuts, flashing |
| Your keycodes, animations, WLED's address | the files `keycodes` and `setup`, beside them | the same |
| Earlier versions | the last 5 of each file, on the keyboard. Arc Host also keeps backups on each computer | |
| The pedals' part of each layer | with the keyboard's layers. Each foot keeps its own copy | unplugging. The computer sends it again when it differs |
| Settings (brightness, haptics, hold time, palette, ...) | the settings store on the flash chip | flashing. Cleared by `EE_CLR` or bootmagic |

## Everyday tasks

- **Change a key, a led or a pedal:** Arc Host's Keyboard page. It's on the keyboard once you save. A key that's down keeps doing what it did when it was pressed.
- **Put something back as the template has it:** Reset, on a key, a layer or a keycode. For all of the keyboard's own layers at once, press `LAYERS_RESET` on `_MGMT` (the left half's top row, third key, next to `QK_BOOT`). App layers stay.
- **Get an earlier setup back:** a backup in Arc Host.
- **Move to another computer:** install Arc Host there and plug the keyboard in.
- **Update the firmware:** "Firmware" on Arc Host's Devices page, or double-tap the reset button and copy the `.uf2` file. Your setup stays.

## When something goes wrong

### A save is cut off, or a file is damaged

The old setup stays. A file only counts if the last file of the save, `setup`, has its checksum, and otherwise the keyboard looks for the version that it does have. If there's none, that layer is as the template has it, and Arc Host says so.

### Firmware that numbers things differently

Each file says which firmware it was made for, and the keyboard doesn't use one that was made for another. It runs the template's layers until Arc Host has made the files again, from the names that are in them. A setting that has nowhere to go any more is shown in the app.

### Layers that lock you out

`_MGMT` has the ways back in: `QK_BOOT`, `EE_CLR`, `LAYERS_RESET` and the config screen.

1. **Arc Host refuses a save** that leaves no `QK_BOOT` or no way to `_MGMT`.
2. **So does the keyboard,** whatever sent it.
3. **Safe start:** hold the USB half's second thumb key (the one after Backspace on the left half, after Space on the right, going round the trackball) while plugging in. The keyboard runs the template's layers until it's next plugged in, and takes no others, so you can fix yours in the app. It isn't the bootmagic key, which does something else (below).

For the pedals, hold the right pedal of the foot with the cable while plugging it in.

### The keyboard won't respond, or you need the bootloader

These work whatever your layers are, because they don't go through the keymap:

| How | What it does |
|---|---|
| `QK_BOOT`, on `_MGMT` | enters the bootloader, ready to flash |
| Bootmagic: hold the USB half's first thumb key (Backspace on the left half, Space on the right) while plugging in | **clears the keyboard's settings** (brightness, haptics, palette, ...) and enters the bootloader. It doesn't clear your layers |
| Double-tap the reset button (onboard or remote) | enters the bootloader (tinyuf2) |
| The reset button once | restarts the keyboard |

From the bootloader, "Firmware" on Arc Host's Devices page (or copying the `.uf2` file to the drive that appears) puts firmware on. Neither the settings nor your layers are needed to get there.

### Something is wrong with a half

The screens say so in a band: the halves have different firmware, or both their left/right switches say the same side. `DIAG` on the config screen has the self-test and the input test, and Arc Host's log has what the chips say.

### Arc Host isn't running

Your layers are on the keyboard and don't need it. They start about 5 seconds after plugging in, once the flash chip is ready, and until then the keys are the template's. App layers do need it: the last one stays on until the keyboard is unplugged or another comes.

### The flash chip fails

The keyboard then runs the template's layers with the settings that are compiled in. The config screen (`UI_CONFIG` on `_MGMT`) shows the chip's health. Arc Host's backups have your setup.
