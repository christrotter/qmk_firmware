# Layer files: one format and one lookup for every layer

**Status:** being built, 2026-12-26, for firmware 6.0.0 (arc-host's `plan.md`, phase 7). Not flashed yet. It replaces `layers.bin`, `layers.json` on the keyboard, `profiles.json`, live edits and the profile push. `layers-overlay.md`, `layers-on-keyboard.md`, `live-layer-edits.md` and `app-profiles.md` describe firmware before 6.0.0.

## What's in the keyboard's memory

One array of layers, `_APP` included, each the same struct (`layer_store.h`). Every lookup (keys, leds, animations, trackball, haptics, labels) reads it and nothing else. At start each layer is filled from the template that's compiled in. After that, whatever sets a layer replaces all of it:

| What | When |
|---|---|
| its file | at start, and when `setup` changes |
| the computer, with `_LAYERS` SET | on a save, at once, before the file is there; and for `_APP` on each app switch |

A layer that's replaced is swapped in once no key is down, so a held key can't come up as another one.

## Cells

A layer's contents are a list of 6-byte cells: layer, kind, index, sub, and a value of two bytes. The kinds are those of `layers.bin` (`layers-overlay.md`), with two differences:

- **Every kind is allowed on every layer,** `_APP` too.
- **The table of animations (kind 10) is the layer's own,** with room for 32. Before, layers shared 32 and an app layer had 8.

What a layer has no cell for is the layer below's. A led's value means the same on every layer and part: `255 255` the layer below's, `254 255` off, `0 0` the base effect, anything else a colour. White is sent as `1 0`.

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

### Before 6.0.0

`layers.json`, `layers.bin` and `profiles.json` are left as they are. The computer makes the new files from them when there's no `setup`. Flashing an older firmware brings back the setup of the day of the change.

## Packets (`_LAYERS`, `0x10`)

| Request | Payload, from byte 6 | Reply, from byte 6 |
|---|---|---|
| `0x01` INFO | | format 2, status, layout id (4), layers, crc of the `setup` in use (4) |
| `0x02` NAME | index | index, count, 1 for `_APP`, 0, name |
| `0x06` KEYCODE | index | index, count, keycode (2), name |
| `0x07` STATE | layer | layer, where it's from (0 template, 1 file, 2 computer), waiting for keys, number of cells (2), crc-32 of its cells (4) |
| `0x08` SET | number, layer, number of cells (2), crc-32 of the cells (4), layout id (4) | result, number |
| `0x09` CELLS | number, index of the first (2), up to 3 cells | none |
| `0x0A` DONE | number | result, number |

- Results: 0 in use, 1 waiting for keys, 2 cells are missing, 3 a cell this firmware hasn't got, 4 refused (lockout or safe start), 5 other firmware.
- Two SETs can be under way at once, told apart by their number, so an app switch doesn't wait for a save.
- SET with no cells on `_APP` turns the app layer off.

## The other half

It only needs what it shows. The half with the cable sends it the cells for leds, animations, labels and colours of each layer that it doesn't have, over `RPC_ID_USER_LAYERS`, a few at a time, and once a second compares both halves' checksums. So a half that restarts, or misses something, is put right without knowing why. It doesn't read its layer files; those are copied so that either half can have the cable, slowly, as nothing waits for them.

## Tests

`claude-tools/layers-test/` builds `layer_store.c` and `layers_split.c` for the Mac and runs them: every kind of cell there and back, damaged files, and the two halves with packets lost. arc-host's tests read the same files from the other side.
