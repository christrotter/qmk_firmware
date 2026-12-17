# Configuring the keyboard: the factory layers, your layers, and app profiles

This guide explains how the arcboard's keys, encoders and lights are configured, where each setting lives, and what happens when something goes wrong. It assumes you know roughly what QMK is, and explains where this keyboard works differently.

## TL;DR

- **Three things, stacked:**
  - **The factory layers:** what the firmware was built with.
  - **Your layers:** the keyboard's own copy of every layer, which you edit.
  - **App profiles:** sent live for the app in front.
- **You change keys in the menu-bar app, or in `layers.json`, never in code.** A change in the app takes effect without flashing.
- **Your layers are one file, `layers.json`, kept on the keyboard.** Every Mac reads them from there, so they travel with the keyboard.
- **One Mac is the home base**, the one with the firmware repo. Its changes go into the repo's `layers.json`. Any other Mac is away: it edits the keyboard's copy, and the home base asks before taking those changes in.
- **The foot pedals share the keyboard's layers.** Each layer in `layers.json` also holds the pedals' keys and colours, edited on the same page; the host sends them to the pedals, and the pedals follow the keyboard's layer.
- **A firmware update's new defaults are merged in.** Keys you never changed take them; keys you changed keep yours.
- **If your layers are lost or damaged, the keyboard uses the factory layers.** `LAYERS_RESET` on `_MGMT` goes back to them on purpose.
- **You can't lock yourself out:**
  - the app warns before a risky change;
  - the keyboard refuses layers with no way to `_MGMT` or `QK_BOOT`;
  - safe start ignores your layers until the next power-up;
  - the reset button always reaches the bootloader.

```mermaid
flowchart TB
    subgraph Home["Home base Mac"]
        repo[("Firmware repo<br/>layers.json")]
        happ["Menu-bar app"]
    end
    subgraph Away["Away Mac"]
        aapp["Menu-bar app"]
        cache[("Copy of the<br/>keyboard's layers.json")]
    end
    subgraph KB["Keyboard"]
        profile["App profile (_APP)<br/>live, for the app in front"]
        layers["Your layers<br/>layers.json, on the flash chip<br/>and built into layers.bin"]
        factory["Factory layers<br/>compiled into the firmware<br/>and layers-factory.json"]
    end
    key(["A key press"]) --> profile
    happ -- "Save Layers" --> repo
    repo <-. "synced" .-> layers
    aapp -- "Save Layers" --> cache
    cache <-. "synced" .-> layers
    repo -- "build and flash" --> factory
    factory -- "seeds a new or reset keyboard;<br/>new defaults merged in" --> layers
    profile -- "keys the profile doesn't set" --> layers
    layers -- "if missing, damaged, made for other firmware,<br/>or skipped by safe start" --> factory
```

## Status

| Part | State |
|---|---|
| The factory layers: compiled into the firmware from `layers.json`, and written to the keyboard as `layers-factory.json` | **Works** (firmware 5.18.0) |
| Your layers: the keyboard's `layers.json`, edited in the app and synced, applied without flashing | **Works** (firmware 5.18.0 and qmk-hid-host, 2026-12-16) |
| Home base and away, the "changed while you were away" question | **Works** (checked on both Macs 2026-12-16) |
| App profiles: the `_APP` layer, changed live for the app in front | **Works** |
| `LAYERS_RESET`, Use Factory, Reset Layer, safe start | **Works** |
| A new factory layout merged into your layers | **Built**: checked when nothing needed merging; a merge with edited keys not yet seen on the keyboard |
| The keyboard refusing unsafe layers | **Built**, not yet seen on the keyboard |
| The foot pedals on the keyboard's layers: following its layer, edited in the app, sent without flashing | **Works** (pedals 1.5.0, firmware 5.19.0 and qmk-hid-host, 2026-12-17) |

The design is in [`layers-on-keyboard.md`](layers-on-keyboard.md); the file the keyboard reads, `layers.bin`, is described in [`layers-overlay.md`](layers-overlay.md).

## How stock QMK works

In stock QMK the keymap is C code. You edit it, compile it, and flash the result onto the keyboard. Changing a key means rebuilding the firmware, and the keymap and the firmware are one thing.

