# Layers on the pedals: the keyboard's layers

**Status:** 2.0.0 is built and tested on a computer, not on the pedals yet (2026-12-26, arc-host's `plan.md`, phase 7). How 1.3.0 to 1.8.0 did it, with a block of the keyboard's own layers and a push for the app's, is in this file's git history.

The pedals have no layers of their own. Each of the keyboard's layers, and each app layer, has a part for the pedals: for each pedal a keycode, a led and an animation. The user sets them in Arc Host, on the same page as the keys.

## What's in memory

One array of layers, `_APP` included, each the keyboard's own `layer_t` with the pedals' numbers of parts (`pedal_parts.h`). Every lookup (keycodes, leds, animations, the indicators) reads it and nothing else (`pedal_layers.c`). Each layer is filled from:

| What | When |
|---|---|
| the template that's compiled in (`layers.c`, made by the mk22's `gen-layers.py`) | at start |
| what this foot has kept in its eeprom | at start, after that |
| the computer | when a layer changes, and `_APP` on each app switch |

- **A layer is always replaced whole,** once no pedal on either foot is down. A held pedal can't come back up as another keycode.
- **What a layer leaves unset is the layer below's.** What the bottom layer leaves unset is the template's.
- **A led** is a hue and a sat: `255 255` the layer below's, `254 255` off, `0 0` the rgb matrix effect. White is `1 0`. It's the same on every layer, as on the keyboard.
- **An animation** on a pedal runs whatever layer the colour comes from. First the colour's own layer's, then the highest layer's above it.
- **The indicators** have the top layer's colour, and its own animation if that runs on the fin.
- **`_APP`** is on while it has anything in it. It isn't kept.

## Shared with the keyboard

`layer_store.c` (cells and checksums), `layers_slots.c` (layers as they come in) and `layers_split.c` (the other half) are the mk22's files, built for the pedals too with `LAYER_PARTS` (`rules.mk`). A change there is a change to both firmwares: build both, and run both tests.

## Packets

`_LAYERS` (`0x10`), as in the mk22's [`layer-files.md`](../arcboard_mk22/layer-files.md): INFO, NAME, KEYCODE (the pedals' own three), STATE, SET, CELLS and DONE. The pedals take the kinds of cell that they have parts for. They answer only the computer, and only once it has asked `_IDENT`.

INFO's status: 0 nothing kept yet, 1 the layers are kept, 2 waiting for a pedal, 3 what's kept is for other firmware, 4 it's damaged, 6 safe start. There's no `setup`, so its crc is 0.

**The computer compares each layer's checksum** (STATE) with what the setup in use has for it, when it connects, after a save and every few seconds, and sends the layers that differ. So another keyboard's layers, a foot with older ones or new firmware all come right in the same way.

## What's kept

The cells of every layer but `_APP`, in QMK's user datablock, 2048 bytes. The format is at the top of `pedal_layers.c`. There's room for 338 cells: a pedal takes up to 3 of them on each layer, and each animation of a layer 6. If they don't fit, they're used but not kept, and the computer sends them after each power-up.

It's written a second after the last change, 8 bytes per pass of the main loop, as a flash write holds up everything. A write that's cut off has a wrong checksum, and that foot starts with the template's layers until the other foot or the computer gives it the right ones.

The datablock has its own version word, so its new size clears only that, once. The handedness and the rgb settings stay: **no `EE_CLR`**. Going back to 1.8.0 works the same way.

## The other foot

Either foot can have the cable. The foot with it gives the other one each layer that it doesn't have, keycodes too, and both keep them. Changing a layer or an RPC ID means flashing both feet.

**Safe start:** hold the right pedal of the foot with the cable while plugging in. The pedals then run the template's layers until the next power-up, and take none from the computer. The other foot keeps the template's too, and gets the others back at the next start. The left pedal is still the bootloader's.

## Following the keyboard

- The pedals follow the keyboard's layer state (`_LAYER_STATE`, `0x14`, passed on by the computer), without the automouse's layer.
- A layer key on a pedal (`MO()`, `TG()`, `TO()`, `OSL()`, `LT()`'s hold) changes the keyboard's layer: `_LAYER` `0x10` for a press and `0x11` for a release, with the operation and the layer. `TT()` and `LM()` act on the pedals alone.
- With nothing from the keyboard for 5 s, the pedals go back to `_QWERTY`, and their layer keys act on them alone.
- **Known gap:** a pedal's `MO()` that's held while the pedals or the computer go away leaves the keyboard's layer on until it's pressed again.

## Tests

`claude-tools/layers-test/run.sh` runs `pedal_layers.c` on a computer as two feet, with the link, the eeprom and the computer made up: layers sent, shared and kept, the cable on either foot, power that goes at every piece of a write, app layers, safe start. The mk22's `claude-tools/layers-test/run.sh` tests the shared files with both boards' parts.

## To check on the pedals

1. Both feet on 2.0.0, with an Arc Host that has phase 7. After it has connected once, each pedal does what it did before, on `_QWERTY` and with a ball held, and the colours are as they were on both feet.
2. Change a pedal's key and led in the app and save. The led changes within a second, on either foot.
3. Unplug the pedals and plug them in on the other foot. The change is there on both.
4. Switch to an app whose layer has something for a pedal. The pedal and the indicators change, and go back with the app.
5. Hold a pedal during the switch. It does what it did when it was pressed, and nothing sticks.
6. Hold the right pedal of the foot with the cable while plugging in: the template's pedals. Plug in again without: yours.
