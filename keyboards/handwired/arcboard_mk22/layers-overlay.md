# The layers overlay

**Only for firmware before 6.0.0** (2026-12-26). From there on every layer is kept, sent and looked up as [`layer-files.md`](layer-files.md) says.

**Replaced, from firmware 5.18.0, by the layer file** ([`layers-on-keyboard.md`](layers-on-keyboard.md)): the keyboard's own `layers.json`, the whole layer set, is the source instead of the repo's file plus this overlay, and the host moved each overlay into it (2026-12-15). What this design still provides, unchanged: `layers.bin` and its loader (`layers_overlay.c`, now also read in format 2, built from every cell and tied to the `layers.json` it came from), `_LAYERS` (`0x10`), the layout id, the lockout check and safe start. What it no longer does with such firmware: `layers-overlay.json` (gone from both sides; a snapshot kept), building only the changed cells, and the limits below that came from the factory layers living in the repo. With firmware older than 5.18.0 the host and the app keep the overlay as described here.

Change any layer's keys, key and dpad leds, encoders and encoder leds from the menu-bar app without flashing. The compiled layers (`keymaps/christrotter/layers.json`, built into `layers.c`) stay the factory defaults. The user's changes are a separate overlay on the keyboard's SPI flash, read over them. If the overlay is missing, damaged, built for other firmware or would lock the keyboard out, the keyboard runs the factory layers as they are. The user's guide to the whole scheme is [`configuring-the-keyboard.md`](configuring-the-keyboard.md).

