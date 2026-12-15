# Configuring the keyboard: factory defaults, your configuration, and app profiles

This guide explains how the arcboard's keys, encoders and lights are configured, where each setting lives, and what happens when something goes wrong. It assumes you know roughly what QMK is, and explains where this keyboard works differently.

## TL;DR

- **Three layers of configuration, stacked:**
  - **Factory defaults:** compiled into the firmware.
  - **Your configuration:** your edits, stored on the keyboard.
  - **App profiles:** sent live for the app in front.
- **You change keys in the menu-bar app, not in code.** Your configuration takes effect without flashing (firmware 5.11.0).
- **Your configuration holds only what you changed.** Every other key falls through to the factory default, so a firmware update's new defaults still show up.
- **If your configuration is lost, damaged or doesn't fit the firmware, the keyboard uses the factory defaults.** Your Mac keeps a backup to put it back.
- **You can't lock yourself out:**
  - the app warns before a risky change;
  - the keyboard refuses a configuration with no way to `_MGMT` or `QK_BOOT`;
  - safe start ignores your configuration until the next power-up;
  - the reset button always reaches the bootloader.

```mermaid
flowchart TB
    subgraph Mac["Your Mac"]
        app["Menu-bar app<br/>edit keys, LEDs, app profiles"]
        backup[("Backup<br/>last 5 versions")]
        repo[("Firmware repo<br/>layers.json")]
    end
    subgraph KB["Keyboard"]
        profile["App profile (_APP)<br/>live, for the app in front<br/>needs the host running"]
        overlay["Your configuration<br/>only the keys you changed<br/>on the keyboard's flash chip"]
        factory["Factory defaults<br/>compiled into the firmware<br/>always there"]
    end
    key(["A key press"]) --> profile
    app -- "an app comes to the front" --> profile
    app -- "Save Layers" --> overlay
    overlay <-. "synced" .-> backup
    repo -- "build and flash" --> factory
    profile -- "keys the profile doesn't set" --> overlay
    overlay -- "keys you didn't change, or all of them if your configuration<br/>is wiped, damaged, made for other firmware, or skipped by safe start" --> factory
```

## Status

| Part | State |
|---|---|
| Factory defaults: the layers compiled into the firmware, from `layers.json` | **Works** |
| App profiles: the `_APP` layer, changed live for the app in front | **Works** |
| Your configuration: edits made in the menu-bar app, stored on the keyboard, applied without flashing | **Works** (firmware 5.11.0 and qmk-hid-host, 2026-12-12) |
| Use Factory, Reset Layer, safe start | **Works** |
| The keyboard refusing an unsafe configuration | **Built**, not yet seen on the keyboard |
| Reset everything in one go, falling back to an older copy on the keyboard, promoting your configuration to the factory defaults from the app | **Not built**; see below for what to do meanwhile |

The design and file formats are in [`layers-overlay.md`](layers-overlay.md).

## How stock QMK works

In stock QMK the keymap is C code. You edit it, compile it, and flash the result onto the keyboard. Changing a key means rebuilding the firmware, and the keymap and the firmware are one thing.