VIA (QMK's dynamic keymap) adds a second copy: the whole keymap is stored in the keyboard's settings memory, and an app edits that copy over USB without flashing. The compiled keymap is only used to fill that copy the first time, or after a reset. From then on the stored copy is the keymap, which has two consequences:

- A firmware update with new default keys doesn't show them. The stored copy hides them until you reset it.
- Resetting the stored copy throws away all your edits at once.

## How this keyboard works

```
   app profile (_APP)        changes with the app in front; from the Mac, kept in the keyboard's memory
          ▲
   your layers               layers.json on the keyboard's flash chip: every key, by name
          ▲
   factory layers            compiled into the firmware, from the repo's layers.json
```

**The factory layers** are the layers the firmware was built from: the repo's `keymaps/christrotter/layers.json` at the time of the build. The build turns that file into `layers.c`, which the keymap includes, and also puts a copy of it into the firmware. On the first start after a flash, the keyboard writes that copy to its flash chip as `layers-factory.json`, so any Mac can see what the keyboard was built with. Nothing you do in the app changes them; only building and flashing new firmware does.

**Your layers** are one file, `layers.json`, on the keyboard's flash chip and copied to both halves. It has the same shape as the repo's file, and holds every key, LED, dpad and encoder on every layer, by name (`MO(_NAV)`, not a number). The host on your Mac builds it into `layers.bin`, the numbers for this firmware, which the keyboard reads. A new or wiped keyboard starts with a copy of the factory layers.

Unlike VIA, a firmware update doesn't hide its new defaults. When the factory layers change, the host merges the change into your layers:

- a key you never changed takes the new default;
- a key you changed keeps your setting;
- a key you changed that the new firmware changed too keeps yours, and the app lists it, so you can take the new one with Use Factory.

**App profiles** are the `_APP` layer. While an app is in front, the host sends the keyboard that app's controls, and they sit on top of everything else. A profile only changes what it sets; the rest falls through. Profiles live in the keyboard's memory, not on its flash, so they need the host running to arrive.

### What decides a keypress

For each key press the keyboard looks at the active layers from the top down, as QMK does. On each layer it uses:

1. the app profile's setting, if it's the `_APP` layer and the profile sets this key;
2. otherwise, your layers' setting for this key;
3. otherwise (no usable `layers.bin`), the factory layers' setting.

A key that's transparent at the end of that goes on to the next layer down, as in QMK. LED colours are chosen the same way.

## Home base and away

One Mac is the **home base**: the one where you make firmware changes, with the firmware repo on it. Every other Mac is **away**. Settings has the switch ("Home base: I make firmware changes on this Mac"). The first time the app can't find the repo, the Keyboard tab asks.

| | Home base | Away |
|---|---|---|
| The layers the app shows and saves | the repo's `layers.json` | the keyboard's `layers.json`, copied to the Mac |
| Saving | into the repo file (uncommitted); the host puts it on the keyboard | onto the keyboard; not possible while it isn't connected |
| Changes made on the other Mac | asked about first, in a band across the Keyboard tab | taken as they are |
| Build & Flash | yes | dimmed |

**Only one Mac should be the home base.** Two would each write the keyboard's changes into their own repo, and the repos would drift apart. The repo's `layers.json` names its home base (`homeBase`), and so does the keyboard's copy. If you turn the switch on and another Mac is named, the Keyboard tab says so, and lets you make this Mac the home base or keep it away. The Mac that was the home base sees the change on its next sync, turns its switch off, and says so.

**Coming back to the home base** after changing keys away, the Keyboard tab says what changed ("ChrisWork changed 7 keys on NAV and MOUSE while you were away"), with three choices:

- **Bring Them In** writes them into the repo's `layers.json`, after a snapshot of the old one.
- **Keep the Repo's** puts the repo's layers back on the keyboard instead.
- **Later** leaves both as they are. Saves wait until you answer.

The repo file is only written, never committed: commit it as you would any change.

## Where everything lives

| What | Where | Survives |
|---|---|---|
| Factory layers | the firmware, built from the repo's `layers.json`; also `layers-factory.json` on the keyboard's flash chip and next to the host's config | everything except flashing different firmware |
| Your layers | `layers.json` on the keyboard's flash chip (both halves), built into `layers.bin`; on the home base, the repo's `layers.json`; away, a copy next to the host's config | unplugging, power cuts, flashing new firmware |
| The names layers use (colours, the keymap's keycodes) | `layer-names.json`, written by the firmware with `layers-factory.json` | as above |
| A backup of your layers | the sync's snapshots on your Mac, the last 5 versions, in the app's Backup History tab; the keyboard's last 5 versions of each file; the repo, under git | whatever happens to the keyboard |
| App profiles | `profiles.json` on your Mac (`~/Documents/qmk-hid-host/`), also backed up to the keyboard's flash | on the keyboard, unplugging only until the host sends them again |
| The pedals' layers | in `layers.json` with the keyboard's (`pedalKeys`, `pedalLeds`); the pedals keep the host's copy (the layer block) in each foot's eeprom, over the layers compiled into their firmware | unplugging; the host sends it again when it differs |
| Settings (brightness, haptics, palette, ...) | QMK's settings store, on the keyboard's flash chip | flashing; cleared by `EE_CLR` or bootmagic |

The keyboard carries your layers, the factory layers and a backup of your profiles, so plugging it into another Mac with the host installed brings your setup with it.

## Everyday tasks

### Change a key or a colour on a layer

Open the menu-bar app's Keyboard tab and pick the layer. Then click the key, dpad or encoder (or Tab to it and press Return), and choose what it does: search for a keycode, press Record and press the shortcut, or choose Transparent. You can also pick its LED colour; an encoder has three, as in an app profile: its own, and one for each way it turns.

Your changes stay unsaved, marked • on the layer's row, until you press Save Layers (⌘S). ⌘Z undoes. Save writes `layers.json` (the repo's at home base, the keyboard's away), the host puts it on the keyboard and builds `layers.bin`, and the keyboard uses it at once (once every key is up), with no build or flash. The bar under the board says what the keyboard did with it ("On the keyboard: 3 changes from the factory layout"). Keys that differ from the factory layers have a dot.

### Change a foot pedal

On a base layer the pedals are drawn under the keyboard. Click a pedal and set it as you would a key: its keycode (QMK's, or the pedals' own few; not the keyboard's custom keycodes, which mean nothing to the pedals) and its LED. A transparent pedal shows the layer below's, faint. Save Layers saves them with the keyboard's, and the host sends the pedals their layers within a few seconds; the bar under the board adds the pedals' state ("The pedals: on both feet"). The pedals' four indicator lights take the layer's colour.

The pedals follow the keyboard's layer (not its automouse layer), and a layer key on a pedal changes the keyboard's: holding a ball pedal turns on `_MGMT`. Without the keyboard or the host for 5 s they go back to their own layer state, from `_QWERTY`. An app profile's pedal slots still apply over all of it.

If the pedals' layers go wrong, hold the right pedal of the foot with the USB cable while plugging it in: the pedals use the layers compiled into their firmware until the next power-up. The pedals' firmware is built from the same `layers.json` (the pedals' `build.sh`), so at home base a saved pedal change reaches the next pedal build too. The design is in the pedals' [`layers-on-pedals.md`](../arcpedals_mk2/layers-on-pedals.md).

### Change keys without the app

Edit the repo's `layers.json` by hand (`gen-layers.py --format` tidies it), build and flash. If the keyboard's layers were still the old factory layers, untouched, it takes the new ones straight away, with or without a host. If you'd changed them, the next host to see the keyboard merges the new defaults in, as above.

### Set what keys do in one app

Pick an app profile in the Keyboard tab (or add one with `+`), and set its keys. Saving updates the keyboard the next time that app comes to the front.

### Put one key, a layer, or everything back to the factory layers

In the key's editor, Use Factory (beside a keycode or the LED) puts that key back. Reset Layer, in the bar under the board, does the same for the whole layer. Either is an unsaved change until Save Layers.

For everything at once, press `LAYERS_RESET` on `_MGMT` (the left half's top row, third key, next to `QK_BOOT`). The keyboard deletes its `layers.json` and goes back to the factory layers. Away, that's the new layout. At home base the Keyboard tab asks, as for changes made away: Bring Them In copies the reset into the repo's file, and Keep the Repo's puts the repo's layers back.

### Make your layers the new factory layers

At home base your layers are the repo's `layers.json`, which is what the firmware is built from. Commit it, with the firmware's `VERSION` and `release.md` updated, then build and flash.

### Move the keyboard to another Mac

Install the host on the new Mac and plug in the keyboard. Your layers are already on the keyboard, and the host pulls your profiles from it. The app asks whether you'll make firmware changes there; answer no, and it uses the keyboard's layers.

### Update the firmware

Use the app's Build & Flash tab on the home base, or `build.sh flash`, or double-tap the reset button and copy the `.uf2` file. Flashing changes the factory layers. Your layers stay, with the new defaults merged in where you hadn't changed a key. If the new firmware changes the layer list or the keyboard's own keycodes, the host rebuilds `layers.bin` for it when the keyboard connects (see "The firmware changed under your layers" below).

## When something goes wrong

The rule behind all of this: **the factory layers are always there, and nothing you can do from the app removes them.** At worst a mistake costs you your layers for a while, never a working keyboard. The worst case is pressing a reset button.

### Your layers are wiped

On purpose (`LAYERS_RESET`) or not, the keyboard goes back to the factory layers straight away, with no reboot. At home base, Keep the Repo's puts them back. To get an older version back, restore `layers.json` from the app's Backup History tab, or from the repo's git history.

### A file is damaged

The flash chip's filesystem writes a new copy of a file and only switches to it once it's complete, so a cable pulled mid-save leaves the old copy in place. That was tested on this keyboard for the profile backups. If `layers.bin` is still damaged, its checksum fails and the keyboard ignores it, using the factory layers. The host sees this and sends it once more.

### The firmware changed under your layers

`layers.bin` is made for one firmware: its layers, its key positions and its custom keycodes, which it records as a hash. If you flash firmware that numbers things differently, the keyboard ignores it and uses the factory layers, rather than putting your keys on the wrong layer. Your layers themselves are by name, so when the keyboard connects the host builds `layers.bin` for the new firmware and sends it. A setting that no longer has anywhere to go, such as a key on a layer that was removed, is left out and reported in the app rather than dropped silently.

`layers.bin` also records which `layers.json` it was built from. If the two don't match (the file changed and the host hasn't rebuilt yet), the keyboard uses the factory layers until it has.

### Layers that lock you out

Some keys are how you get back in: the one that reaches `_MGMT` (with `QK_BOOT`, `EE_CLR`, `LAYERS_RESET` and the config screen), and `QK_BOOT` itself. Three things stand between you and losing them:

1. **The app warns** in the key's editor before you change one of them. If a save would leave no `QK_BOOT` or no way to `_MGMT`, it refuses once and saves only if you press Save again.
2. **The keyboard checks too**: it refuses a `layers.bin` that removes every way to `QK_BOOT` and `_MGMT`, whatever sent it, and the app says so.
3. **Safe start**: hold the USB half's second thumb key (the one after Backspace on the left half, after Space on the right, going round the trackball) while plugging in, and the keyboard runs the factory layers until it's next plugged in. You can then fix the key in the app, Reset Layer, or press `LAYERS_RESET`. The other half's LEDs still show your layers' colours meanwhile. It isn't the bootmagic key, which does something else (below).

### The keyboard won't respond, or you need the bootloader

These work whatever your layers are, because they don't go through the keymap:

| How | What it does |
|---|---|
| `QK_BOOT`, on `_MGMT` | enters the bootloader, ready to flash |
| Bootmagic: hold the USB half's first thumb key (Backspace on the left half, Space on the right) while plugging in | **clears the keyboard's settings** (brightness, haptics, palette, ...) and enters the bootloader. It doesn't clear your layers or profiles |
| Double-tap the reset button (onboard or remote) | enters the bootloader (tinyuf2) |
| The reset button once | restarts the keyboard |

From the bootloader, `build.sh flash` (or copying the `.uf2` file to the drive that appears) puts firmware on. Neither the settings nor your layers are needed to get there.

### The two halves disagree

Keys are worked out on the USB half only, so what you type is always right. The other half draws its own LEDs, so for a moment after a change its LEDs can show the old layers. The keyboard copies the new files across within a few seconds, and both halves show the same version.

### The host isn't running

Your layers live on the keyboard and don't need the host. They start about 5 seconds after plugging in, once the keyboard's flash chip is ready; until then the keys are the factory layers. A change to `layers.json` does need the host, to build `layers.bin`. App profiles need it too: the last one sent stays on until the keyboard is unplugged or another arrives, and after unplugging, `_APP` is empty until the host sends one again. The `APPSENSE` cell on the keyboard's screen shows whether the host is connected.

### You edited on two Macs

Changes to different keys merge. The same key changed differently on two Macs is a question for you, as for profiles. If the home base hasn't seen the keyboard since you changed keys away, it asks before taking them in (above).

### The flash chip fails

If the chip stops working, the keyboard can't read your layers, profile backups or settings, and runs on the factory layers and its compiled settings. The config screen (`UI_CONFIG` on `_MGMT`) shows the chip's health. Your layers are still in the repo at home base and in the copy on each away Mac, and your profiles on your Mac.

## Backups

Your Mac keeps a copy of your layers and your profiles, with the last 5 versions of each, in the app's Backup History tab. The keyboard keeps the last 5 versions of each file it holds. At home base, the repo keeps your layers under git. Between them, losing the keyboard, its flash chip or a Mac loses nothing that can't be put back.

## Summary

| | Stock QMK | VIA | This keyboard |
|---|---|---|---|
| Change a key | edit C, build, flash | in an app, at once | in an app (or `layers.json`), at once |
| Where edits live | in the firmware | a full keymap copy on the keyboard | the whole layer file, on the keyboard, in the repo and on each Mac |
| New firmware defaults | appear | hidden until the copy is reset | merged in, except where you've changed the key |
| Wiping your edits | n/a | back to the compiled keymap | `LAYERS_RESET`: back to the factory layers, at once |
| Damaged or mismatched edits | n/a | can leave a confusing keymap | ignored; factory layers used |
| Per-app keys | no | no | app profiles |
| Several computers | n/a | the keyboard's copy | one home base keeps the repo; away Macs edit the keyboard's copy |
| Locking yourself out | possible | possible | warned in the app, refused by the keyboard, safe start |