Built 2026-12-12: firmware 5.11.0 (`keymaps/christrotter/layers_overlay.c`), qmk-hid-host (`src/layers.rs`, the sync worker, and the menu-bar app's Keyboard tab). Checked on the keyboard by the user 2026-12-12: a change saved and used, Reset Layer, and safe start. Not yet seen: the lockout refusal, a file built for other firmware, a damaged file. The user plans to try these negative cases once a second keyboard is built, rather than on the daily driver (2026-12-12).

## Pieces

```
menu-bar app ──Save Layers──▶ layers-overlay.json ◀──sync──▶ /host/layers-overlay.json   (the source: names, travels with the keyboard)
                                     │
                         host builds it with the numbers
                         the keyboard reports (_LAYERS)
                                     ▼
                              /host/layers.bin  ──replicated──▶ other half's /host/layers.bin
                                     │
              both halves load it over the compiled layers (leds); the master also uses its keycodes
```

- **`layers-overlay.json`** (next to `profiles.json`) is the source. It is written by the app and synced to and from the keyboard like `profiles.json`, merged per cell. It names layers and keycodes, so it means the same thing on any firmware.
- **`layers.bin`** is what the keyboard reads. The host builds it from the source with the numbers this keyboard reports: layer numbers, custom keycodes and the layout id. It is never synced or merged, only rebuilt.

## `layers-overlay.json`

```json
{
  "version": 1,
  "defines": { "KC_SPCLEFT": "LCTL(KC_LEFT)" },
  "cells": {
    "_NAV.keys.0.1": "KC_SPCLEFT",
    "_NAV.leds.0.1": [0, 255, "RED"],
    "_NAV.dpad.1.3": "___o___",
    "_MOUSE.encoders.5.1": "KC_VOLU",
    "_NAV.encoderLeds.2.0": [85, 255, "GREEN"]
  }
}
```

- A cell is `layer.part.row.column`, using `layers.json`'s rows:
  - `keys`: rows of 12, 12, 12, 12, 10, 6, 10, in `LAYOUT`'s order.
  - `leds`: rows of 12, 12, 12, 12, 10, in `LEDMAP`'s order.
  - `dpad`: the half (0 left), then the led, counter-clockwise from 12 o'clock.
  - `encoders`: the encoder (`ENCODER_CCW_CW`'s order), then the direction (0 counter-clockwise, 1 clockwise).
  - `encoderLeds` (firmware 5.17.0): the encoder, then which colour: 0 its own, 1 while turning counter-clockwise, 2 clockwise (`encoder_leds.h`'s `ENCODER_LED_*`, `layers.json`'s optional `encoderLeds`).
- Key and encoder cells hold a keycode as `layers.json` writes one. Layer names (`MO(_NAV)`), QMK names and functions, the keymap's custom keycodes, and the keymap's `#define`s listed in `defines` are all allowed.
- A led (a key, dpad or encoder led) is one of:
  - `[h, s]`, or `[h, s, "NAME"]`, where the name is for the editor;
  - `"___t___"` (transparent), `"___o___"` (off) or `"___b___"` (the base effect).

  The app resolves colour names to numbers when it saves, because the host can't read the firmware's headers.
- Only cells that differ from the factory layer are kept. Saving a layer replaces all its cells, and a cell set back to its factory value is dropped.
- `defines` holds the keymap's own names that the cells use, as the app read them from the repo when it saved.

## `layers.bin`

Big-endian:

| Bytes | Field |
|---|---|
| 0-3 | `ALAY` |
| 4 | format, 1 |
| 5 | layer count the file was built for |
| 6-7 | entry count |
| 8-11 | the keyboard's layout id |
| 12-15 | crc-32 (zlib's) of the entries |
| 16- | entries, 6 bytes each |

**Format 2** (5.18.0, [`layers-on-keyboard.md`](layers-on-keyboard.md)): byte 4 is 2, and bytes 16-19 are the crc-32 of the `/host/layers.json` the file was built from; the entries start at 20. The keyboard uses it only while its `layers.json` still has that crc (as META reports it), and reports it as stale (7) otherwise, so a `layers.bin` can't outlive the layers it came from. The layout id still hashes format 1, so a format 2 file doesn't change it. Format 1 files apply as before.

**Format 3** (5.22.0, [`live-layer-edits.md`](live-layer-edits.md) phase 3): byte 4 is 3, bytes 16-19 as format 2, bytes 20-23 the crc-32 of the factory `layers.json` the keyboard's compiled layers are built from (`layers-factory.json`, which the keyboard writes from its image; `layers_seed_factory_crc`), and the entries, from 24, are only the cells that differ from that file. A file whose factory crc isn't this image's is other firmware (3). Format 2 has every cell (~6.3 KB) so that it doesn't depend on the compiled layers; format 3 does, and is checked against them, so a save's file is a few hundred bytes and its copy to the other half that much shorter. The host sends it to a keyboard whose `_IDENT` layers byte is 6.

**Format 4** (5.27.0, [`custom-keycodes.md`](custom-keycodes.md) phase 2): byte 4 is 4, bytes 16-23 as format 3, bytes 24-25 the size of the keycode section and 26-27 zero; the entries start at 28, as format 3's (the cells that differ from the factory file), and the keycode section follows them. The crc at 12-15 covers the entries and the section. For a keyboard whose `_IDENT` layers byte is 7. The section (`keycode_section.c`; the compiled `factory_keycodes` in `layers.c` is the same format) is the behaviours, numbered from `CUSTOM_BASE` in name order, and the hold mode overrides, big-endian:

| Bytes | Field |
|---|---|
| 0 | the section's format, 1 |
| 1 | behaviours: the numbering, `CUSTOM_BASE` + 0 to this - 1 (at most `CUSTOM_KEYCODES_MAX_BEHAVIOURS`, 64) |
| 2 | entries given here, by index; any other index below byte 1 is the factory's, which must have it |
| 3 | hold mode overrides (at most 16) |
| 4- | the entries, 14 bytes each, indexes ascending: index, kind (1 tap / hold, 2 text or macro), hold mode (0 the keyboard's, 1 Vial, 2 QMK permissive; 0 for a macro), 0, then a tap / hold's tap, hold, double tap and tap-then-hold keycodes (0 for none) and its term in ms (0 the keyboard's), or a macro's offset in the pool and its size and six zeros |
| then | the overrides, 4 bytes each: a mod-tap's or layer-tap's keycode, its hold mode (1 or 2), 0 |
| then | the pool's size (2 bytes, at most 4 KB), then the pool: each macro's steps, each a tag and its data: 1 text (printable ASCII, tab and newline, NUL-terminated), 2 tap, 3 down, 4 up (a keycode each), 5 wait (ms, at most 10,000). A text keycode is a macro of one text step |

The whole section is checked before the file is taken: a damaged one makes the file damaged. When a file's section is in use its overrides are all of them (the factory's don't add to them), and the behaviours it doesn't give are the factory's. The limits are in the layout id.

Each entry is `[layer, kind, index, direction, a, b]`:

| Kind | Index | a, b |
|---|---|---|
| 1 key | `LAYOUT` position, 0-73 | keycode |
| 2 key led | `LEDMAP` position, 0-57 | h, s |
| 3 dpad led | `DPADMAP` position, 0-7 | h, s |
| 4 encoder | encoder, 0-5; direction 0 ccw, 1 cw | keycode |
| 5 encoder led (5.17.0) | encoder, 0-5; 0 its own, 1 ccw, 2 cw | h, s |
| 6 layer colour (5.20.0) | 0; 0 | h, s |
| 7 layer label (5.20.0) | n, 0-3; 0 | characters 2n and 2n + 1 (printable ASCII, 0 past the end) |
| 8 wing panel led (5.28.0) | half * 2 + part (0 the logo, 1 its surround), 0-3; 0 | h, s |
| 9 led animation (5.30.0) | a key led as kind 2 with 0, a dpad led as kind 3 with 1, an encoder (0-5) with 2 (5.33.0) | its table entry (0-31, 255 none), 0 |
| 10 animation field (5.30.0, layer 0) | the table entry, 0-31; the field: 0 effect, 1 period, 2 depth, 3 colour, 4 colour2, 5 flags (1 stagger, 2 colour, 4 colour2) | the value (big-endian), or h, s for a colour |
| 11 layer animation (5.31.0) | 0, 0 | its table entry (0-31, 255 none), its targets (1 the leds that fall through it, 2 its fin, 4 WLED's layer segment) |
| 12 encoder turn (5.33.0) | encoder, 0-5; 0 | 0, its style (0 none, 1 sides, 2 meter) |
| 13 trackball (5.36.0) | 0 the right ball, 1 the left, 2 the automouse; the field: a ball's 0 mode, 1 CPI, 2 divisor, 3 invert X, 4 invert Y, 5 swap, 6 CPI while it scrolls (6.15.0); the automouse's 0 on, 1 timeout | the value (big-endian; `pointing_layers.h`), 65535 none |
| 14 layer haptic (5.38.0) | 0 ring, 1 upper, 2 lower, 3 keys (`enum haptic_device`), 4 when; 0 | the value: an effect (0 off) or a when (0 press, 1 both, 2 release), 65535 none |
| 15 key haptic (5.38.0) | the key's place in `LAYOUT`, 0-73; 0 effect, 1 when | as 14 |
| 16 encoder haptic (5.38.0) | encoder, 0-5; direction, 0 ccw | an effect, 65535 none |

Kind 5 didn't change the format or the layout id, so a file built for 5.16.0 still applies. An older keyboard takes a file with a kind 5 entry as damaged, so the host sends kind 5 only to a keyboard whose `_IDENT` layers byte is 2 or more, and lists the cells it left out otherwise.

Kinds 6 and 7 are a layer's own fields, `layers.json`'s `colour` and `label` (5.20.0), and may be on `_APP` too, unlike the others. The host sends all four of a label's entries, so a shorter label leaves nothing of a longer one, and only to a keyboard whose `_IDENT` layers byte is 4, with one line in `layers-status.json`'s errors otherwise. `layer_colour()` (the layer fin, `send_wled_layer`) and `ui.c`'s layer cell take them over the compiled `layer_colours[]` and `layer_labels[]`, an app profile's own colour and label still first on `_APP`; a new file redraws the cell and resends `_WLED`.

Kinds 9 and 10 are the led animations (5.30.0, `led-animations.md`): `layers.json`'s presets (`animations`) and each layer's `ledAnims` and `dpadAnims`, resolved by the host into a table of up to 32 entries (kind 10) and each animated led's entry (kind 9). A file with any kind 10 replaces the compiled table and every compiled animation, so the host sends them all whenever this Mac's animations differ from the factory file's, and none when they're the same; only to a keyboard whose `_IDENT` layers byte is 9, with one line in errors otherwise. They go as live edits like other cells, but taking one away waits for the file. Kind 11 (5.31.0, R2) is a layer's own animation (`layers.json`'s layer `animation`), an entry in the same table, sent with the rest, only to a keyboard whose layers byte is 10. The encoders' (5.33.0, R4): `encoderAnims` as kind 9 with 2, and
`encoderTurns` as kind 12, only to a keyboard whose layers byte is 11.

Kind 13 is a layer's `trackball` (5.36.0, `trackball-and-haptics.md`, T1), its fields over the compiled `layer_trackballs[]` one by one. The host sends all 14 of a layer's whenever its `trackball` is in the file, 65535 for a field it leaves out, so a field taken out doesn't leave the compiled one showing; only to a keyboard whose `_IDENT` layers byte is 12, with one line in errors otherwise. `pointing.c` works the settings out again on a layer change and on a new file or live edit.

Kinds 14-16 are a layer's `haptic`, its `haptics` cells and its `encoderHaptics` (5.38.0, `trackball-and-haptics.md`, T2), each over its compiled one (`haptic_layers.h`); 65535 puts a cell back to none over a compiled one. Only to a keyboard whose `_IDENT` layers byte is 13, with one line in errors otherwise. `haptics.c` reads them per press.

Kind 8 is `layers.json`'s `panelLeds` (5.28.0), the wing's led panel per layer, which `rgb_ledmaps.c`'s `panel_colour` reads over the compiled `panelmaps[]`, down the layer stack like a key led. The host sends it only to a keyboard whose `_IDENT` layers byte is 8, with one line in `layers-status.json`'s errors otherwise.

Entries are sorted. A cell the host can't resolve is left out, and `layers-status.json` lists it with the reason, so one bad cell doesn't sink the rest.

The **layout id** is an FNV-1a hash computed at boot over everything the file's numbers depend on:
- the format;
- the matrix, encoder and led counts;
- the layer names in enum order;
- `SAFE_RANGE` and the custom keycode names;
- a handful of QMK keycode range bases.

It changes when the numbering changes, not on every build. A reflash that leaves the numbering alone keeps the overlay working without the host.

## Raw HID: `_LAYERS` (`0x10`)

Host to keyboard: `[source 2][0x10][sub][id 2][arg]`. The keyboard echoes the type, sub and id.

| Sub | Request | Reply |
|---|---|---|
| `0x01` info | none | `[6]` format, `[7]` status, `[8-11]` layout id, `[12]` layer count, `[13-14]` cells in use; from 5.21.0 `[15]` live edit batches held, `[16]` the newest's number, `[17-20]` the crc-32 of the `layers.json` the file in use was built from (0: none, or format 1) |
| `0x02` name | `[6]` layer index | `[6]` index, `[7]` layer count, `[8]` 1 if the host fills it (`_APP`), `[10-31]` name, NUL-padded |
| `0x03`-`0x05` | live edits (5.21.0): begin, cells, commit | see [`live-layer-edits.md`](live-layer-edits.md) |

The status values (`layers_overlay_status_t`) are:

| Value | Name | Meaning |
|---|---|---|
| 0 | none | no file |
| 1 | applied | in use |
| 2 | pending | waiting for every key to be up |
| 3 | other firmware | built for different numbering |
| 4 | damaged | unreadable, wrong size or checksum, or a cell this firmware hasn't got |
| 5 | refused | it would leave no key that is `QK_BOOT` or reaches `_MGMT` |
| 6 | safe start | ignored for this power-up |
| 7 | stale | format 2, built from a `layers.json` that isn't the keyboard's any more (5.18.0) |

The host's relay doesn't forward these replies.

## Keyboard

- **Loading:** `storage_files.c` calls the weak `storage_file_changed_user(fs, name)` on the file thread at these points:
  - after each mount, with `NULL`;
  - after each commit or delete of a host file. This includes the other half's copy arriving over `storage_replicate.c`.

  `layers_overlay.c` then reads `layers.bin` into `pending`, under a mutex, and checks it. Every cell has to be one this firmware has, otherwise the whole file is `damaged`.
- **Lockout check:** the file is refused if it would leave no key on any layer but `_APP` that is `QK_BOOT` or reaches `_MGMT` through any layer key. It is accepted anyway if the compiled layers have no such key either.
- **Swapping in:** the main loop copies `pending` into `live`. On the master this waits until no key is down, so a held key can't come back up as a different keycode. Until then the old overlay stays in use.
- **Lookups:**
  - keycodes: `app_profile.c`'s `keymap_key_to_keycode` asks `layers_overlay_keycode` for every layer but `_APP`, before the compiled keymap;
  - leds: `layer_stack_color` asks `layers_overlay_colour` before the compiled `ledmaps[]` / `dpadmaps[]`;
  - encoder leds: `encoder_leds.c` walks the layer stack the same way, asking `layers_overlay_encoder_colour` before the compiled `encoder_ledmaps[]`, `config.h`'s colour below the bottom layer or at a `___b___`.

  Both are dense arrays with a bit per cell, so a lookup is a bit test.
- **Both halves:** each reads its own copy of the file, because the slave draws its own leds. Only the master uses the keycodes.
- **Safe start:** hold the second thumb key on the half with USB while plugging in (`LAYERS_OVERLAY_SAFE_*`, beside bootmagic's first thumb key). The master then ignores the file until the next power-up. The matrix still holds bootmagic's scan when `keyboard_post_init` runs. The slave doesn't know about safe start, so its leds still show the file's colours.
- **Boot timing:** the file system mounts about 5 s after power-up (`STORAGE_TEST_DELAY_MS`), so the first seconds after plugging in run the factory layers.
- **RAM:** 7.3 KB, for `live` and `pending`; from 5.27.0 another 2 x 5 KB for their keycode sections.
- **Keycode section** (format 4): the master's `custom_keycodes.c` asks `layers_overlay_keycodes` for the section of the file in use and falls back to the compiled `factory_keycodes` without one. A swap stops a macro that's playing.

## Host

- **Syncing:** the sync worker (`src/sync/mod.rs`) syncs `layers-overlay.json` like the other files. `merge.rs`'s `merge_overlay` merges it per cell and per define. A conflict is named by its cell (`_NAV.keys.3.4`), or `define NAME`.
- **After each sync pass, `layers_task`:**
  - On connect it asks for `_LAYERS` info and the layer names, and the custom keycodes (as the profile pusher does).
  - When `layers-overlay.json` changes, or after a connect, it builds `layers.bin` (`layers::compile`). If the keyboard's checksum differs, it writes the file. If `layers-overlay.json` is gone, it deletes `layers.bin`.
  - Every 5 s it asks for info and writes `layers-status.json`, but only when it changed. The file holds `keyboard` (a status name, `unsupported` or `offline`), `applied`, `built`, `errors` and `source_mtime` (the source's mtime, so the app can tell a save the host hasn't seen yet).
  - A changed layout id means the keyboard was reflashed while connected. It asks again and rebuilds.

## Menu-bar app

- The Keyboard tab shows each base layer as the factory layer from the repo's `layers.json`, with the overlay over it. Cells the overlay changes get a dot.
- The popover has **Use Factory** for a changed keycode or led. **Reset Layer** puts the whole layer back as an unsaved change.
- **Save Layers** (⌘S) writes `layers-overlay.json`. It refuses once, as before, if no key would be `QK_BOOT` or reach `_MGMT`. The keyboard refuses such a file too.
- The bar shows `layers-status.json`, for example:
  - "On the keyboard: 3 changes from the factory layout."
  - "Waiting for the host…"
  - "refused", "safe start", "older firmware", and cells left out.

## Limits and open items

- The app takes the factory layers from the repo, not from the keyboard. If the repo's `layers.json` is edited and not flashed, Save drops cells that equal the repo's new values but not the flashed ones, until the next flash. A later step could have the keyboard report its compiled cells.
- Editing needs the firmware repo, for the factory layers and the colour and define names. On a Mac without the repo the overlay still syncs and is built and used, but it can't be edited there.
- Making the current layers the new factory defaults (writing them into `layers.json`) was dropped from the app here. It needs a flash to be safe, so it belongs with Build & Flash, which can write `layers.json`, build, flash, and then clear the overlay.
- During safe start, the slave half's leds still show the overlay's colours.
- Older versions of `layers.bin` are kept on the flash as `layers.bin~1`-`~5`, but nothing falls back to them yet.
