# `_IDENT`: who a device is and what it can do

One reply on connect that says which firmware a device runs and which host features it has, each with a version number, so qmk-hid-host and the menu-bar app know at once what it can do instead of each part finding out by asking and timing out. Named after ATA's IDENTIFY DEVICE: the reply carries the device's version and identity, not only its feature list.

Every device the host talks to answers it: the keyboard and the foot pedals (`../arcpedals_mk2`) alike. The pedals follow the same rules and meet the same expectations as the keyboard; they report fewer features because they're simpler devices, not because they're held to less.

Status: built 2026-12-13 and working on the board the same day (the user checked the logs: the keyboard's ident in 12 ms, the pedals' from each foot, their acks): the keyboard 5.15.0 (`keymaps/christrotter/ident.c`), the pedals 1.2.0 (their `ident.c`, `firmware.c`, the ack in `app_profile.c`), qmk-hid-host (`src/ident.rs`, `requests.rs`'s `Source`, the clients). Each request goes only to the devices that may have its feature (built after, below). The user's decisions (2026-12-13): one byte per feature; the pedals answer on the same terms as the keyboard, `_FIRMWARE` included; each host client's own check stays as the fallback until every device answers (below); the name `_IDENT`. From the Argos review (`improvements.md`, Host and WLED).

## Why

Each part of the host finds out on its own whether the firmware supports it: it sends its first request and, if nothing answers within its retries, calls itself unsupported. `_FIRMWARE` gives up after 300 ms × 3, `_LAYERS` the same, the profile pusher's keycode request and the file client on their own timeouts. So:

- an old firmware costs several timeouts on every connect, one per part;
- nobody can say "update the firmware for X", only that X didn't answer;
- a feature that grew in steps (profiles' encoder colours in 5.9.0, key colours in 5.10.0; files' `SYNC_BEGIN` in 3.6.0) can't be told apart at all: those are sent and an old firmware ignores what it doesn't know;
- nothing says which device answers which request, so every request goes to every connected device, and the pedals are a special case: they read the profile push but never ack it, so the host assumes every ack is the keyboard's (qmk-hid-host `requests.rs`, `pusher.rs`).

## The packet: `_IDENT` (`0x12`)

The next free type in `hid_functionality.h` (the keyboard's and the pedals'). `0x01` is unused too, but `0x12` keeps clear of anything left from upstream's packets.

Host to device, zero-padded to 32 bytes:

```
BA CE 12 01 <id hi> <id lo>
```

Device to host:

| Bytes | What |
|---|---|
| 0-1 | the device's `PRODUCT_ID` (keyboard `0xF022`, pedals `0xF001`), as every packet from a device: says which answered |
| 2 | `0x12` |
| 3 | `0x01` (the reply to the request) |
| 4-5 | the request's id, echoed, as `_FIRMWARE` and `_LAYERS` do |
| 6 | this packet's format: 1 |
| 7-9 | the device's firmware version, major, minor, patch (its own `VERSION`: the keyboard and the pedals are versioned separately) |
| 10 | flags: `0x01` this half is the master, `0x02` this half is the left one (both devices are split: either half or foot can have USB) |
| 11 | how many feature bytes follow (`n`) |
| 12 to 12 + n − 1 | one byte per feature, in the order below: that feature's version, 0 if this device doesn't have it |

The reply describes the half the host is connected to. The keyboard's other half is still `_FIRMWARE`'s `INFO 1`, and a mismatch is still `_FIRMWARE`'s to report.

A feature byte past `n` reads as 0, so a newer host reading an older firmware's reply sees the features it doesn't list as absent. Up to 20 features fit (bytes 12-31). All 20 are taken since 5.41.0 (byte 19), so a new feature has to raise an existing feature's version, as 5.48.0 did with byte 4 for `FW_UID`, until a format 2 of this packet adds a second reply.

### Features

One table for every device. A feature's version means the same on each: a device reporting it does all of what that version says.

| Byte | Feature | Versions | Keyboard 5.15.0 | Pedals 1.2.0 |
|---|---|---|---|---|
| 0 | app profiles (`_PROFILE`, `0x0A`): reads the push, keeps the slots it has, **acks the commit** | 1 = the 3.0.0 push; 2 = encoder colours (5.9.0); 3 = key and thumb colours (5.10.0); 4 = the wing panel's colours, slots `0xF6`-`0xF9` (5.29.0); 5 = led animations, entry types 2-4, slots `0xFA`, `0xFB` (5.32.0, `led-animations.md` R3); 6 = an encoder's animation and turn style, entry types 4 and 5 on its led slot (5.33.0, R4); 7 = the profile's trackball, entry type 6 on slot `0xFC` (5.37.0, `trackball-and-haptics.md` T3); 8 = haptics, entry type 7 on a key or encoder direction slot and on slot `0xFD` (5.39.0, T3); the keyboard says 0 from 6.0.0, as app layers go with `_LAYERS` | 8 | 5 (1.6.0: the pedal slots' and the profile's own animations; new at 3: the ack), 0 from 2.0.0 |
| 1 | custom keycodes (`_PROFILE` subtype `0x06`): lists its own keycodes for profiles | 1 = 3.0.0; 2 = asked for with `_LAYERS` `0x06` (6.0.0) | 1 | 0 (pedal slots take QMK keycodes only) |
| 2 | keyboard files (`_FILES`, `0x0C`) | 1 = 3.4.0 base; 2 = `SYNC_BEGIN` / `SYNC_END` (3.6.0) | 2 | 0 |
| 3 | the layers overlay (`_LAYERS`, `0x10`) | 1 = 5.11.0; 2 = encoder leds, entry kind 5 (5.17.0); 3 = the factory layers on the flash, `layers.bin` format 2 (5.18.0); 4 = each layer's label and colour, entry kinds 6 and 7 (5.20.0); 5 = live edits, `_LAYERS` `0x03`-`0x05` (5.21.0, `live-layer-edits.md`); 6 = `layers.bin` format 3, the cells that differ from the factory file (5.22.0); 7 = `layers.bin` format 4, the keycode section: text, macros, tap / holds (5.27.0, `custom-keycodes.md`); 8 = the wing panel's colours, entry kind 8 (5.28.0); 9 = led animations, entry kinds 9 and 10 (5.30.0, `led-animations.md`); 10 = a layer's own animation, entry kind 11, and `_WLED` carrying it (5.31.0); 11 = encoder animations and turn styles, entry kinds 9 sub 2 and 12 (5.33.0); 12 = a layer's trackball settings, entry kind 13 (5.36.0, `trackball-and-haptics.md`); 13 = haptics per layer, key and encoder turn, entry kinds 14-16 (5.38.0, T2); 14 = a file for each layer and one way to send any of them, app layers too (6.0.0, `layer-files.md`): `0x03`-`0x05` are gone; 15 = an encoder can show the computer's volume, cell kind 17, and the host sends that as `_VOLUME` (`0x19`: known, level 0-255, muted; on a change and every 2 s) (6.5.0, `volume_leds.c`); 16 = that's an animation, effect 6, and cell 17 does nothing (6.7.0); 17 = the leds that the volume doesn't reach can be one colour (6.8.0); 18 = a ball's CPI while it scrolls, cell kind 13 field 6 (6.15.0) | 1 | 0, 14 from 2.0.0 |
| 4 | firmware info (`_FIRMWARE` `INFO`, `0x11` subtype `0x01`): version, side, master; the image length and crc when the crc-ready flag says so | 1 = 5.12.0 (`FW_INFO_FORMAT` 1); 2 = both halves' chip ids, `FW_UID` (`0x0B`; 5.48.0, `multiple-boards.md` phase 2) | 1 | 2 (1.8.0: both feet, with the image crc; 1 before: this foot only, crc-ready never set) |
| 5 | settings (`_FIRMWARE` schema, read, write: `0x02`-`0x04`) | 1 = 5.12.0 | 1 | 0 |
| 6 | reboot and bootloader from the host (`_FIRMWARE` `0x05`, `0x06`) | 1 = 5.12.0; 2 = the factory wipe, `0x0A` (5.42.0, `bootloader.md`; only with `STORAGE_EEPROM`) | 1 | 1 (1.8.0, with keys of their own, `PRBT` and `PFLS`: a request goes to every device with the feature) |
| 7 | flashing the other half over the split link (`_FIRMWARE` `0x07` / `0x08`) | 1 = 5.14.0; 2 = the image is the usb half's own program flash if the request says so, through the fast loader (6.9.0) | 2 | 0 |
| 8 | meeting keys (`_MEETING`, `0x0E`) | 1 = 5.4.0 | 1 | 0 |
| 9 | the keyboard palette (`_PALETTE`, `0x0F`) | 1 = 5.6.0 | 1 | 0 |
| 10 | the clock (`_CLOCK`, `0x09`) | 1 = 2.4.0 | 1 | 0 |
| 11 | WLED layer, mouse and dragscroll (`_WLED`, `_WLED_MOUSE`, `_WLED_DRAGSCROLL`) | 1 = 5.1.0 (dragscroll; layer and mouse are older) | 1 | 0 |
| 12 | WLED sleep (`_WLED_SLEEP`, `0x0B`) | 1 = 3.1.0; 2 = with how long falling asleep and waking take (6.4.0) | 2 (6.4.0) | 0 |
| 13 | the flash run (`_FIRMWARE` `FW_FLASH_RUN`, `0x11` subtype `0x09`, host to keyboard): construction stripes on the panel while Build & Flash runs | 1 = 5.16.0 | 1 | 0 |
| 14 | the pedals' layers (`../arcpedals_mk2/layers-on-pedals.md`): the host sends the keyboard's `_LAYER_STATE` and `_PEDAL_LAYERS` (`0x13`) only to a device with it, and builds the layer block only for 2 or more | 1 = follows `_LAYER_STATE`, sends its layer keys to the keyboard as `_LAYER` `0x10` / `0x11` (pedals 1.4.0); 2 = the layer block, `_PEDAL_LAYERS` (`0x13`, pedals 1.5.0); 3 = the block's format 2 with animations, in step with the keyboard's clock (pedals 1.6.0, `led-animations.md` R6) | 0 | 3 (1.6.0), 1 from 2.0.0: byte 3 is for the layers |
| 15 | the layer state (`_LAYER_STATE`, `0x14`, keyboard to host) and doing the pedals' layer keys (`_LAYER` `0x10` / `0x11`) | 1 = 5.19.0; 2 = the keyboard's clock and the demo's preset in it, for the pedals' animations (5.35.0, `led-animations.md` R6); 3 = asleep, with the sparkle palette, so the pedals sleep with it (5.40.0); 4 = with how long falling asleep and waking take (6.4.0) | 4 (6.4.0) | 0 |
| 16 | scan telemetry (`_TELEMETRY`, `0x15`, keyboard to host, once a second while the host's heartbeat is there; `telemetry.c`), and from 2 how the trackballs move (`_MOTION`, `0x1A`, keyboard to host, while the setting `motion_record` is on; `motion.c`): all 20 bytes are taken, so it has no byte of its own | 1 = 5.23.0; 2 = `_MOTION` (6.6.0); 3 = how many keys were pressed, `_TELEMETRY` type id 2, every 10 s if there were any (6.16.0) | 3 (6.16.0) | 0 |
| 17 | demo mode (`_DEMO`, `0x16`, host to keyboard: 1 starts it, 2 its rainbow wave, 0 ends it; `led_anims.c`, `led-animations.md` R5) | 1 = 5.34.0; 2 = the rainbow wave, and a demo wakes a keyboard that's asleep (6.12.0) | 2 (6.12.0) | 0 |
| 18 | haptic preview (`_HAPTIC`, `0x17`, host to keyboard: subtype 1 plays an effect on a half or both, while haptics are on; `haptics.c`, `trackball-and-haptics.md` T2) | 1 = 5.38.0; 2 = also with a motor's values that aren't saved (6.3.0); 3 = an LRA's timing among them, `haptic_timing` (6.17.0) | 3 (6.17.0) | 0 |
| 19 | the inactive look (`_INACTIVE`, `0x18`, host to keyboard, no data: once a second to a board the host sees but isn't using; its appsense cell shows INACTIVE in blue; `multiple-boards.md`) | 1 = 5.41.0 | 1 (5.41.0) | 0 |

The "first in" versions are the keyboard's, for the host's fallback and for the app to say which firmware a feature needs. A pedal feature that grows bumps its number by the same rules; the pedals may gain any of these (files, settings, the bootloader) on the same terms. A feature byte is 0 when the build leaves the feature out (`MEETING_ENABLE = no`, no display for the palette, and so on): it says what this build does, not what the keyboard could.

### Rules

- A feature's number only grows. A change to a feature that the host has to know about (a new subtype, a new field it must send or may read) bumps it, in the same change as that device's `VERSION`, and adds a line to the table above. A change the host can't see doesn't.
- A new feature takes the next free byte and starts at 1. Bytes are never reused or reordered; a feature taken out is sent as 0.
- The table lives in one place per firmware (`ident.c` in each keymap, a `static const uint8_t` array in byte order) and one in the host (`src/ident.rs`), each pointing here. This file is the source; the pedals' `CLAUDE.md` points to it.
- A firmware that changes `_IDENT`'s own layout bumps byte 6. A host that doesn't know the format treats the reply as no reply.
- **A reply a device newly gains is sent only to a host that has asked `_IDENT`.** An older host takes any matching reply as the keyboard's (it matches on type, subtype and id, not the device), so a pedal ack or `_FIRMWARE` info sent to it could stand in for one the keyboard didn't send. So the pedals' acks and `_FIRMWARE` replies wait until an `_IDENT` request has arrived since they booted. Known gap: a host rolled back to one without `_IDENT` while the pedals stay plugged in still gets them, until the pedals are replugged.

## The host

- **When:** on every connect, on the device's connect thread right after `<name>: connected` and before the providers start (so before the custom keycode request, the first profile push, the first sync pass and `_FIRMWARE`'s info request). Through `request()` with 300 ms × 3, taking only that device's reply. An old keyboard costs ~0.9 s once per connect.
- **Kept per device:** `ident::IDENTS`, by device name: the parsed reply, or none when it didn't answer; filled on connect and cleared on disconnect, so each client reads it rather than asking. A reflash reconnects, so it's asked again.
- **Replies are matched by device as well:** a waiter says whose reply it takes (`requests::Source`: any, one device by name, or a device that may have a feature: it reported it, or it didn't answer `_IDENT`), so a pedal's ack or info is never taken for the keyboard's. Build & Flash takes replies from a device with settings (byte 5), since the pedals report firmware info too.
- **Each client:** when every connected device answered and none has the client's feature, it says so at once (`Support::Missing`, with the firmware it needs) and sends nothing: the layers overlay (`layers-status.json` `unsupported`), Build & Flash (`firmware-status.json` `unsupported`, with `unsupported_why`), keyboard files (`sync-status.json` `no-storage`), the custom keycode request. Each device's write thread drops a host packet for a feature that device reported as 0 (`Idents::wants`, by type and subtype in `ident::feature_of`), so the pedals get the profile push and firmware info and nothing else from the clients; a device that didn't answer gets everything. Holding back what an older feature version can't use (key colours below profiles 3) isn't needed yet: every device that answers `_IDENT` is at the newest version of each feature it has.
- **Profile acks:** the pusher waits up to 250 ms for an ack from every connected device that reports profiles, and resends the push (to every device, with a new generation) while any didn't ack, up to 3 times. A device that doesn't answer `_IDENT` isn't waited for; when none answered, one ack from any device, as before `_IDENT`.
- **Log line:** `<name>: ident 5.15.0 master right profiles 3 keycodes 1 files 2 layers 1 fw-info 1 fw-settings 1 fw-boot 1 flash-other 1 meeting 1 palette 1 clock 1 wled 1 wled-sleep 1`. Don't reword `<name>: connected` / `disconnected`, which `pipeline.sh status` and the menu-bar app parse.
- **The menu-bar app:** `firmware-status.json` gets `devices`: each connected device's name and what it said (`{"format": 1, "version": "5.15.0", "master", "left", "features": {"profiles": 3, ...}}`, null with no reply). The app doesn't show it yet; it's there for "update the keyboard's (or the pedals') firmware for X".

### The fallback, and when it goes

Until every device answers, a device that doesn't (keyboard older than 5.15.0, which Build & Flash can put back from the archive; pedals older than 1.2.0) is treated as now: it gets every request, each client checks for itself as it does today, and its acks aren't expected. Logged once per connect: `<name>: no ident reply (older firmware)`.

The fallback is removed once every board and the pedals report new enough firmware: the keyboard on 5.15.0 or later and the pedals on 1.2.0 or later, both seen answering on the board. After that a device that doesn't answer `_IDENT` gets no requests, and the app says to update its firmware. Flashing back a build older than 5.15.0 from the archive then needs a warning in Build & Flash's preflight (the host won't talk to it beyond the heartbeat, clock and relay).

## The firmware

Both the keyboard and the pedals:

- `keymaps/christrotter/ident.c` / `.h`: the feature table and `ident_receive(data)`, which fills the reply as above and sends it with `raw_hid_send`.
- `hid_functionality.h`: `_IDENT = 0x12`. `raw_hid_receive`: `case _IDENT: ident_receive(data);`.
- Answered by whichever half has USB; no split traffic.
- Only a request from the host (source id `BA CE`) is answered. The host's relay forwards one device's packets to the others, and a reply has the request's type and subtype, so a device answering anything would answer another device's reply, and the two would go on answering each other. The host's relay doesn't forward `_IDENT` either.
- The keyboard: a minor version, 5.15.0 (`release.md`).
- The pedals: a minor version, 1.2.0: `_IDENT`; the profile ack (`app_profile.c` sends the keyboard's ack packet on commit, with the push's generation and status: incomplete, staged or applied, unsupported for another protocol version), so they meet the profile feature as the keyboard does; and `_FIRMWARE` `INFO` for this foot (version, side, master; no image crc) and the other foot as unknown. Both only after `_IDENT` (the rule above).

## Testing

- qmk-hid-host `cargo test`: parsing a reply (all features, `n` short of the table, an unknown format); each client's choice of devices from the feature bytes, including a device with no reply; the pusher waiting for both devices' acks and resending to the one that didn't.
- On the board, the keyboard 5.15.0 flashed through the menu-bar app's Flash Keyboard (its first real use on the board, `build-and-flash.md`) and the pedals 1.2.0: connecting logs an ident line for each; `pipeline.sh status` and `verify` pass; profiles (keyboard and pedal slots), the layers overlay, sync and Build & Flash work as before; the pusher logs both acks.
- The fallback: put the keyboard back on 5.14.2 from the archive, and the pedals on 1.1.0. The host logs no ident reply for each and everything works as today. Then the new builds again.
- Wrong if: a client still sends its own probe to a device that answered, a request goes to a device whose byte is 0, a connect takes longer than before, a push waits out its timeout on the pedals, or anything stops working on the old builds.

## Open questions

- The pedals' image crc, so Build & Flash could tell which build each foot runs, and later flash them. (The pedals answering `_FIRMWARE`: the user, 2026-12-13; info first.)
