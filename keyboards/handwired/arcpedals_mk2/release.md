# Releases

Firmware versions for the pedals, newest first. The version is in `VERSION`; `build.sh` puts it in each archived build's name. The pedals have no display, so the firmware itself doesn't show it.

1.0.0 was worked out afterwards from git history on 2026-12-11. Each version is a range of commits ending at the commit named, so any of them can be tagged later (as `pedals2-v<version>`, since this fork already carries upstream tags like `v4.0`).

## What the numbers mean

As on the mk22, semver is judged by what else has to change for the new firmware to work:

- **major**: something outside this firmware has to change in step: qmk-hid-host or the mk22 (an existing HID packet changes meaning), the wiring, or saved EEPROM settings get reset or read differently.
- **minor**: a new feature, or a visible change in behaviour, that works with the current host, mk22, hardware and saved settings. A new HID packet the old host ignores is minor.
- **patch**: bug fixes, tuning values, cosmetic tweaks.
- no version: docs, tooling and `claude-tools/` changes that don't change the firmware.

Two flags are separate from the number:

- **both halves**: a synced struct, RPC or serial setting changed, so a half on the older version won't talk to the new one. Flash both (each with its own hand's firmware).
- **host**: needs a qmk-hid-host update to get the feature. Breaking host changes are major; this flag on a minor means the feature just doesn't show up until the host is updated.

To cut a release: `claude-tools/bump-version.sh major|minor|patch`, add its section here, commit both with the change.

## Summary

