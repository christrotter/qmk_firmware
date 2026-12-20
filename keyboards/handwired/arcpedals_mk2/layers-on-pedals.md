# Layers on the pedals: the keyboard's layers, edited from the host

**Status:** phase 1 built 2026-12-17 (pedals 1.3.0, mk22 5.18.2, qmk-hid-host), flashed and checked on both feet 2026-12-17 (holding a ball lights `_MGMT`, letting go returns, an app profile's pedal slots still apply). Phase 2 built 2026-12-17 (pedals 1.4.0, mk22 5.19.0, qmk-hid-host); the mk22 flashed to 5.19.0 the same day (the link flash took three tries, mk22 #42), the pedals with 1.5.0 the same day and checked (holding `MO(_NAV)` changes the pedals' indicators, the automouse doesn't). Phase 3 built 2026-12-17 (pedals 1.5.0), flashed on both feet and checked with `claude-tools/pedal-layers.swift` (the test block applied on both feet, each pedal typed its letter, a held ball reached `_MGMT`'s cell; `reset` back to the compiled layers). Phase 4 built and checked 2026-12-17 (qmk-hid-host). Phase 5 built and checked by the user 2026-12-17 (a pedal edited on a base layer, saved, sent and used). Phase 6 (docs) done 2026-12-17. Every phase is done. Not yet seen: the pedals going back to their own layer state 5 s after the keyboard goes. This is phase 2b of qmk-hid-host's `ui-change-proposal.md` (the board overhaul), and the pedals' part of the mk22's [`layers-on-keyboard.md`](../arcboard_mk22/layers-on-keyboard.md). It spans this firmware, the mk22's and `~/git/qmk-hid-host` (the host and the menu-bar app). Every question is answered (2026-12-17).

## Why

The menu-bar app edits the mk22's base layers without a flash (`layers-on-keyboard.md`). The pedals' layers are still C in `keymap.c` and `ledmaps[]`, so changing a pedal means editing C, building and flashing both feet. The board overhaul gave the pedals a panel of their own under the keyboard; on a base layer it shows `_SCROLL` read only, with a note that editing waits for this.

## Goals (the user's, 2026-12-16 and 2026-12-17)

1. **Base layers cover the pedals.** The app's base layer view edits the pedals' keys and leds on every layer, as it does the keyboard's.
2. **The pedals' layers are the keyboard's** (2026-12-17). The pedals stop having layers of their own (`_SCROLL`, `_MOUSE`, `_MGMT`). Each of the keyboard's layers (`_QWERTY`, `_NAV`, `_MOUSE`, ...) has pedal cells too, the same way one app profile carries the keyboard's slots and the pedals' (`PEDAL_*`). The pedals follow the keyboard's layers.
3. **JSON, not `keymap.c`.** The pedal cells are in the keyboard's `layers.json`, the one layer file, generated into C at build time. No one edits `keymap.c` to change a pedal.
4. **The pedals' own way.** The pedals get their compiled layers from the host over their own raw HID, not through the mk22's files (decided 2026-12-17: option a).
5. **QMK stays the base.** The layers go through QMK's own lookups (`keymap_key_to_keycode`, the led maps), with compiled layers as the fallback, as on the mk22.
6. **Home base:** a pedal change saved at home base goes into the repo's `layers.json`, under the same switch as the keyboard's (2026-12-17). Since the pedal cells are in that file, this comes for free.

## What's different from the mk22

| The mk22 | The pedals |
|---|---|
| 16 MB SPI flash with a file system (`/host/`), files synced with the host (`_FILES`) | No file system. An RP2040's wear-levelled EEPROM in flash, 4 KB logical (QMK's `WEAR_LEVELING_LOGICAL_SIZE` default), of which QMK uses a few dozen bytes |
| Knows its own layer state | Has to be told the keyboard's: it changes on the keyboard, and only the host is between them |
| Halves replicate host files over the split link | Only the master has raw HID; the slave gets everything over split RPCs (32-byte buffers) |
| The lockout check (`QK_BOOT` or `_MGMT` reachable) | Each foot's boot button always reaches the bootloader (double-press), so there's no lockout to guard |
| Its own custom keycodes reported to the host (`_PROFILE` `0x06`) | Six custom keycodes (`KC_CYCLE_LAYERS`, `KC_PD_LAYER`, `KC_TEST`, `KC_KB_DRAGSCROLL`, `KC_KB_ONESHOT_GUI`, `KC_KB_RECT`), not reported: `_IDENT` byte 1 is 0 |