VIA (QMK's dynamic keymap) adds a second copy: the whole keymap is stored in the keyboard's settings memory, and an app edits that copy over USB without flashing. The compiled keymap is only used to fill that copy the first time, or after a reset. From then on the stored copy is the keymap, which has two consequences:

- A firmware update with new default keys doesn't show them. The stored copy hides them until you reset it.
- Resetting the stored copy throws away all your edits at once.

## How this keyboard works: three layers of configuration

This keyboard keeps three things apart, stacked one on top of the next:

```
   app profile (_APP)        changes with the app in front; from the Mac, kept in the keyboard's memory
          ▲
   your configuration        your edits, stored on the keyboard's flash chip
          ▲
   factory defaults          compiled into the firmware, from layers.json
```

**Factory defaults** are the layers compiled into the firmware: every key, LED, dpad and encoder on every layer. Their source is `layers.json` in the firmware repo (`keymaps/christrotter/layers.json`). The build turns it into `layers.c`, which the keymap includes. They're always there, can't be damaged by anything you do in the app, and change only when you build and flash new firmware. A wiped keyboard starts from them.

**Your configuration** is the edits you make in the menu-bar app, stored on the keyboard's own flash chip. It's an overlay, not a copy: it holds only the keys and LEDs you've changed, and every other key falls through to the factory default. This is the main difference from VIA:

- A firmware update that changes a default you never touched shows up straight away.
- A key you did change keeps your setting.
- Deleting your configuration returns the keyboard to the factory defaults, and nothing is lost that you can't get back (see "Backups" below).

**App profiles** are the `_APP` layer. While an app is in front, the host on your Mac sends the keyboard that app's controls, and they sit on top of everything else. Like the overlay, a profile only changes what it sets; the rest falls through. Profiles live in the keyboard's memory, not on its flash, so they need the host running to arrive.

### What decides a keypress

For each key press the keyboard looks at the active layers from the top down, as QMK does. On each layer it uses:

1. the app profile's setting, if it's the `_APP` layer and the profile sets this key;
2. otherwise, your configuration for this key on this layer, if you've changed it;
3. otherwise, the factory default.

A key that's transparent at the end of that goes on to the next layer down, as in QMK. LED colours are chosen the same way.

## Where everything lives

| What | Where | Survives |
|---|---|---|
| Factory defaults | the firmware on the keyboard, built from `layers.json` in the firmware repo | everything except flashing different firmware |
| Your configuration | `layers-overlay.json` on your Mac, next to the host's config, and on the keyboard's flash chip as that file and `layers.bin`, the version built for its firmware, copied to both halves | unplugging, power cuts, flashing new firmware |
| A backup of your configuration | the sync's snapshots on your Mac, the last 5 versions, in the app's Backup History tab | whatever happens to the keyboard |
| App profiles | `profiles.json` on your Mac (`~/Documents/qmk-hid-host/`), also backed up to the keyboard's flash | on the keyboard, unplugging only until the host sends them again |
| Settings (brightness, haptics, palette, ...) | QMK's settings store, on the keyboard's flash chip | flashing; cleared by `EE_CLR` or bootmagic |

The keyboard carries both your configuration and a backup of your profiles, so plugging it into another Mac with the host installed brings your setup with it.

## Everyday tasks

### Change a key or a colour on a layer

Open the menu-bar app's Keyboard tab and pick the layer. Then click the key, dpad or encoder (or Tab to it and press Return), and choose what it does: search for a keycode, press Record and press the shortcut, or choose Transparent. You can also pick its LED colour; an encoder has three, as in an app profile: its own, and one for each way it turns (firmware 5.17.0 or later).

Your changes stay unsaved, marked • on the layer's tab, until you press Save Layers (⌘S). ⌘Z undoes. Save writes your configuration, the host builds it for the keyboard and sends it, and the keyboard uses it at once (once every key is up), with no build or flash. The bar under the board says what the keyboard did with it ("On the keyboard: 3 changes from the factory layout"). Keys you've changed from the factory layout have a dot.

Editing needs the firmware repo on that Mac (Settings), since the app reads the factory layout and the colour names from it. Your configuration still works, and travels with the keyboard, on a Mac without it.

### Set what keys do in one app

Pick APP in the Keyboard tab, choose the app's profile (or add one with `+`), and set its keys. Saving updates the keyboard the next time that app comes to the front. This works today.

### Put one key, a layer, or everything back to the factory default

In the key's editor, Use Factory (beside a keycode or the LED) puts that key back. Reset Layer, in the bar under the board, does the same for the whole layer. Either is an unsaved change until Save Layers. There's no single button for everything yet: Reset Layer on each layer that has dots, then save. Resetting only deletes your edits; the factory defaults are always there underneath.

### Make your configuration the new factory defaults

Your configuration is personal and portable. The factory defaults are what the firmware ships with. The app can't promote one to the other yet (it belongs with Build & Flash, since it only works with a flash in between). By hand, on the Mac that holds the firmware repo:

1. Copy your changes into `layers.json` (`layers-overlay.json` names each cell by its row and column there), and run `gen-layers.py`.
2. Commit them, with the firmware's `VERSION` and `release.md` updated.
3. Build and flash.
4. Then, in the app, Reset Layer on each layer with dots and save: your configuration now matches the defaults, so it can go.

Don't save layer changes between steps 1 and 3: the app compares against the repo's `layers.json`, so it would drop changes the keyboard's old firmware still needs.

### Move the keyboard to another Mac

Install the host on the new Mac and plug in the keyboard. Your configuration is already on the keyboard, and the host pulls your profiles from it. Nothing has to be copied by hand.

### Update the firmware

Flash as usual: `build.sh flash`, or double-tap the reset button and copy the `.uf2` file. Flashing replaces the factory defaults but doesn't touch your configuration, which goes on applying on top of the new defaults. If the new firmware changes the keyboard's layout or layer list in a way the old configuration can't fit, see "The firmware changed under your configuration" below.

## When something goes wrong

The rule behind all of this: **the factory defaults are always there, and nothing you can do from the app removes them.** At worst a mistake costs you your configuration for a while, never a working keyboard. The worst case is pressing a reset button.

### Your configuration is wiped

On purpose (Reset Layer) or not, the keyboard goes back to the factory defaults straight away, with no reboot. If only the keyboard lost it, the host sends it again from your Mac. To get an older version back, restore `layers-overlay.json` from the app's Backup History tab, or rebuild it in the editor.

### The configuration file is damaged

The flash chip's filesystem writes a new copy of a file and only switches to it once it's complete, so a cable pulled mid-save leaves the old copy in place. That was tested on this keyboard for the profile backups. If a file is still damaged, its checksum fails and the keyboard ignores it, using the factory defaults. The host sees this and sends your configuration once more.

### The firmware changed under your configuration

A configuration is made for one firmware: its layers, its key positions and its custom keycodes. The copy the keyboard reads (`layers.bin`) records which numbering it was built for: a hash of the layers, the custom keycodes and QMK's keycode ranges. If you flash firmware that numbers things differently, the keyboard ignores it and uses the factory defaults, rather than putting your keys on the wrong layer. A reflash that changes none of those keeps it working, host or no host. Your configuration itself is by name (`MO(_NAV)`, not a number), so when the keyboard connects the host rebuilds it for the new firmware and sends it again. A setting that no longer has anywhere to go, such as a key on a layer that was removed, is left out and reported in the app rather than dropped silently.

### A configuration locks you out

Some keys are how you get back in: the one that reaches `_MGMT` (with `QK_BOOT`, `EE_CLR` and the config screen), and `QK_BOOT` itself. Three things stand between you and losing them:

1. **The app warns** in the key's editor before you change one of them. If a save would leave no `QK_BOOT` or no way to `_MGMT`, it refuses once and saves only if you press Save again. This works today.
2. **The keyboard checks too**: it refuses a configuration that removes every way to `QK_BOOT` and `_MGMT`, whatever sent it, and the app says so.
3. **Safe start**: hold the USB half's second thumb key (the one after Backspace on the left half, after Space on the right, going round the trackball) while plugging in, and the keyboard runs the factory defaults until it's next plugged in, ignoring your configuration. You can then fix the key in the app, or Reset Layer. The other half's LEDs still show your configuration's colours meanwhile. It isn't the bootmagic key, which does something else (below).

### The keyboard won't respond, or you need the bootloader

These work whatever your configuration is, because they don't go through the keymap:

| How | What it does |
|---|---|
| `QK_BOOT`, on `_MGMT` | enters the bootloader, ready to flash |
| Bootmagic: hold the USB half's first thumb key (Backspace on the left half, Space on the right) while plugging in | **clears the keyboard's settings** (brightness, haptics, palette, ...) and enters the bootloader. It doesn't clear your configuration or profiles |
| Double-tap the reset button (onboard or remote) | enters the bootloader (tinyuf2) |
| The reset button once | restarts the keyboard |

From the bootloader, `build.sh flash` (or copying the `.uf2` file to the drive that appears) puts firmware on. Neither the settings nor your configuration are needed to get there.

### The two halves disagree

Keys are worked out on the USB half only, so what you type is always right. The other half draws its own LEDs, so for a moment after a change its LEDs can show the old configuration. The keyboard copies the new one across within a few seconds, as it does for the profile backups, and both halves show the same version.

### The host isn't running

Your configuration lives on the keyboard and doesn't need the host. It starts about 5 seconds after plugging in, once the keyboard's flash chip is ready; until then the keys are the factory defaults. App profiles do: the last one sent stays on until the keyboard is unplugged or another arrives, and after unplugging, `_APP` is empty until the host sends one again. The `APPSENSE` cell on the keyboard's screen shows whether the host is connected.

### You edited on two Macs

Profile changes made on two Macs are merged, and the app asks only when the same profile changed on both. Your configuration works the same way, per key: changes to different keys merge, and the same key changed on both Macs is a question for you.

### The flash chip fails

If the chip stops working, the keyboard can't read your configuration, profile backups or settings, and runs on the factory defaults and its compiled settings. The config screen (`UI_CONFIG` on `_MGMT`) shows the chip's health. Your configuration and profiles are still on your Mac.

## Backups

Your Mac keeps a copy of your configuration and your profiles, with the last 5 versions of each, in the app's Backup History tab. The firmware repo keeps the factory defaults under git. Between them, losing the keyboard, its flash chip or a Mac loses nothing that can't be put back.

## Summary

| | Stock QMK | VIA | This keyboard |
|---|---|---|---|
| Change a key | edit C, build, flash | in an app, at once | in an app, at once |
| Where edits live | in the firmware | a full keymap copy on the keyboard | only your changes, on the keyboard, backed up on your Mac |
| New firmware defaults | appear | hidden until the copy is reset | appear, except where you've changed the key |
| Wiping your edits | n/a | back to the compiled keymap | back to the factory defaults, at once |
| Damaged or mismatched edits | n/a | can leave a confusing keymap | ignored; factory defaults used |
| Per-app keys | no | no | app profiles |
| Locking yourself out | possible | possible | warned in the app, refused by the keyboard, safe start |
