# Layer files: one format and one lookup for every layer

**Status:** built 2026-12-26 for firmware 6.0.0 (arc-host's `plan.md`, phase 7), and checked on two boards with 6.3.0 (the user, 2026-12-26). It replaces `layers.bin`, `layers.json` on the keyboard, `profiles.json`, live edits and the profile push. `layers-overlay.md`, `layers-on-keyboard.md`, `live-layer-edits.md` and `app-profiles.md` describe firmware before 6.0.0.

## What's in the keyboard's memory

One array of layers, `_APP` included, each the same struct (`layer_store.h`). Every lookup (keys, leds, animations, trackball, haptics, labels) reads it and nothing else. At start each layer is filled from the template that's compiled in. After that, whatever sets a layer replaces all of it:

| What | When |
|---|---|
| its file | at start, and when `setup` changes |
| the computer, with `_LAYERS` SET | on a save, at once, before the file is there; and for `_APP` on each app switch |

A layer that's replaced is swapped in once no key is down, so a held key can't come up as another one.

## Cells

A layer's contents are a list of 6-byte cells: layer, kind, index, sub, and a value of two bytes. The kinds are listed in `layer_store.h`. They're those of `layers.bin` (`layers-overlay.md`), with three differences:

- **Every kind is allowed on every layer,** `_APP` too.
- **The table of animations (kind 10) is the layer's own,** with room for 32. Before, layers shared 32 and an app layer had 8.
- **Effect 6 of an animation is only here,** from 6.7.0: the computer's volume as a VU meter, on an encoder that changes it (`volume_leds.c`). It has three colours, from quiet to loud, and no cycle, so some of its fields hold something else: the period's two bytes are the third colour (hue and saturation, never both 0), the depth is the brightness (1-100%), and the flags are what the leds after the volume show: 0-100 is their own colours at that % of the brightness, and from 6.8.0 101-201 is one colour at 0-100%. That colour is the field 6 (hue and saturation, never both 0), which is only there when it's used. Older firmware refuses a file with it. 6.5.x had a cell of kind 17 for it, which is still read and does nothing.

What a layer has no cell for is the layer below's. A led's value means the same on every layer and part: `255 255` the layer below's, `254 255` off, `0 0` the base effect, anything else a colour. White is sent as `1 0`.

An animation that a layer gives a led runs whatever layer the led's colour comes from. Before 6.0.0 that went for app layers only.

## Files

Three kinds, all in the container below. Names are at most 21 characters.

| File | What it has |
|---|---|
| `l-<name>-<crc>` | one layer, of any kind: its cells, then its JSON. `<name>` is the layer's with everything but letters and digits as `-`, 14 characters at most, and `<crc>` the low 16 bits of the crc-32 of its full name, in hex |
| `keycodes` | the keycode section (`custom-keycodes.md`), then the named keycodes and animations as JSON |
| `setup` | the list: the crc-32 of each of the others' names and of its contents. Then JSON: the template, `_APP`'s own label and colour, where WLED is |

The container, big-endian:

| Bytes | |
|---|---|
| 0-3 | `ARCL` |
| 4 | format, 1 |
| 5 | kind: 1 a layer, 2 keycodes, 3 setup |
| 6-7 | size of the binary part |
| 8-11 | the layout id it was made for; 0 in `setup`, which has no numbers of the firmware's |
| 12-15 | crc-32 of the binary part |
| 16- | the binary part, then the JSON up to the end of the file |

The firmware reads only the binary part. The JSON is what the computer edits, so a file is whole by itself and there's nothing to keep in step with it.

### `setup` is what makes a save all or nothing

A save writes the files that changed, and `setup` last. **A file counts only if its crc is the one in `setup`.** If it isn't, the keyboard looks through the earlier versions that it keeps of that file (`name~1` to `name~5`) for the one that is. So a save that's cut off anywhere leaves the old setup, on the keyboard itself and for the next computer, with nothing to put back. For the same reason `setup` is the last file that's copied to the other half.

- **A layer that isn't in `setup`** is as the template has it.
- **`LAYERS_RESET`** writes an empty file `reset`. While it's there, the keyboard's own layers are as the template has them, whatever `setup` says. The computer puts that into `setup` and deletes it, so app layers survive a reset.
- **Files for another layout id** aren't used. The computer makes them again from their JSON.
- **The lockout check** is over all layers together: if no key would be `QK_BOOT` or lead to `_MGMT`, the files are refused.
- **Custom keycodes** are numbers into `keycodes`. The computer lists every one of the keyboard's own layers in `setup`, as the template's keys go by the template's numbers. A save that changes the numbers goes by the files alone, which switch all at once.
- **Safe start** (the second thumb key held while plugging in) runs the template's layers, and refuses SET for any layer.

### Before 6.0.0

`layers.json`, `layers.bin` and `profiles.json` are left as they are. The computer makes the new files from them when there's no `setup`. Flashing an older firmware brings back the setup of the day of the change.

## Packets (`_LAYERS`, `0x10`)

| Request | Payload, from byte 6 | Reply, from byte 6 |
|---|---|---|
| `0x01` INFO | | format 2, status, layout id (4), layers, crc of the `setup` in use (4) |
| `0x02` NAME | index | index, count, 1 for `_APP`, 0, name |
| `0x06` KEYCODE | index | index, count, keycode (2), name |
| `0x07` STATE | layer | layer, where it's from (0 template, 1 file, 2 computer), waiting for keys, crc-32 of its cells (4) |
| `0x08` SET | number, layer, crc-32 of the cells (4), layout id (4) | result, number |
| `0x09` CELLS | number, how many, up to 4 cells | none |
| `0x0A` DONE | number | result, number |

- Results: 0 in use, 1 waiting for keys, 2 cells are missing, 3 a cell this firmware hasn't got, 4 refused (lockout or safe start), 5 other firmware, 6 busy (every slot is waiting for keys).
- **The checksum says whether a layer is whole,** so cells can be sent again in any order. It's over the cells in the order of their bytes, with none that's unset. A layer that sets nothing has 0, which on `_APP` turns the app layer off.
- Three SETs can be under way at once, told apart by their number, so an app switch doesn't wait for a save.
- INFO's status: 0 no `setup`, 1 in use, 2 waiting for keys, 3 other firmware, 4 at least one file is missing or damaged, 5 refused, 6 safe start, 7 since `LAYERS_RESET`.

## The other half

It only needs what it shows. The half with the cable sends it the cells for leds, animations, labels and colours of each layer that it doesn't have, over `RPC_ID_USER_LAYERS`, four at a time (`layers_split.c`), and once a second compares both halves' checksums. So a half that restarts, or misses something, is put right without knowing why. It doesn't read its layer files; those are copied so that either half can have the cable, slowly, as nothing waits for them.

## The pedals

From their 2.0.0 the pedals take the same packets for their part of each layer, with the same code: `layer_store.c`, `layers_slots.c` and `layers_split.c` are built for them too. They have no files and keep their layers themselves (`../arcpedals_mk2/layers-on-pedals.md`).

## Tests

`claude-tools/layers-test/run.sh` builds `layer_store.c`, `layers_slots.c` and `layers_split.c` for the Mac and runs them, with the keyboard's parts and with the pedals': every kind of cell there and back, damaged files, layers from the computer, and the two halves with packets lost. arc-host's tests read the same files from the other side.

## To check on a board

1. Both halves on 6.0.0, with an Arc Host that has phase 7. After it has connected once, keys and leds are as they were before the flash, on both halves, with each layer held in turn.
2. Unplug it and plug it in. The layers are there after about 5 s, without the app running.
3. Change a key and a led in the app and save. Both halves show it within a second, and it's still there after unplugging right after the save says that it's done.
4. Switch between two apps with layers of their own, quickly. Leds on both halves follow, and a key held during the switch does what it did when it was pressed.
5. Plug the cable into the other half. The same layers are there, though the files may take a minute to have been copied first.
6. Hold the second thumb key while plugging in. The template's layers are there, and no app layer comes on.
7. The scan rate in the log stays at 1,000 or more for each second of a save.