## Design

### The cells: pedal parts in the keyboard's `layers.json`

Each layer in the mk22's `keymaps/christrotter/layers.json` gains two optional parts (built: two parts, not one `pedals` object, so a cell is still `layer.part.row.column`, which the host's merge, sync and the app all go by):

```json
"pedalKeys": [["MS_BTN1", "MS_WHLD", "MO(_MGMT)", "MS_WHLR"], ["MS_WHLL", "MS_WHLU", "MO(_MGMT)", "MS_BTN3"]],
"pedalLeds": [["ORANGE", "RED", "CYAN", "PINK"], ["PINK", "GREEN", "{5, 5, 255}", "SPRING"]]
```

- `pedalKeys`: one row per foot, left then right, each left, toe, ball, right (the pedals' `LAYOUT` order, as `PEDAL_*` slots number them).
- `pedalLeds`: the same, one per pedal; a colour name, `{h, s, 255}`, or `___t___` (transparent: the layer below's), `___o___` (off) as the keyboard's.
- **No indicator cells.** The four indicator posts on each foot show the layer's own colour, `LAYER_<name>_COLOUR`, the same colour as the keyboard's front fin (2026-12-17: one colour per layer). The layer colour comes with the layer, so the indicators need nothing in the file.
- A layer without `pedals`, and every pedal key set to `_______`, falls through to the layer below, as the keyboard's keys do. Only the bottom layer (`_QWERTY`) has to have every cell.
- `_APP` stays the host's: the profile's `PEDAL_*` slots fill it, as now.

The pedals' keycodes are plain QMK ones and the pedals' own six, never the mk22's custom keycodes, whose numbers mean something else on the pedals. The app's keycode search offers them that way, as the profile editor already does for pedal slots.

Because the cells are in the keyboard's `layers.json`, everything the layer file already does applies to them unchanged: it travels with the keyboard, is merged per cell (`merge_layers`), held at home base, and Save Layers writes it. What changes: `gen-layers.py --format`, `src/layer_file.rs`'s `format` and the app's `LayerFile.swift` (the three writers, checked byte for byte against the repo's file) learn the part, and the cells are `layer.pedalKeys.<foot>.<pedal>` and `layer.pedalLeds.<foot>.<pedal>`. Unlike `encoderLeds`, a layer without them has no pedal cells listed (not filled in as transparent), so a merge doesn't add empty parts to every layer. The mk22's firmware ignores the part (its `layers.bin` never has pedal cells).

### The layer block (on the pedals)

The host compiles the pedal cells of every layer into a block and sends it to the pedals, which keep it in EEPROM (QMK's user datablock). Big-endian:

| Bytes | Field |
|---|---|
| 0-1 | `PL`, the magic |
| 2 | format, 1; 2 from 1.6.0 (animations, below) |
| 3 | layer count (the keyboard's, `_APP` included, so a layer's index is the keyboard's layer number) |
| 4-7 | the keyboard's layout id (as its `_LAYERS` info reports it), so a block built for other keyboard numbering isn't used |
| 8-11 | the pedals' layout id: an FNV-1a hash of the pedals' numbering (the format, their matrix and led counts, `SAFE_RANGE` and their custom keycode names, a few QMK keycode range bases) |
| 12-15 | crc-32 (zlib's) of the cells |
| 16- | per layer: a flag byte (1 = the layer has pedal cells), then if set 8 keycodes (2 bytes each, `KC_TRNS` for transparent) and 8 leds (`h`, `s`; `255, 255` transparent, `255, 0` off, the mk22's values) |

Seven keyboard layers at most 16 + 7 × 33 = 247 bytes, so `EECONFIG_USER_DATA_SIZE` of 256, written through QMK's `eeconfig_update_user_datablock`.

**Format 2** (1.6.0, the mk22's `led-animations.md` R6): byte 16 is the block's animation table, a count (8 at most) then each entry's 9 bytes (effect, depth, period (2), h, s, h2, s2, flags, as the mk22's `led_anim_t`); the layers follow it. A layer's flag has 2 when it has animations, which come after its cells (or straight after the flag when it has none): each pedal led's table entry (8, 255 none; `pedalAnims` in `layers.json`) and the layer's own animation's entry and targets (1 the leds that fall through it, 2 the indicators). Seven layers at most 16 + 73 + 7 × 43 = 390 bytes, so the datablock is 512 from 1.6.0 (the size change clears the old block once, and the host sends it again). The host builds format 2 for pedals whose info says 2, format 1 otherwise.

- **The datablock and the EEPROM:** turning on a 256-byte user datablock doesn't touch what QMK keeps (checked in QMK's `eeconfig.c` / `nvm_eeconfig.c`, 2026-12-17). The datablock has its own version word (`EECONFIG_USER_DATA_VERSION`, the size by default), and `eeconfig_prepare_datablocks` zeroes just the datablock when that doesn't match. So the first boot starts with no block, and handedness and the RGB mode are kept. A later size change wipes the block the same way, and the host sends it again.
- **`EE_CLR`** wipes the block with the rest of the EEPROM; the host sends it again on the next connect.

### Following the keyboard's layers

The pedals need the keyboard's whole layer state, not just its top layer, so a transparent pedal cell finds the layer below as the keyboard would.

- **The keyboard** sends a new `_LAYER_STATE` packet (`0x14`, keyboard to host: `[id 2][0x14][0][state, 4 bytes][default layer]`) from `layer_state_set_user` on every change, and every few seconds while the host is there. Today's `_WLED` carries only the highest layer, so it doesn't do.
- **The automouse is the keyboard's alone** (2026-12-17): `_LAYER_STATE` leaves out the automouse layer (`get_auto_mouse_layer()`, the keyboard's `_MOUSE`), as `_WLED` does, so the pedals never change when the trackball moves. The keyboard's `_MOUSE` therefore has no pedal part: the app shows the pedal panel there read only, saying the pedals don't follow that layer. This is the one mk22 firmware change (a minor release); `_IDENT` gets a keyboard feature byte for it (built: byte 15, the layer state, 5.19.0).
- **The host** forwards it to the pedals as it is (the relay does this already; the pedals' write thread lets it through once they report the pedal layers feature, below). It's sent the moment it arrives: the relay's latency is the write thread's 1 ms poll while packets are flowing, so a held `MO(_NAV)` reaches the pedals within a few ms. That's to be measured in phase 2.
- **The pedals** keep the state (the master; it syncs it to the slave over the RPC below, for the leds) and look a pedal up as the keyboard does: from the highest active layer down, the first layer whose cell isn't transparent; then the bottom layer; then the compiled layers.
- **Without the keyboard** (no state heard for 5 s, or no host): the bottom layer's cells, from the block, else the compiled ones. The indicators show that layer's colour.
- **`_APP`** is still the pedals' own (the profile push turns it on); it sits above the bottom layer as on the keyboard, so the lookup puts it in its place in the stack.

### Layer keys on the pedals (2026-12-17, a first iteration)

`KC_CYCLE_LAYERS` and the mk22's `KC_PD_LAYER` stepped through the pedals' own layers, which go; both are retired (`KC_PD_LAYER` becomes a no-op on the mk22, then is removed from its layers). Instead, a layer keycode on a pedal (`MO()`, `TG()`, `TO()`, `OSL()`, `LT()`'s hold) changes the **keyboard's** layer, so it does what the same key would on the keyboard:

- The pedal master sends `_LAYER` (`0x02`, already relayed to the keyboard: `_TOGGLE_KB_RECT` uses it) with new type ids: `0x10` press, `0x11` release, then the operation (`MO`, `TG`, `TO`, `OSL`) and the keyboard's layer number (the block's numbers are the keyboard's).
- The keyboard applies it as its own layer key would (`layer_on` / `layer_off` / `layer_invert` / `layer_move` / a one-shot), and its `_LAYER_STATE` comes back to the pedals. A held `MO()` on a pedal so takes the round trip (pedals, host, keyboard, host, pedals) before the other pedals follow it: measured in phase 2.
- The pedals' own lookup ignores layer keycodes' effect locally: the pedals' layers are only ever what the keyboard reports.
- `_QWERTY`'s ball pedals start as `MO(_MGMT)` on both feet, the way to `_MGMT` the cycle was (`QK_BOOT` and `EE_CLR` live there); the user changes them in the app.

### The compiled layers (the fallback)

The pedals' build reads the pedal part of the mk22's `layers.json` (same repo; the keyboard's `gen-layers.py`, given the pedals' target, writes the pedals' `layers.c`), so the fallback is the factory file's pedal cells, the layer numbers the keyboard's. `keymap.c` and `ledmaps[]` lose their layer tables. A pedal build then depends on the keyboard's `layers.json`: an edit there changes both firmwares, as it should.

### Packets: `_PEDAL_LAYERS` (`0x13`, both ways)

A type of its own, not the mk22's `_LAYERS` (`0x10`): the host's write threads route a request by `_IDENT` feature (`Idents::wants`), and the mk22 has the layers feature too, so packets under `0x10` meant for the pedals would reach the keyboard. A new feature byte keeps them apart: **`_IDENT` byte 14, pedal layers** (the keyboard never reports byte 14). Built in phase 2: version 1 follows `_LAYER_STATE`, which goes only to a device with byte 14; the block is version 2. `_LAYER_STATE` goes to devices with byte 14 too. The mk22 reserves `0x13` in its `hid_functionality.h`.

Host to pedals `[source 2][0x13][sub][id 2][args]`; the reply echoes type, sub and id, as `_LAYERS` and `_FIRMWARE` do. Only to the host's source id (`BA CE`), as `_IDENT`.

| Sub | Request | Reply |
|---|---|---|
| `0x01` info | none | format, status, the pedals' layout id, the block's crc, the keyboard layout id it was built for |
| `0x02` keycode name | index | index, count, the custom keycode's value (2 bytes) and name: the pedals' six, for the host to number |
| `0x03` write begin | the new block's length and crc | ok / busy / too big |
| `0x04` write chunk | offset, up to 20 bytes (built: offset 2 bytes, count, data) | ok, or the offset it expected |
| `0x05` write commit | none | ok / damaged (crc) / other firmware (the pedals' layout id) |
| `0x06` reset | none | ok: the block deleted, the compiled layers live |

The status values match the mk22's `layers_overlay_status_t` where they mean the same: 0 none, 1 applied, 2 pending, 3 other firmware, 4 damaged, 6 safe start; and 8, other keyboard (built for another keyboard layout id: the compiled layers run until the host rebuilds it). A whole block is 11 chunks; a failed or half-written one leaves the old block live, since the commit is what writes the EEPROM.

### Using the block

- At boot each foot reads its block. If the magic, crc and the pedals' layout id check out, it's live; otherwise the compiled layers are, and the status says why.
- **Lookups:** `keymap_key_to_keycode` (already overridden in `app_profile.c` for `_APP`) asks the block for every layer but `_APP`, then the compiled layers. `set_rgb_ledmap` (`rgb_ledmaps.c`) does the same for the pedal leds, and the indicators take `layer_colour` of the layer the lookup found. A bit test and an array read, cheap enough for every RGB frame.
- **Swapping in** waits until no pedal is down, so a held pedal can't come up as a different keycode.
- **Safe start:** hold the right pedal of the foot with USB while plugging in (2026-12-17), and the master ignores the block until the next power-up. Bootmagic's left pedal is still the bootloader.

### The split

Either foot can be the master, so both feet keep the block. The master takes the write, commits it, then sends it to the slave over a new RPC (`RPC_ID_USER_LAYERS`, chunks of 24 bytes, a crc at the end), which writes its own EEPROM. On connect, and every few seconds, the master compares crcs with the slave and resends on a difference. The keyboard's layer state goes to the slave in the existing `RPC_ID_USER_APP_SYNC` struct (4 more bytes, if it fits; else the new RPC), on change. Only the master uses the keycodes; the slave needs the leds and indicators, because it draws its own. Changing the RPCs means flashing both feet.

### The host

- **`layers_task`** already builds the keyboard's `layers.bin` from `layers.json`. Beside it, for a device that reports `_IDENT` byte 14, it builds the pedals' block from the same file's pedal parts, with the keyboard's layer numbers and layout id and the pedals' keycode numbers (QMK's from `keycodes.rs`, the pedals' six from `0x02`), and writes it when the pedals' crc differs: on connect, after a change to `layers.json`, and when the keyboard is reflashed (its layout id changes).
- A cell it can't number (a mk22 custom keycode, say) is left out, as transparent, and listed in `layers-status.json`, which gains a `pedals` object (`status`, `applied`, `built`, `errors`).
- No pedals connected: nothing to do; the next connect sends it.
- The relay doesn't forward `_PEDAL_LAYERS` replies. `ident.rs`'s table gets byte 14 and the keyboard's `_LAYER_STATE` byte.

### The app

- **The base layer page:** the pedal panel shows the layer's pedal cells (the factory's, the layer file's), each pedal transparent showing the layer below's dimmed, as the keyboard's keys do, and the indicators in the layer's colour. Editable through the same popovers as the keyboard's (`LayerEditor`), with the keycode search for pedals (QMK's keycodes and the pedals' six) and the colour names. Changed cells get the dot; Reset Layer and Use Factory cover them; Save Layers writes them into `layers.json` with the keyboard's.
- **The bar** adds the pedals' status from `layers-status.json`'s `pedals`.
- Away without the keyboard, Save Layers refuses as now; the pedals alone don't change that, since the file is the keyboard's.

## Versions

- **Built in phase 1:** pedals 1.3.0 (the keyboard's layers from `layers.json`, the cycle retired; the pedals' own layer state until phase 2), mk22 5.18.2 (patch: the factory file with the pedal parts), qmk-hid-host (the pedal parts read, written, merged, kept out of `layers.bin`). So the numbers below move on: the rest is pedals 1.4.0 and an mk22 minor.
- **Pedals, the rest (was planned as 1.3.0)** (minor: a new feature, no settings changed, no `EE_CLR`): the layer tables from `layers.json`, the block, `_PEDAL_LAYERS`, following `_LAYER_STATE`, `_IDENT` byte 14. Both feet, because of the RPC. A behaviour change for the user: the pedals' own layers (`_SCROLL`, `_MOUSE`, `_MGMT`) go, and the ball pedals become `MO(_MGMT)` (layer keys on the pedals change the keyboard's layer). The current `_SCROLL` cells move to `_QWERTY`'s pedal part, so the default feel stays.
- **The mk22, minor:** `_LAYER_STATE`, its `_IDENT` byte, reserving `0x13`.
- **The host** and the app: after both.

## Phases

1. **The pedal part in `layers.json`** (both firmwares and the host's and app's writers): today's pedal layers moved into the keyboard's layers (`_SCROLL` to `_QWERTY`, with its ball pedals `MO(_MGMT)`; `_MGMT` to `_MGMT`; the pedals' `_MOUSE` dropped), `gen-layers.py` writing the pedals' `layers.c`, the three formatters checked byte for byte. **Built 2026-12-17.** The mk22's firmware isn't byte-identical after all: its image carries `layers.json` as text (`layer_files.inc`, for `layers-factory.json`), so the pedal parts change it (5.18.2). Its `layers.c` didn't change for them; it did pick up five stale cells (see 5.18.2). The pedals (1.3.0) run the keyboard's layers on their own layer state, usable before phase 2.
2. **Following the keyboard:** `_LAYER_STATE` and the pedals' layer keys (`_LAYER` `0x10`/`0x11`) on the mk22, the relay to the pedals, the lookup, the latency measured. **Built 2026-12-17** (pedals 1.4.0, mk22 5.19.0, qmk-hid-host's `_IDENT` bytes 14 and 15):
   - The master sets its layer state from the keyboard's (`hid_functionality.c`, `follow_keyboard_layers`), keeping `_APP` its own, so QMK's own lookup walks the keyboard's stack; the slave gets it over the existing split layer sync (`SPLIT_LAYER_STATE_ENABLE`), so no RPC changed.
   - The keyboard sends the state on a change and every 2 s while the host is there; with none for 5 s the pedals go back to their own layers from `_QWERTY`, and their layer keys act locally again (so an older mk22, or none, works as 1.3.0).
   - Layer keys: `MO()`, `TG()`, `TO()`, `OSL()` and `LT()`'s hold go to the keyboard while following; `TT()` and `LM()` still act on the pedals alone.
   - Known gap: a pedal's `MO()` held while the pedals or host go away leaves the keyboard's layer on until it's pressed again.
   - Latency, not yet measured: qmk-hid-host's relay sleeps 100 ms after each packet it forwards (`relay.rs`, from upstream), so the keyboard's reply to a pedal's layer key, arriving during that sleep, waits up to 100 ms. A pedal pressed within that time after the ball still reads the layer below.
3. **The block and `_PEDAL_LAYERS`:** storage, the packets, the RPC, safe start; tested with a `claude-tools/` script before the host. **Built 2026-12-17** (pedals 1.5.0, `layer_block.c`; the test is `claude-tools/pedal-layers.swift test`), flashed and checked on both feet the same day. As built:
   - **Lookups:** a layer without cells in the live block is transparent (the compiled layer isn't asked, so a layer the host emptied stays empty); `_QWERTY`'s transparent cells fall to the compiled `_QWERTY`. The indicators stay the compiled layer colours.
   - **Info reply:** `[6]` format, `[7]` status, `[8-11]` the pedals' layout id, `[12-15]` the live block's crc (bytes 12-15 of the block; 0 with none), `[16-19]` the keyboard layout id it was built for, `[20]` the slave's copy (0 not heard, 1 the same, 2 different), `[21-24]` the slave's crc, `[25]` a committed block waiting to swap in. Status 8 (other keyboard) is the host's to decide, since the pedals don't know the keyboard's layout id.
   - **Begin** takes the length and the crc-32 of the whole block; **commit** checks it, the magic, format and the pedals' layout id, writes the eeprom, and the block swaps in once no pedal is down. Results: 0 ok, 1 busy, 2 too big, 3 wrong offset (the reply's `[7-8]` is the offset expected), 4 not begun, 5 damaged, 6 other firmware, 7 incomplete.
   - **Keycode names** (`0x02`): `[6]` index, `[7]` count, `[8-9]` the value, `[10-]` the name; the six from `keymap.h`'s `PEDAL_CUSTOM_KEYCODES`, which the layout id hashes.
   - **The slave:** `RPC_ID_USER_LAYERS` (query with whether to use the block, chunks of 24, commit with the length and crc, clear), checked every 3 s; the slave writes its own eeprom. In safe start the master keeps its block, sends it, and tells the slave not to use it.
   - **Safe start** reads the matrix as bootmagic's scan left it, at post init.
4. **The host:** building and writing the block, the status, tests (the block's encoding, the lookup order). **Built 2026-12-17** (qmk-hid-host `src/pedal_layers.rs`, the sync worker's `pedals_step`) and checked on both feet the same day: the repo's `layers.json` gave 32 cells and no errors, written once and applied, the other foot the same. As built:
   - Rebuilt when the keyboard's `layers.json`, `layer-names.json` or either layout id changes; written when the pedals' crc or keyboard layout id differs, once more if they don't take it; checked every 5 s with `layers.bin`. Only with a layer-file keyboard (5.18.0).
   - A cell that doesn't resolve (a keyboard custom keycode, an unknown colour, `___b___`, which the block can't say) goes in transparent and is listed in `layers-status.json`'s `pedals.errors`. Literal leds (`{5, 5, 255}`) are read as gen-layers.py does.
   - The lookup order is the firmware's (phase 3) and isn't tested from the host.
5. **The app:** editing in the pedal panel. **Built and checked by the user 2026-12-17** (qmk-hid-host's menu-bar app): the base layer page's pedal panel shows the layer's pedal cells, a transparent one the bottom layer's faint, changed ones dotted, the indicators in the layer's colour; a click opens the keyboard's popover for it (the keycode search with the pedals' six, not the keyboard's custom keycodes; the leds without `___b___`); Save Layers writes `pedalKeys` / `pedalLeds` into `layers.json` (a layer without them gains them once a cell isn't transparent), and the host sends the pedals their block. The bar adds the pedals' status. With keyboard firmware older than 5.18.0 (the overlay) the pedals can't be edited.
6. **Docs:** the pedals' readme and `improvements.md`, `ident.md`, `layers-on-keyboard.md`, `configuring-the-keyboard.md`, both repos' CLAUDE.md. **Done 2026-12-17**, with the mk22's `improvements.md` and qmk-hid-host's `ui-change-proposal.md`.

## Decided (2026-12-17)

- Option (a): the pedals' own raw HID, not the keyboard's files.
- The pedals' layers are the keyboard's, as app profiles are shared.
- At home base a pedal save goes into the repo's `layers.json` (it's the same file).
- Safe start: the right pedal of the foot with USB.
- The indicators: one colour per layer, the layer's own (`LAYER_<name>_COLOUR`).
- The ball pedals: a layer keycode on a pedal changes the keyboard's layer, as a first iteration; the cycle goes.
- The automouse is keyboard-only: the pedals don't follow it, so the keyboard's `_MOUSE` has no pedal part. Today's pedal `_MOUSE` (–, middle, cycle, left click; –, left, cycle, right click) is dropped; it can go on another layer later.
- One generator: the mk22's `gen-layers.py` writes the pedals' `layers.c` too.

## Open questions

None.