| Version | Date | Last commit | Kind | Both halves | Host | Headline |
|---|---|---|---|---|---|---|
| 2.2.0 | 2026-12-27 | falling asleep led by led | minor | yes | no | with the mk22 6.4.0, the leds go over to the sleep sparkle one by one and fade back in on waking, in the time that the keyboard takes |
| 2.1.0 | 2026-12-26 | the trackball's code | minor | yes | no | the code of the retired trackball and its ring of leds is out, and what else nothing used (issues 6, 7, 8, 10) |
| 2.0.0 | 2026-12-26 | one kind of layer | major | yes | yes | every layer, the keyboard's own and an app's, comes in the same packets as the keyboard's 6.0.0 takes and is looked up in one place; replaces the layer block and the profile push |
| 1.8.0 | 2026-12-24 | the board id and Build & Flash | minor | yes | yes | each foot checksums its image and tells the other foot its version, side and chip id; the host reads both feet, keys a set by its left foot, and can put the foot on the cable in its bootloader, so the menu-bar app flashes the pedals |
| 1.7.0 | 2026-12-21 | sleeping with the keyboard | minor | yes | no | while the mk22 (5.40.0) sleeps, every pedal led and indicator twinkles in its sparkle palette, as its own leds and WLED do, and wakes with it |
| 1.6.1 | 2026-12-20 | the pedals' colours on _APP | patch | no | no | with an app profile on, a pedal the profile leaves alone showed red (1.6.0's lookup kept the profile's no-colour value); it shows the layer's colour again |
| 1.6.0 | 2026-12-20 | led animations | minor | yes | yes | the pedals' leds animate (the mk22's led-animations.md R6): per layer from the host's layer block (format 2), per app profile slot, a layer's or profile's own on the leds that fall through and the indicators, the keyboard's demo; in step with the keyboard's clock |
| 1.5.0 | 2026-12-17 | the layer block | minor | yes | yes | the pedals keep a layer block from the host (`_PEDAL_LAYERS`, `0x13`) in eeprom and use it over the compiled layers, so a pedal's keys and leds change without a flash; safe start: hold the usb foot's right pedal while plugging in |
| 1.4.0 | 2026-12-17 | following the keyboard's layers | minor | no | no | with the mk22 5.19.0 the pedals follow the keyboard's layers (not its automouse), and a layer key on a pedal (the ball's `MO(_MGMT)`) changes the keyboard's layer; without it, as 1.3.0 |
| 1.3.0 | 2026-12-17 | the keyboard's layers | minor | yes | no | the pedals' layers are the mk22's (`_QWERTY` ... `_MGMT`, its numbers), generated from its `layers.json`; the ball pedals hold `_MGMT` instead of cycling `_SCROLL` / `_MOUSE` / `_MGMT`; the indicators show the layer's colour |
| 1.2.0 | 2026-12-13 | `_IDENT` | minor | no | yes | the pedals answer qmk-hid-host's `_IDENT` and `_FIRMWARE` info and ack profile pushes, on the same terms as the mk22, once the host has asked `_IDENT` |
| 1.1.0 | 2026-12-11 | app profiles | minor | yes | yes | `_APP` takes the focused app's pedal slots from the host's profile push, replacing `_FUSION`; the mk22's `KC_PD_LAYER` and the `_MGMT` rect key work again; the firmware builds again |
| 1.0.0 | 2026-11-23 | 02920c5bde | | | | the pedals as they were before this file: `_SCROLL`, `_MOUSE`, `_FUSION`, `_MGMT`, `_FUSION` picked by the host's app IDs |

## 2.2.0 (2026-12-27)

Built, and the fade tested on a computer (the mk22's `claude-tools/sleep-test`). On the pedals since 2026-12-27, and how it looks is still to be checked.

- **Falling asleep and waking:** as the keyboard (its `sleep-mode.md`), with its code (`sleep_fade.c`). Each of a foot's 8 leds has its turn within the keyboard's `SLEEP_FADE_MS`, in a new order each time, and cross-fades in `SLEEP_FADE_LED_MS` (this keymap's `config.h`).
- **The times** come after the palette in the keyboard's `_LAYER_STATE` (6.4.0). An older keyboard doesn't say them, and then the leds switch at once, as before.
- **Both feet:** the clock RPC (`clock_sync_t`) carries the times, so a foot on 2.1.0 doesn't take it from one on 2.2.0. No `EE_CLR`.
- **To check on the pedals:** Arc Host's `docs/testing/any-os.md`, A84.

## 2.1.0 (2026-12-26)

Built and tested on a computer, and checked on the pedals (the user, 2026-12-26). What's in use works as before.

- **The trackball and its ring:** the PMW3360 and SPI settings, `pointing.c`, the flicks that picked a layer, and the right foot's 24 leds are out. The right foot drives 8 leds, as the left does. If the ring is still wired it's dark, after the power has been off once.
- **Dead code** (issues 6, 7, 8): `KC_CYCLE_LAYERS`, `KC_PD_LAYER` and `KC_TEST`, which did nothing or weren't on a layer; the tap dance, the colour macros, `post_rules.mk`, and functions that nothing called.
- **The pedals' own keycodes** are now three, with other numbers, so the layout id changes: the kept layers count as other firmware's, the pedals start with the template's, and the computer sends the layers again when it connects. A layer that has one of the keycodes that went shows it as unknown in the app.
- **Both halves:** yes. The trackball's packet between the feet is gone, which changes the link.
- **EEPROM:** no `EE_CLR`.
- **To check on the pedals:** all eight leds and the indicators on both feet, clicks and scrolling, and the checks of 2.0.0.

## 2.0.0 (2026-12-26)

arc-host's phase 7. Built and tested on a computer (`claude-tools/layers-test`), and checked on the pedals with 2.1.0 (the user, 2026-12-26). [`layers-on-pedals.md`](layers-on-pedals.md) has how it works and what to check.

- **One way for every layer.** `_LAYERS` (`0x10`), as on the mk22 6.0.0, replaces `_PEDAL_LAYERS` (`0x13`) and `_PROFILE` (`0x0A`). `pedal_layers.c` replaces `layer_block.c` and `app_profile.c`, with three of the mk22's files built in.
- **What's new to see:** a pedal's led can be off or show the rgb matrix effect on any layer; an animation runs whatever layer the colour comes from; a layer can have 32 animations, where all of them shared 8; the indicators have the colour that the layer has in the app, not the one it was built with.
- **`_IDENT`:** byte 3 (the layers) 14, byte 0 (app profiles) 0, byte 14 (the pedals' layers) 1.
- **Both halves:** yes, an RPC ID is gone.
- **Host:** an Arc Host with phase 7. With an older one the pedals keep the layers they were built with. It works with pedals 1.7.0 and later too.
- **EEPROM:** no `EE_CLR`. The layers are kept in 2048 bytes in place of 512, so what was there is cleared once and the computer sends it again. Going back to 1.8.0 does the same.

## 1.8.0 (2026-12-24)

The pedals' part of the mk22's [`multiple-boards.md`](../arcboard_mk22/multiple-boards.md), phase 4. Not yet checked on the pedals.

- **Each foot's identity** (`firmware.c`): a crc-32 of its own image, taken 256 bytes a pass after boot, with its version, side and chip id (the flash chip's 8 bytes, the USB serial). The foot with USB asks the other for its own over `RPC_ID_USER_FW_SYNC`: once a second until it has them, then every 5 s.
- `_FIRMWARE` `INFO` (`0x01`) gives the image length and crc, and answers for the other foot too. `FW_UID` (`0x0B`) gives both chip ids and which foot is the left, laid out as the mk22's.
- `_FIRMWARE` `REBOOT` (`0x05`) and `BOOTLOADER` (`0x06`), with the keys `PRBT` and `PFLS`. The mk22's keys are refused, since the host sends the keyboard's request here too.
- **`_IDENT`:** byte 4 (firmware info) 2, byte 6 (reboot and bootloader) 1.
- **Both halves:** yes. A new RPC ID changes the number of split transactions, which is part of the link's handshake, so the feet don't talk to each other until both are on it.
- **Host:** qmk-hid-host's `pedals.rs` and its app's Build & Flash › Pedals. An older host works as before.
- **EEPROM:** nothing, no `EE_CLR`.

## 1.7.0 (2026-12-21)

- **Sleep:** the mk22's `_LAYER_STATE` (5.40.0) says when the keyboard sleeps, with its sparkle palette. While it does, every led on each foot (the four pedals and the four indicators) twinkles softly in that palette, as the keyboard's own sleep sparkle does: a random unlit led every `SLEEP_SPARKLE_INTERVAL_MS` (800) takes one of the three colours (a random hue for rainbow), fades up to `SLEEP_SPARKLE_BRIGHTNESS` (60) and down over `SLEEP_SPARKLE_TWINKLE_MS` (5000), black otherwise (`led_anims.c`'s `led_anims_sleep_draw`, keymap `config.h`). The retired ring goes off. It wakes with the keyboard, or when the keyboard goes quiet (no `_LAYER_STATE` for 5 s). An older keyboard never says it sleeps, so nothing changes with one.
- **The other foot:** the clock RPC (`clock_sync_t`) carries the sleep flag and the palette.
- **Both halves:** the RPC struct grew, so flash both feet. **EEPROM:** nothing. `_IDENT` unchanged (the host doesn't need to know).

## 1.6.1 (2026-12-20)

- With `_APP` on (an app profile in use), every pedal the profile doesn't colour showed red: 1.6.0 asked `app_profile_key_colour` straight into the led's colour, and it writes its no-colour value (255, 255, red at full saturation) even when it answers no. It answers into its own now, as before 1.6.0 (`rgb_ledmaps.c`). Seen by the user on the pedals 2026-12-20.
- **Both halves:** each foot draws its own leds, so both. **EEPROM:** nothing.

## 1.6.0 (2026-12-20)

The pedals' part of the mk22's [`led-animations.md`](../arcboard_mk22/led-animations.md), R6.

- **The engine** (`led_anims.c`): the mk22's effects (breathe, pulse, blink, construction, rainbow; stagger, colour, colour2), the same maths, drawn in `rgb_ledmaps.c` on the pedal leds and the indicators.
- **The layer block, format 2** (`layer_block.c`): the block's animation table (up to 8) after the header, and per layer (flag 2) each pedal led's animation and the layer's own with its targets. A pedal led animates as the layer its colour comes from has it; a layer's own runs on the pedal leds that fall through it (`leds`, construction as stripes) and on the indicators (`fin`). The datablock grows to 512 bytes, which clears the old block once; the host sends it again (format 1 is no longer read, and the layout id changes with the format).
- **App profiles:** the push's animation entries (types 2-4: the table on `0xFA`, a pedal slot's, the profile's own on `0xFB`), as the mk22 reads them; `_APP` animates its pedal slots, the leds that fall through it and the indicators.
- **In step with the keyboard:** the mk22's `_LAYER_STATE` (5.35.0) carries its `g_rgb_timer`; the master keeps the largest lead of the last 8 (the quickest through the host's relay) and the animations run on `g_rgb_timer` plus it. Without it (an older keyboard, or none) they run on the pedals' own clock.
- **Demo:** while the keyboard's demo runs, its preset (in `_LAYER_STATE`) runs on every pedal led and indicator; it ends with the keyboard's (a keyboard key press; a pedal press doesn't end it).
- **The other foot:** a new RPC (`RPC_ID_USER_ANIMS`) carries the clock and demo, and the profile's animations in parts.
- **`_IDENT`:** byte 0 (profiles) 5, byte 14 (the pedals' layers) 3.
- **Both halves:** yes (the new RPC, the block's format). **Host:** qmk-hid-host's R6 builds format 2 and the pedal slots' animations; the keyboard 5.35.0 for the clock and the demo.
- **EEPROM:** no `EE_CLR` needed: the datablock's own version word changes with its size, which clears only the block.
- **Check on the pedals:** a `pedalAnims` cell on `_QWERTY` (the app's key editor, Animate on a pedal) breathes in step with a key on the same preset; a layer's own animation with Fin on shows on the indicators; Settings' Start Demo runs on the pedals too, and a key on the keyboard ends it.

## 1.5.0 (2026-12-17)

Phase 3 of [`layers-on-pedals.md`](layers-on-pedals.md): the layer block.

- **The block** (`layer_block.c`): the pedal cells of every keyboard layer, as the design lays it out, kept in QMK's user datablock (`EECONFIG_USER_DATA_SIZE` 256) and asked before the compiled layers: keycodes in `keymap_key_to_keycode` (`app_profile.c`), the pedals' leds in `stack_led` (`rgb_ledmaps.c`). The indicators stay the compiled layer colours. A layer without cells in the block is transparent; `_QWERTY`'s transparent cells fall to the compiled `_QWERTY`.
- **`_PEDAL_LAYERS` (`0x13`)**, host to the master, only from the host's id and after `_IDENT`: `0x01` info, `0x02` a custom keycode's name, `0x03` begin, `0x04` a chunk (up to 20 bytes), `0x05` commit, `0x06` reset. Layouts in `layer_block.c` and `layers-on-pedals.md`.
- **Swapping in** waits until no pedal is down.
- **The other foot:** the master sends the block over a new RPC (`RPC_ID_USER_LAYERS`) when the crcs differ, checked every 3 s and after a change; the slave writes its own eeprom.
- **Safe start:** hold the right pedal of the foot with USB while plugging in, and the block isn't used until the next power-up (info says status 6).
- **`_IDENT`:** byte 14 goes to 2.
- **Both halves:** yes, the new RPC. **Host:** qmk-hid-host's phase 4 writes the block; until then the compiled layers run as in 1.4.0 (`claude-tools/pedal-layers.swift` writes a test block).
- **EEPROM:** no `EE_CLR` needed. Turning on the user datablock clears only it (its own version word); handedness and the RGB mode are kept.
- **Check on the pedals:** see `claude-tools/pedal-layers.swift`'s test.

## 1.4.0 (2026-12-17)

Phase 2 of [`layers-on-pedals.md`](layers-on-pedals.md): following the keyboard.

- **The keyboard's layer state:** the master takes the mk22's `_LAYER_STATE` (`0x14`, 5.19.0), relayed by the host, as its layers (`hid_functionality.c`, `follow_keyboard_layers`), keeping `_APP` its own; the slave gets it over the split's layer sync (`SPLIT_LAYER_STATE_ENABLE`, as before). The keyboard leaves out its automouse layer, so the pedals don't change when the trackball moves.
- **Layer keys:** while following, a layer key on a pedal (`MO()`, `TG()`, `TO()`, `OSL()`, `LT()`'s hold) isn't done here: it goes to the keyboard as `_LAYER` `0x10` (press) / `0x11` (release) with the operation and layer, and the keyboard does it as its own key would; the pedals follow the state that comes back. `TT()` and `LM()` still act on the pedals alone.
- **Without the keyboard:** with no `_LAYER_STATE` for 5 s (an older mk22, no host, the keyboard unplugged) the pedals go back to their own layers from `_QWERTY`, and their layer keys act on the pedals, as in 1.3.0.
- **`_IDENT`:** byte 14, the pedals' layers, 1 (follows `_LAYER_STATE`); byte 15 (the keyboard's) 0. The host sends `_LAYER_STATE` only to a device with byte 14.
- **Both halves:** no RPC or synced struct changed, but only the master follows, so a foot on 1.3.0 with USB doesn't. Flash both. **Host:** works with the current host (it relays every packet); the new one only routes `_LAYER_STATE` to the pedals.
- **EEPROM:** no `EE_CLR` needed. Nothing saved changes.
- **Check on the pedals** (with the mk22 5.19.0): a held `MO(_NAV)` or `_SYMBOLS` on the keyboard changes the pedals' indicators to that layer's colour; the trackball's automouse doesn't; holding a ball pedal turns on the keyboard's `_MGMT` (its fin and the pedals' indicators red) and letting go turns it off; unplugging the keyboard puts the pedals back on their own layers within ~5 s.

## 1.3.0 (2026-12-17)

Phase 1 of [`layers-on-pedals.md`](layers-on-pedals.md): the pedals' layers become the keyboard's.

- **The layers:** the mk22's seven, numbered as its enum (`_QWERTY`, `_APP`, `_MOUSE`, `_SYMBOLS`, `_NAV`, `_RECT`, `_MGMT`), generated into `keymaps/christrotter/layers.h` and `layers.c` by the mk22's `gen-layers.py` from the pedal parts of its `layers.json` (`build.sh` runs it). `keymap.c` and `ledmaps[]` no longer list layers. A layer without pedal cells is transparent, so it shows `_QWERTY`'s.
- **`_QWERTY`** is the old `_SCROLL`, except the ball pedals: `MO(_MGMT)`, held. **`_MGMT`** is as before, its ball pedals transparent so the held `MO(_MGMT)` holds it. The pedals' `_MOUSE` is gone (the keyboard's `_MOUSE` is its automouse, which the pedals won't follow).
- **Not yet following the keyboard:** until phase 2 the pedals keep their own layer state, so the keyboard's layer doesn't change the pedals, and `MO(_MGMT)` on a pedal changes only the pedals.
- **Retired:** `KC_CYCLE_LAYERS` and the mk22's `KC_PD_LAYER` (`0xBA`) do nothing; the keycodes keep their numbers.
- **Leds:** each pedal and indicator is looked up down the layer stack, the first layer that isn't transparent (`rgb_ledmaps.c`); the indicators show the layer's colour (the mk22's `LAYER_<name>_COLOUR`: `_QWERTY` a pale silver, was spring green), the retired ring the same. Colour names are the mk22's (its `WHITE` is `{5, 5, 255}`, the pedals' old one).
- **Both halves:** yes: each foot draws its own leds by layer number. **Host:** no change needed; app profiles work as before (`_APP` is still layer 1).
- **EEPROM:** no `EE_CLR` needed. Nothing saved changes.
- **Check on the pedals:** each foot's pedals do what `_SCROLL` did (left click, scroll down, scroll right; scroll left, scroll up, middle click); holding a ball pedal lights `_MGMT` (red indicators) and its toe and side pedals do the `_MGMT` keys; letting go returns to `_QWERTY`; an app with pedal slots still sets them. Checked on both feet 2026-12-17.

## 1.2.0 (2026-12-13)

- **`_IDENT` (`0x12`):** the pedals answer the host's request with their version, which foot has USB and which is left, and a version per host feature from the mk22's shared table (`ident.c`; the mk22's `ident.md`): profiles 3, firmware info 1, the rest 0. Only a request from the host (`BA CE`) is answered, so the mk22's reply relayed by the host isn't.
- **Profile acks:** each commit is acked as the mk22 acks it (`app_profile.c`, `send_ack`: applied, staged, incomplete, unsupported), so the host can wait for the pedals and resend to them.
- **`_FIRMWARE` info:** `INFO` 0 says this foot's version, side and master; no image crc yet, and the other foot is always unknown (`firmware.c`). Other `_FIRMWARE` requests are ignored.
- **Only to a new host:** the ack and the info go only to a host that has asked `_IDENT` since the pedals booted. An older host takes any ack or info for the mk22's, so they would hide a push the mk22 missed. Known gap: a host rolled back to one without `_IDENT`, with the pedals still plugged in, gets them until the pedals are replugged.
- **Both halves:** no. **Host:** qmk-hid-host's `_IDENT` change; with an older host nothing changes.
- **EEPROM:** no `EE_CLR` needed. Nothing saved changes.
- **Check on the pedals:** the host logs an ident line for the pedals on connect, and their ack for a profile push; focusing an app still sets their pedal slots. Only the foot with USB answers, but each foot has its own build, so flash both.

## 1.1.0 (2026-12-11)

- **App profiles:** a new `_APP` layer, layer 1, just above the base, filled from the pedal slots (`PEDAL_*`, `0xE0`–`0xE7`) of the profile qmk-hid-host pushes on each app switch (`app_profile.c`; readme "App profiles"). The ring and indicators show the profile's colour. The pedals never reply to the host.
- **`_FUSION` removed,** with the host's `_APPSENSE` app IDs it relied on, which the host no longer sends (issue 2). Fusion's old pedal layer is in qmk-hid-host's `dist/profiles.json`; copy its `PEDAL_*` slots into the installed `profiles.json`, or set them in the App Profiles editor. `_MOUSE` moves from layer 1 to 2; `_MGMT` stays 3. The trackball's flick up, which picked `_FUSION`, does nothing.
- **Layer changes keep `_APP`:** the ball pedals, flicks and `KC_PD_LAYER` go through `pedal_layer_move()`; the ball pedals cycle `_SCROLL` → `_MOUSE` → `_MGMT`.
- **Fixes:** the mk22's `KC_PD_LAYER` (`0xBA`) cycles the pedal layer again (issue 3); `KC_KB_RECT` is sent as `_LAYER` / `_TOGGLE_KB_RECT`, which the mk22 reads (issue 4); the right half's bootmagic key is its left pedal (issue 9); `keyboard.json` passes lint, so the firmware builds (issue 1).
- **Per-half firmware:** `build.sh` builds both halves with `PEDAL_HAND` and flashes one at a time (`flash left|right`), archiving pairs.
- **Both halves:** new split RPC (`RPC_ID_USER_APP_SYNC`). **Host:** pedal slots need qmk-hid-host's `PEDAL_SLOTS` and `MS_*` keycodes (2026-12-11); with an older host the pedals still follow the profile's colour, with no pedal slots.
- **EEPROM:** no `EE_CLR` needed. Nothing saved changes; the layers aren't saved, and the RGB effects are the same.
- **Check on the pedals:** issues 2, 3, 4 and 9 list what to try. Try the app switch with USB on each foot, since the slave's ring colour comes over the new RPC.
