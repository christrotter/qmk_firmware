# Releases

Firmware versions for the mk22, newest first. The version is in `VERSION`, shown on the startup, flashing and config screens as `v<version>+<git hash>`, the hash cut to its first 6 digits (`git show <hash>` finds the commit; uncommitted changes aren't shown).

Everything before 2.7.0 was worked out afterwards from git history on 2026-12-08. The screen only ever said `v1.0`, from the UI rework on 2026-11-29. Each version is a range of commits ending at the commit named, so any of them can be tagged later (as `mk22-v<version>`, since this fork already carries upstream tags like `v4.0`).

## What the numbers mean

A keyboard has no API, so semver is judged by what else has to change for the new firmware to work:

- **major**: something outside this firmware has to change in step: qmk-hid-host or wled-pipeline (an existing HID packet changes meaning), the PCB or loom, or saved EEPROM settings get reset or read differently.
- **minor**: a new feature, or a visible change in behaviour, that works with the current host, hardware and saved settings. A new HID packet the old host ignores is minor.
- **patch**: bug fixes, tuning values, cosmetic tweaks.
- no version: docs, tooling and `claude-tools/` changes that don't change the firmware.
- **0.x**: bring-up, before the firmware was a daily driver and called itself v1.0.

Two flags are separate from the number:

- **both halves**: a synced struct, RPC or serial setting changed, so a half on the older version won't talk to the new one. Flash both. (The same build goes on both halves anyway; the flag says when skipping one breaks the link rather than just leaving it behind.)
- **host**: needs a qmk-hid-host (or wled-pipeline) update to get the feature. Breaking host changes are major; this flag on a minor means the feature just doesn't show up until the host is updated.

To cut a release: `claude-tools/bump-version.sh major|minor|patch`, add its section here, commit both with the change.

## Summary

| Version | Date | Last commit | Kind | Both halves | Host | Headline |
|---|---|---|---|---|---|---|
| 6.17.0 | 2027-01-01 | an lra's timing | minor | yes | yes | four more values for lra haptic motors, set in Arc Host: drive, sample, blanking and dissipation time |
| 6.16.0 | 2027-01-01 | keys a day | minor | no | yes | the keyboard says how many keys were pressed, never which, and Arc Host keeps that by day |
| 6.15.0 | 2027-01-01 | a speed for scrolling | minor | no | yes | each trackball has a speed as a pointer and one for scrolling, on each layer, set in Arc Host; drag-scroll uses it too |
| 6.14.0 | 2027-01-01 | usb belongs on the right | minor | no | no | with the cable in the left half, its screen says for 20 s after the start that usb is best in the right one |
| 6.13.0 | 2027-01-01 | where it stopped | minor | no | no | a keyboard whose main loop stops says so in Arc Host's log, with where in the program, while it's still stopped; for issue 49 |
| 6.12.0 | 2026-12-30 | a demo to test the leds | minor | yes | yes | a second demo, a rainbow that runs from left to right over every led of both halves; the first demo shows every effect again, where since 6.0 it had only those on the board's layers; and a demo wakes a keyboard that's asleep |
| 6.11.0 | 2026-12-29 | the mouse fin's colour | minor | no | no | the mouse fin has the mouse layer's own colour, set in Arc Host, where it was always blue |
| 6.10.0 | 2026-12-27 | a quick check of the halves | minor | no | no | the check each minute that both halves have the same files compares one checksum, where it listed every file and held the scan rate down for ~20 s |
| 6.9.0 | 2026-12-27 | the other half in 10 s | minor | no | yes | the half with USB writes the other one from its own program flash, through a fast loader in the other half's ram: 14 s, measured, where it took 34 s to put the build on the keyboard and 80 s to write it. What goes wrong on the way is in Arc Host's log |
| 6.8.0 | 2026-12-27 | one colour after the volume | minor | yes | yes | the leds that the volume doesn't reach can be one colour, such as white, or off, in place of their own colours dimmed; set in Arc Host |
| 6.7.0 | 2026-12-27 | the volume is an animation | minor | yes | yes | the volume on an encoder is one of its animations, a VU meter in green, yellow and red, with colours and brightness that Arc Host sets, in place of the box and the firmware's own colours |
| 6.6.0 | 2026-12-27 | recording the trackballs | minor | yes | yes | the keyboard can send how its balls move and when a mouse button is pressed, for Arc Host to record; off until it's set there |
| 6.5.1 | 2026-12-27 | the volume from left to right | patch | yes | | the volume's bar on a ring starts at the left, where it started at the right, and its white is half as bright again |
| 6.5.0 | 2026-12-27 | encoders show the volume | minor | yes | yes | an encoder that turns the computer's volume up and down can show it on its leds, as a bar; off until it's ticked in Arc Host |
| 6.4.0 | 2026-12-27 | falling asleep led by led | minor | no | yes | the sleep sparkle replaces the normal lighting led by led over 10 s, each cross-fading, and waking fades it back in over 2 s; the pedals (2.2.0) and WLED take the same time |
| 6.3.1 | 2026-12-26 | no false faults in the log | patch | yes | | the self-test doesn't print a half that hasn't checked itself yet, and says that the haptic driver's calibration is stopped on purpose |
| 6.3.0 | 2026-12-26 | the motors' values | minor | yes | yes | a haptic motor's voltages and the like are settings of the keyboard, set and tried out in Arc Host without a restart |
| 6.2.0 | 2026-12-26 | what the chips say | minor | yes | yes | each half's haptic driver, trackball sensor and flash chip say what they know about themselves in the console, and so in Arc Host's log |
| 6.1.0 | 2026-12-26 | which side a half is | minor | yes | yes | two halves whose switches say the same side get a red band that says so, and the input test names a switch on the wrong side |
| 6.0.0 | 2026-12-26 | one kind of layer | major | yes | yes | every layer, the app's too, is kept, sent and looked up the same way, with a file each on the keyboard (`layer-files.md`); needs Arc Host from its phase 7 |
| 5.50.0 | 2026-12-26 | the haptic motor is a setting | minor | yes | yes | the kind of haptic motor, lra or erm, is saved on the keyboard and set in Arc Host with the other haptics, so one build fits every board; lra until it's set |
| 5.49.0 | 2026-12-26 | haptics with erm motors | minor | no | no | `HAPTIC_MOTOR=erm ./build.sh build` makes a build for a board whose haptic motors are erms; without it, the build is for lras as before |
| 5.48.1 | 2026-12-24 | the split watchdog after a link flash | patch | no | no | after a link flash the half on USB pings the reflashed half again, which otherwise reset itself 3 s after every boot, over and over (issue 45) |
| 5.48.0 | 2026-12-24 | the board id | minor | no | yes | `_FIRMWARE` `FW_UID` (`0x0B`): the half on USB gives both halves' chip ids and which is the left, so the host keys a board by its left half's id and moving the cable keeps the same board (multiple-boards.md, phase 2); `_IDENT` byte 4 at 2 |
| 5.47.0 | 2026-12-24 | input test: success sounds, first boot, new map | minor | yes | no | `THIS HALF / INPUTS OK` and a short major trill when a half's inputs are all in, `ALL / INPUTS OK` and a duet twice as long when both are; starts by itself on a board's first boot too; the map's title and footer centred and the counter gone, thicker paddles, the ball a circle with four arcs inside, in the thumbs' arc, the encoders as split thick arcs |
| 5.46.0 | 2026-12-24 | the input test | minor | yes | no | every key, encoder direction and ball direction lights on a map on its own half's screen, with input to the Mac off; from DIAG (`INPUTS`, right) and by itself after a factory wipe; quit by holding any key 3 s; every input on the qmk console (input-test.md, phase 2) |
| 5.45.0 | 2026-12-24 | glitch counters | minor | no | no | the config screen's DIAG tab counts since boot each time the normal panel was swapped out (`GLITCH`: no-connection panel, flash-run stripes, mismatch band, self-test band) and shows the longest wait for the other half (`LINK GAP`), to find the slave's screen flicker (issue 44) |
| 5.44.0 | 2026-12-23 | the self-test | minor | yes | no | each half checks its trackball sensor, haptic driver, SPI flash, split link and stuck keys at boot and from the config screen's DIAG tab (`SELFTEST`, right to run again); a red band at boot when one fails; both halves' results on the qmk console (input-test.md, phase 1) |
| 5.43.0 | 2026-12-22 | the factory wipe takes both halves | minor | yes | yes | the factory wipe also wipes the other half over the split link, and wipes neither unless the other half says it will (`[10]` 0 both, 1 this half only; statuses 4 no answer, 5 the other half doesn't wipe), since otherwise the other half's files copy back; INFO's wipe flags for either half; `_IDENT` byte 6 at 3 |
| 5.42.0 | 2026-12-22 | the factory wipe | minor | no | yes | `_FIRMWARE` `FW_FACTORY_WIPE` (`0x0A`, key `WIPE`): the USB half resets and, early in the next boot, erases its settings block and littlefs's superblocks, then boots as a factory-new half does (default settings, a fresh file system, the factory layers seeded, boot 1); INFO's flags 32 wiped, 64 the wipe failed; `_IDENT` byte 6 at 2 (bootloader.md, step 3) |
| 5.41.0 | 2026-12-22 | the config screen tells boards apart | minor | yes | yes | the config screen's GENERAL tab shows this half's USB serial (the chip id the host lists), which half it is and whether it has USB, and whether the host uses this board; its old lines are a new DIAG tab. The appsense cell shows INACTIVE in medium blue while the host sends `_INACTIVE` (`0x18`): it sees this board but another is the active one (multiple-boards.md); `_IDENT` byte 19 |
| 5.40.0 | 2026-12-21 | the pedals sleep with the keyboard | minor | no | no | `_LAYER_STATE` says when the keyboard sleeps, with its sparkle palette, so the pedals (1.7.0) twinkle with it; sent at once on sleeping and waking; `_IDENT` byte 15 at 3 |
| 5.39.0 | 2026-12-21 | haptics per app profile | minor | no | yes | an app profile's key, encoder turn and the profile itself can set a haptic as a layer does, read at `_APP`'s place in the walk (trackball-and-haptics.md, T3): profile entry type 7 on a key or encoder direction slot and slot `0xFD`; `_IDENT` profiles 8 |
| 5.38.0 | 2026-12-21 | haptics per layer and per key | minor | no | yes | a layer, a key and an encoder turn can set its haptic effect and when it buzzes (press, release, both), falling through the layers to the global settings (trackball-and-haptics.md, T2): `layers.json`'s `haptic`, `haptics` and `encoderHaptics`, compiled into `layers.c` or from `layers.bin` entry kinds 14-16; a global when in the user settings (`haptic_when`); the app's preview over `_HAPTIC` (`0x17`); the `NO_HAPTIC_*` groups gone; `_IDENT` layers 13, byte 18 |
| 5.37.0 | 2026-12-20 | trackball per app profile | minor | no | yes | an app profile can set the trackballs as a layer does, at `_APP`'s place in the layer walk (trackball-and-haptics.md, T3): profile entry type 6 on slot `0xFC`; `_IDENT` profiles 7. A profile without one behaves as before. Also: a link flash reports what the other half sent while it synced (`rom_link.c`'s `flash_report_capture`, `_FIRMWARE` `0x08` progress step 10; issue 42), and its sync sends one 0x7f per 50 ms however much junk the line delivers (issue 42) |
| 5.36.0 | 2026-12-20 | trackball per layer | minor | no | yes | a layer can set each trackball's mode (pointer, scroll, off), CPI, scroll divisor and axes, and the automouse (on, timeout), falling through the layer stack to the keyboard's own settings (trackball-and-haptics.md, T1): `layers.json`'s `trackball`, compiled in or from `layers.bin` (entry kind 13); `_IDENT` layers 12. Nothing set behaves as before |
| 5.35.0 | 2026-12-20 | the pedals in step | minor | no | yes | `_LAYER_STATE` carries the keyboard's clock and the demo's preset, so the pedals animate in step with it (led-animations.md R6); sent at once when a demo starts, steps on or ends; `_IDENT` byte 15 (layer state) 2 |
| 5.34.0 | 2026-12-20 | demo mode | minor | yes | yes | demo mode (led-animations.md R5): from the host's `_DEMO` packet every key, dpad and encoder led, the layer fin and WLED run each of the board's presets in turn until a key is pressed; the ui sync carries it to the other half; `_IDENT` byte 17 |
| 5.33.0 | 2026-12-20 | encoder animations | minor | yes | yes | the encoders' still colour can animate and a turn can show as a meter that fills with turn speed (led-animations.md R4), per layer (entry kinds 9 sub 2 and 12) and per app profile (entry types 4 and 5 on the encoder's led slot); `_IDENT` layers 11, profiles 6 |
| 5.32.0 | 2026-12-20 | app profile animations | minor | yes | yes | an app profile can animate its slots and itself (led-animations.md R3), as a layer does: entry types 2-4 on the push, `_APP`'s leds, fall-through keys, fin and WLED; the key colours' split rpc carries them to the other half; `_IDENT` profiles 5 |
| 5.31.0 | 2026-12-20 | layer animations | minor | no | yes | a layer can have its own animation (led-animations.md R2), on the leds that fall through it to a lower layer (construction as moving stripes), its fin and WLED's layer segment, by its targets; entry kind 11, `_WLED` carries it; `_IDENT` layers 10 |
| 5.30.0 | 2026-12-20 | led animations | minor | no | yes | key and dpad leds can animate (led-animations.md R1): breathe, pulse, blink, construction, rainbow, in step or staggered across the board, as set on the layer the colour comes from; presets from the template (1.2.0), compiled in or from `layers.bin` (entry kinds 9, 10); `_IDENT` layers 9 |
| 5.29.1 | 2026-12-20 | led positions | patch | no | no | every led has its real place in `keyboard.json`'s rgb matrix layout (led-animations.md R0), written by qmk-hid-host's `tools/led-positions.py` from its device definition; nothing reads them yet, so the keyboard looks and acts as before |
| 5.29.0 | 2026-12-20 | the wing panel in app profiles | minor | yes | yes | an app profile can set the wing panel's colours, the logo and its surround on each half (slots `0xF6`-`0xF9`), shown while `_APP` is on, as a key's colour is |
| 5.28.0 | 2026-12-20 | the wing panel by layer | minor | no | yes | the wing's led panel, the logo and its surround on each half, takes each layer's colours from `layers.json`'s `panelLeds`, compiled in or from `layers.bin` (entry kind 8), down the layer stack like a key led; nothing set is cyan and the base effect, as before |
| 5.27.4 | 2026-12-20 | DO NOT is the big word | patch | no | no | the flashing screen's big, blinking words are DO NOT, with UNPLUG THE CABLE smaller under it, instead of UNPLUG between DO NOT and THE CABLE, which at a glance read as an order to unplug |
| 5.27.3 | 2026-12-19 | template 1.1.0 | patch | no | no | built from board template arcboard-mk22 1.1.0 (the user's release test): `KC_YAY` with a GOLD led on `_QWERTY`'s top row, 4th key |
| 5.27.2 | 2026-12-19 | the defaults are a board template | patch | no | no | the image is built from `board-templates/arcboard-mk22/template.json` (board-templates.md phases 1 and 2): its factory `layers.json` names the template and version, and the keymap's colour names and the encoders' default colours are the template's, generated, not `keymap.h`'s and `config.h`'s; `layer-names.json` gains the encoders' defaults. Every key and encoder should look as before |
| 5.27.1 | 2026-12-19 | a tap / hold's tap no longer follows its hold | patch | no | no | a tap / hold held past the term (or interrupted) also sent its tap on release: qmk's tap dance calls the release callback after the dance has finished, and it decided again |
| 5.27.0 | 2026-12-18 | custom keycodes run by the keyboard | minor | no | yes (phase 3) | the keymap's keycodes are layers.json's `keycodes`: single ones generated as #defines, and text, macros and tap / holds run by the keyboard from a compiled table or `layers.bin` format 4's keycode section (custom-keycodes.md phase 2); the tapping term, one-shot timeout and hold mode (Vial or QMK permissive) are settings; `_IDENT` layers byte 7 |
| 5.26.0 | 2026-12-18 | the file thread rests | minor | yes | no | the file thread rests 0.25 ms after each 1 ms of work, so reads from 5.25.0's cache no longer hold the main loop out for 11-12 ms (qmk-hid-host issue 41) |
| 5.25.0 | 2026-12-18 | a read cache under littlefs | minor | yes | no | littlefs's small reads are answered from 8 recent 256-byte lines of the chip (2 KB) instead of a spi transfer each, to shrink a save's scan dip (qmk-hid-host issue 41); the telemetry's byte 31 is the share it answered |
| 5.24.0 | 2026-12-18 | flash reads in the telemetry | minor | yes | yes | the scan telemetry adds that second's flash reads, the bytes they read and the file thread's longest run without a switch (bytes 25-30), to tell whether littlefs's reads are what holds the main loop out during a save (qmk-hid-host issue 41) |
| 5.23.0 | 2026-12-18 | scan telemetry | minor | yes | yes | once a second, while the host's heartbeat is there, the master sends the host its scans and where the main loop's time went (`_TELEMETRY`, `0x15`): the file thread's, idle and other threads' time, the longest pass, flash pages and erases, host file packets and copy rpcs; `_IDENT` byte 16 |
| 5.22.0 | 2026-12-18 | a smaller layers.bin | minor | yes | yes | `layers.bin` format 3: only the cells that differ from the factory layers, with the factory file's crc, instead of every cell (~6.3 KB to a few hundred bytes), so the copy to the other half after a save is shorter; `_IDENT` layers byte 6 |
| 5.21.0 | 2026-12-18 | live layer edits | minor | yes | yes (phase 2, not built) | the host can send a saved layer change straight to the keyboard as a live edit (`_LAYERS` `0x03`-`0x05`), shown at once on both halves while the files catch up; `_IDENT` layers byte 5 |
| 5.20.1 | 2026-12-18 | no revert while layers.bin catches up | patch | no | no | after a layer save, a half keeps the layers it's showing until its `layers.json` and `layers.bin` match again, instead of going back to the compiled layers in between (for ~15-20 s on the other half, while the copy brings one file then the other) |
| 5.20.0 | 2026-12-17 | base layer labels and colours | minor | no | yes | each layer's label on the screens and its colour (the layer fin, wled's layer segment, the pedals' indicators) are `layers.json`'s `label` and `colour`, and the menu-bar app can change them from a base layer's page without a flash, as an app profile's |
| 5.19.0 | 2026-12-17 | the layer state for the pedals | minor | no | yes | the keyboard sends its layer state (`_LAYER_STATE`, `0x14`, without the automouse layer) for the foot pedals to follow, and does the pedals' layer keys (`_LAYER` `0x10` / `0x11`) as its own |
| 5.18.2 | 2026-12-17 | the pedals' cells in `layers.json` | patch | no | yes | `layers.json` carries the foot pedals' keys and leds per layer, for the pedals' build; the keyboard ignores them |
| 5.17.0 | 2026-12-15 | encoder leds by layer | minor | no | yes | each layer can set the ring's and the top encoders' colours, the encoder's own and one per turn direction, as app profiles can: in `layers.json` (`encoderLeds`) or from the menu-bar app's base layer editor through the layers overlay; with none set the encoders look as before |
| 5.16.0 | 2026-12-13 | construction stripes while flashing | minor | yes | yes | while the menu-bar app's Build & Flash runs a flash, from its start until the walkthrough is over, the middle panel on both halves shows yellow and black construction stripes instead of sparkle or bongocat; the host turns it on and off (`_FIRMWARE` `FW_FLASH_RUN`, `0x09`) |
| 5.15.0 | 2026-12-13 | `_IDENT` | minor | no | yes | the keyboard answers qmk-hid-host's `_IDENT` (`0x12`) with its version, which half it is, and a version for each host feature, so the host knows on connect what it can ask for instead of probing each feature |
| 5.14.2 | 2026-12-13 | the flashing bar is the whole flash | patch | no | no | the usb half's progress bar while it flashes the other half shows the whole flash (checking 0-10%, erasing 10-20%, writing 20-97%, restarting), as the menu-bar app's band does, instead of filling during the image check and sitting full |
| 5.14.1 | 2026-12-13 | flashing the other half shows its progress | patch | no | no | while the usb half flashes the other over the split link, its display shows a progress bar and what it's doing under the DO NOT UNPLUG band, the big word blinking, so it doesn't look hung; a progress packet goes to the host at once and through the image check |
| 5.14.0 | 2026-12-13 | flash the other half over the split link | minor | yes | no | the host stages an image on the usb half's spi flash and that half writes it to the other half through its rom bootloader, no cable move (`claude-tools/flash-other.swift`); the app doesn't drive it yet |
| 5.13.0 | 2026-12-13 | rom bootloader spike | minor | yes | no | the master can send the other half to its rom bootloader over the split link and talk to it (sync, chip id, a write to ram and read back, go), then bring it back; nothing in flash is written. The first step to flashing the other half without moving the cable |
| 5.12.1 | 2026-12-13 | DO NOT UNPLUG while flashing | patch | yes | no | the flashing screen is a red band like the mismatch one, DO NOT / UNPLUG / THE CABLE, the big word blinking on the other half while this one's in its bootloader |
| 5.12.0 | 2026-12-12 | build & flash, firmware side | minor | yes | yes | each half checksums its own image and the halves swap versions, so a half left on other firmware shows a blinking FIRMWARE MISMATCH band; the host can read either half's build, the settings schema and settings, write settings, reboot a half and enter the bootloader over raw hid, for the menu-bar app's Build & Flash; bootmagic no longer clears the settings; the build runs checks like a pre-commit hook |
| 5.11.0 | 2026-12-12 | the layers overlay | minor | yes | yes | layer changes made in the menu-bar app reach the keyboard without flashing: qmk-hid-host writes them to `/host/layers.bin`, which both halves read over the compiled layers; the compiled layers stay the factory defaults |
| 5.10.0 | 2026-12-12 | key colours from app profiles | minor | yes | yes | an app profile can colour any key or thumb, not only the dpads, from the board in the menu-bar app's Keyboard tab |
| 5.9.0 | 2026-12-11 | encoder colours from app profiles | minor | yes | yes | an app profile can set each encoder's own colour and its colour for each turn, from the board view's encoder popover in the menu-bar app |
| 5.8.0 | 2026-12-11 | encoder leds follow the turn | minor | | | after a step, the ring's top or bottom quarter and a top encoder's top or bottom half fade in to white (up) or red (down), hold 300 ms from the last step and fade back |
| 5.7.1 | 2026-12-11 | issue 35, chip selects at boot | patch | | | the trackball's and display's chip selects are driven high before the boot read of the settings, so neither can answer over it |
| 5.7.0 | 2026-12-11 | meeting keys breathe | minor | | | in a meeting, the meeting keys' red and green breathe, dipping 30% and back every 2 s; idle white stays steady |
| 5.6.0 | 2026-12-11 | adds `_PALETTE` | minor | | yes | the master sends the sparkle palette to qmk-hid-host (`_PALETTE`, `0x0F`), so the menu-bar app can take its colours |
| 5.5.0 | 2026-12-10 | meeting keys dim white | minor | | | with no meeting (or no host), the meeting keys show dim white instead of dark |
| 5.4.1 | 2026-12-10 | meeting key leds | patch | | | the meeting keys' leds light: they were looked up through `g_led_config.matrix_co`, which is empty on this board, so they never showed the state |
| 5.4.0 | 2026-12-10 | meeting keys | minor | yes | yes | `MTG_MIC` and `MTG_CAM` on the right top row (after `KC_MACSHOT`) mute and turn the camera on and off in the live Zoom, Teams, Slack or Meet call, through qmk-hid-host; their leds go red (muted, camera off) or green (live) while the host reports a meeting |
| 5.3.0 | 2026-12-10 | `___o___` off leds | minor | | | `___o___` in a ledmap turns that led off; on `_QWERTY` the unmapped keys (left top row's four, the key under Tab, the right top row's second and third) are dark instead of showing the base effect |
| 5.2.0 | 2026-12-10 | Chrome keys and `AM_Toggle` off the top row | minor | | | the base layer's top row loses Chrome tab left/right, the Chrome window cycle and `AM_Toggle`; those keys do nothing, and they and the left's fifth key show the base effect |
| 5.1.2 | 2026-12-10 | issue 30 | patch | | | the host's `_TOGGLE_KB_RECT` packet turns on `_RECT` as a one-shot, not `_NAV`; nothing sends it yet, so no visible change |
| 5.1.1 | 2026-12-10 | issue 31 | patch | | | one drag-scroll keycode, `DRG_TOG`: the dead `DRAG_SCROLL` and `DRGSCRL` are gone, and app profiles can name `DRG_TOG` |
| 5.1.0 | 2026-12-10 | WLED dragscroll segment | minor | | yes | the WLED strip's dragscroll segment pulses orange while drag-scroll (`DRG_TOG`) is on |
| 5.0.1 | 2026-12-10 | issue 41 | patch | | | haptics, clock and app profiles keep running in a build without the display; no change on this board |
| 5.0.0 | 2026-12-09 | config screen tabs, haptic per device | major | yes | | the config screen has tabs (`GENERAL`, `HAPTIC`, `MOUSE`); the ring, each top encoder and the keys get their own haptic effect, set from the `HAPTIC` tab; the sparkle palette resets once |
| 4.6.0 | 2026-12-09 | trackball CPIs on the config screen | minor | yes | | `R BALL`, `L BALL` and `DRAGSCRL` back on the config screen, set live with left/right and saved; the screen scrolls |
| 4.5.0 | 2026-12-09 | config screen dpad | minor | yes | | the right dpad on `_MGMT` moves a highlight over the config screen's lines; left/right change the sparkle palette; only `UI_CONFIG` or leaving `_MGMT` closes it |
| 4.4.0 | 2026-12-09 | `_MGMT` locks on | minor | | | the `_MGMT` key on `_NAV` locks the layer on (`TG`, was `OSL`) until another layer key is pressed |
| 4.3.1 | 2026-12-09 | issue 35 diagnostic | patch | | | the config screen's `EE` line: keymap settings and the settings store's boot playback, failed reads and unverified writes |
| 4.3.0 | 2026-12-09 | WLED sleeps on every sleep | minor | | | the WLED strip sparkles on every keyboard sleep (`SCREEN_TIMEOUT`, `UI_SLEEP`, `KC_MACLOCK`), not only `KC_MACLOCK` |
| 4.2.2 | 2026-12-09 | `SYNCING` dots padded | patch | | | the slave's `SYNCING...` stays still while its dots cycle |
| 4.2.1 | 2026-12-09 | `SYNC FAILED` pulses | patch | | | the slave's `SYNC FAILED` pulses orange then goes solid red, like a lost appsense |
| 4.2.0 | 2026-12-09 | config stress run removed | minor | | | the config screen no longer stress-writes the flash; a finished sync isn't held on the fins by a slow one before it |
| 4.1.0 | 2026-12-09 | sync bar ends at `SYNC_END` | minor | | | a host sync's fins end when the half with USB has the files, the copy to the other half runs in the background, and the bar runs 2 s at least (was 6 s) |
| 4.0.0 | 2026-12-09 | `STORAGE_EEPROM` on | major | yes | | settings on the SPI flash in every build; settings reset once (keyboard files phase 8) |
| 3.7.0 | 2026-12-09 | adds `storage_eeprom.c` | minor | | | settings on the SPI flash, behind `STORAGE_EEPROM` (off) (keyboard files phase 7) |
| 3.6.2 | 2026-12-09 | copy wait 5 s, bar capped | patch | | | copy to the other half no longer times out on a commit; the bar can't hang (issue 34) |
| 3.6.1 | 2026-12-09 | `INFO` reports copy failures | patch | | | why a copy to the other half failed, for issue 34 |
| 3.6.0 | 2026-12-09 | adds `sync_ui.c` | minor | yes | yes | a host sync on the fins and the slave's message area (keyboard files phase 6) |
| 3.5.0 | 2026-12-09 | adds `storage_replicate.c` | minor | yes | | both halves keep the host's files (keyboard files phase 5) |
| 3.4.0 | 2026-12-09 | adds `storage_files.c` | minor | | | raw HID file protocol for the host's files (keyboard files phase 3) |
| 3.3.0 | 2026-12-09 | adds `storage_fs.c` | minor | | | LittleFS on the SPI flash, on its own thread (keyboard files phase 2) |
| 3.2.0 | 2026-12-09 | adds `storage.c` | minor | | | SPI flash self-test on the config page (keyboard files phase 1) |
| 3.1.0 | 2026-12-09 | adds `_WLED_SLEEP` | minor | | yes | `KC_MACLOCK` sleeps the WLED strip in the sparkle palette |
| **3.0.0** | 2026-12-08 | removes the per-app layers | **major** | yes | **yes, required** | app profiles phase 3: per-app layers removed |
| 2.8.0 | 2026-12-08 | adds `app_profile.c` | minor | yes | yes | app profiles phase 1: `_APP` layer pushed over raw HID |
| 2.7.0 | 2026-12-08 | adds `VERSION` | minor | | | semver: `VERSION` file, git hash on screen instead of build date |
| 2.6.0 | 2026-12-07 | `7df46d8eb2` | minor | | | maclock sleeps the keyboard, blue/grey palette, big slave clock |
| 2.5.0 | 2026-12-06 | `2270e69767` | minor | | | boot wave on the slave's fins |
| 2.4.1 | 2026-12-06 | `ff62f25db9` | patch | | | master without the slave finishes its startup (issue 28) |
| 2.4.0 | 2026-12-06 | `469b3fa6c0` | minor | yes | yes | clock on the slave, from the RTC, set by the host |
| 2.3.0 | 2026-12-06 | `5319bea2a0` | minor | | yes | `UI_SLEEP` starts the macOS screensaver |
| 2.2.0 | 2026-12-06 | `0e9e8ae226` | minor | yes | | startup charge-up and synced startup |
| 2.1.0 | 2026-12-06 | `86ede7a99b` | minor | | yes | WLED pulses while the automouse is toggled on |
| 2.0.1 | 2026-12-05 | `e986643815` | patch | | | right-half haptics stuck after soft reset (issue 24) |
| **2.0.0** | 2026-12-05 | `c94eb491ff` | **major** | | **yes, required** | WLED rework: separate mouse packet, layer colours, layers renumbered |
| 1.4.0 | 2026-12-05 | `6309b8464f` | minor | yes | | sleep mode, screen fades |
| 1.3.0 | 2026-12-03 | `2fd0fee9b5` | minor | | | automouse manual toggle |
| 1.2.0 | 2026-12-01 | `624ab4d230` | minor | | | haptics only on the half pressed |
| 1.1.2 | 2026-12-01 | `a55ba5ba16` | patch | yes | | serial back to 1.2 Mbaud, CPI 500, fixes |
| 1.1.1 | 2026-11-29 | `d82707e30a` | patch | | | UI layout tweaks |
| 1.1.0 | 2026-11-29 | `355245ffe1` | minor | yes | | scan rate ~1,900 → ~4,100 |
| **1.0.0** | 2026-11-29 | `e08c2696f3` | **major** | yes | | Quantum Painter UI, palettes in EEPROM, config screen |
| 0.6.0 | 2026-11-28 | `e09ce08d47` | minor | yes | | piezo chime, haptics |
| 0.5.0 | 2026-11-27 | `1a509215af` | minor | | | dpad lights, oneshot fades, per-side ring colours |
| 0.4.0 | 2026-11-24 | `861a43d689` | minor | | | indicator fins, left trackball scroll |
| 0.3.1 | 2026-11-24 | `4fe119a4f3` | patch | | | indicator and logo LED fixes |
| 0.3.0 | 2026-11-23 | `ee72f1d3c6` | minor | | | working config, keymap rework |
| 0.2.1 | 2026-08-04 | `25016e97c6` | patch | | | right-half RGB fixed |
| 0.2.0 | 2026-08-03 | `60b3519502` | minor | yes | | matrix, encoders, ledmaps, split serial |
| 0.1.0 | 2026-07-06 | `1388867c15` | minor | | | first commit, ported from mk20 |

## 6.x: one kind of layer

### 6.17.0 (2027-01-01, an lra's timing)

- minor; **both halves**: the haptic message between them is longer. No `EE_CLR`: the values are four new bytes at the end of
  the user datablock (`haptic_timing`; `EECONFIG_USER_DATA_SIZE` 20, was 16), its version is the same, and a byte past what was
  ever written reads as 0, which is what there was before. So nothing that's saved changes, and a motor feels as it did.
- An LRA's drive time, sample time, blanking time and dissipation time (registers `0x1B` and `0x1C`): `haptics.md`, "the
  motors' values". The rated voltage follows the sample time, as in the chip's formula, so none of them gives a motor more
  than it's set to.
- Not the auto-calibration time: the calibration is stopped at each start, on purpose, so it would do nothing.
- `_HAPTIC` type id 2 takes the four as well. `_IDENT` byte 18 (haptic) 3.
- Costs nothing per scan; one more i2c write when the motor is set up.
- **To check on a board:** after the flash, each half's clicks feel as before and every setting in Arc Host is as it was. A
  sample or drive time that's changed there is felt on both halves, and comes back after a restart.

### 6.16.0 (2027-01-01, keys a day)

- minor; nothing on the link changes, but flash both halves, as the mismatch band shows until both have it. No `EE_CLR`.
- The master counts the keys that go down, and every 10 s, if there were any and the host's heartbeat is there, sends how
  many since the last time (`_TELEMETRY` type id 2, `telemetry.c`). **Only how many: never which, and not when either,**
  beyond those 10 s. A key held back behind an undecided tap / hold counts once. Encoder turns, the trackballs and the keys
  of an input test don't count.
- Without a host the count waits until there's one or the power goes. It isn't kept in flash.
- `_IDENT` byte 16 (telemetry) 3. An older Arc Host ignores the packet.
- Costs an addition for each key and a send every 10 s. No difference in scans/s expected (estimated).
- **To check on a board:** press ten keys one after another, wait 10 s, and Arc Host's Metrics have ten more for today. Two
  keys pressed fast, the first of them a tap / hold, are two.

### 6.15.0 (2027-01-01, a speed for scrolling)

- minor; nothing on the link changes, but flash both halves, as the mismatch band shows until both have it. No `EE_CLR`.
- A layer's trackball cell (kind 13) has a seventh field for each ball, 6: its CPI while it scrolls (`TB_SCROLL_CPI`,
  `scrollCpi` in `layers.json`). It falls through the layers as the others do. It counts in scroll mode, and for the right
  ball while `DRG_TOG` has it scroll, which until now had one speed for all layers.
- Nothing set is as before: a ball in scroll mode goes by the layers' `cpi`, and then by the keyboard's own settings.
- `_IDENT` byte 3 (layers) 18. Older firmware refuses a layer with such a cell, so after going back to it, a layer that
  sets one is the template's until Arc Host has saved it again.
- Worked out on a layer change, with the rest. The sensor gets a CPI only when it changes, so drag-scroll on a layer with a
  speed of its own costs what it did. No difference in scans/s expected (estimated).
- **To check on a board:** set the right ball's scroll speed on one layer, and turn on drag-scroll there and on another:
  they scroll differently, and the pointer is as fast as before on both.

### 6.14.0 (2027-01-01, usb belongs on the right)

- minor; nothing on the link changes, but flash both halves, as the mismatch band shows until both have it. No `EE_CLR`.
- While the left half has the cable, a yellow band takes its panel's place for `USB_SIDE_BAND_MS` (20 s) after the start,
  or until the config screen opens: `USB IS BEST IN THE` / `RIGHT` / `HALF, FOR TRACKBALLS`. Any warning goes before it.
  Arc Host's Devices page says the same. The user asked for it on both (UI review, D3).
- Drawn once, as the self-test's band. No difference in scans/s expected (estimated).
- **To check on a board:** plug the cable into the left half: the band is there for about 20 s, then the panel. With the
  cable in the right half there's none, on either screen.

### 6.13.0 (2027-01-01, where it stopped)

- minor; nothing on the link changes, but flash both halves, as the mismatch band shows until both have it. No `EE_CLR`.
- For issue 49, step 1 of its three. It only reports: no watchdog, no restart.
- A thread of its own (`stuck.c`) looks every 250 ms whether the main loop has gone round. After 5 s without, it prints a
  `stuck:` line on the qmk console, which Arc Host logs, and again every 10 s. The line has how long after the start it
  stopped, and the addresses on the main loop's stack. `claude-tools/stuck-where.sh` names their functions, with the
  build's `.elf` from `firmware-history`.
- The same is kept in ccm ram, and printed at the next start, 8 s in. A reset keeps that; unplugging loses it. So it was
  not enough by itself for issue 49, where only unplugging helped.
- **What it can't say:** a hard fault stops USB too, so that's only printed after a reset. With interrupts left off
  nothing is printed. If the keyboard stops and the log has no `stuck:` line, it was one of those two, which also tells
  something. A half without the cable keeps its line until the cable is in it.
- A computer that sleeps, and writing the other half's firmware, hold the main loop up on purpose and don't count.
- Cost: one counter per pass, and a few instructions four times a second. No difference in scans/s expected (estimated).
- `STUCK_TEST=yes ./build.sh build` makes a build whose main loop stops once on purpose, for 12 s, 30 s after the start.
- **To check on a board:** with that build, the keyboard does nothing for 12 s, then goes on, and the log has a `stuck:`
  line that `stuck-where.sh` traces to `stuck_task`. With the normal build, no `stuck:` line in a day, sleep included.

### 6.12.0 (2026-12-30, a demo to test the leds)

- minor; **flash both halves**: the ui sync's `demo` has a second bit, and the split fingerprint changes. No `EE_CLR`.
- `_DEMO` (`0x16`) type id 2 starts the rainbow wave (`led_anim_wave_draw`, `led_anims.c`): every led of both halves, the
  fins and the wing panels too, whatever the layers have there, even off. A colour crosses the board from left to right in
  `LED_ANIM_WAVE_MS` (3 s), at `LED_ANIM_WAVE_BRIGHTNESS` (90). WLED and the pedals run a rainbow of their own meanwhile.
  It ends as the other demo does. The master's bootloader fins still show over it.
- The first demo runs breathe, pulse, blink, construction and rainbow, then any other animation that a layer has. Since
  6.0.0 it ran only what the board's layers had, and a board that isn't in use has no app layers: the user's spare had
  only breathe, and saw just the layer fin move (2026-12-30). White key and dpad leds run it in the layer's colour, where
  only the rainbow showed on them. Leds that are off stay off.
- Starting a demo counts as input. A keyboard that's asleep ended it on the same pass (`ui_sync_task`; from the code, not
  seen). Now it wakes, and sleeps again `SCREEN_TIMEOUT` (15 min) after the start, or at once when the demo is stopped
  from the computer.
- `_IDENT` byte 17 (demo mode) 2. Type id 2 on older firmware starts the first demo.
- During the wave each rgb frame has one `hsv_to_rgb` per led in place of the layer lookups. No difference in scans/s
  expected (estimated).
- On a board: both demos work on the user's spare (the user, 2026-12-30).
- **Still to check on a board:** start each demo in Arc Host once the keyboard has slept: it wakes and runs.

### 6.11.0 (2026-12-29, the mouse fin's colour)

- minor; nothing on the link changes, but **flash both halves**: a half on 6.10.0 keeps its blue fin, and the mismatch band
  shows until both have it. No `EE_CLR`.
- The mouse fin (`set_indicator_fins`, `rgb_ledmaps.c`) takes its colour from `layer_colour(_MOUSE)`, as the layer fin does from
  its layer. When it's lit, how it fades and `FIN_BRIGHTNESS_MOUSE` are as before.
- A board whose mouse layer has no colour of its own gets the template's, orange.
- One more lookup in each rgb frame, the same as the layer fin's. No difference in scans/s expected (estimated).
- **To check on a board:** move a ball, and the mouse fin is in the mouse layer's colour on both halves, and fades out. Change
  that colour in Arc Host and save: the fin follows on both halves.

### 6.10.0 (2026-12-27, a quick check of the halves)

- minor; **flash both halves to get it**, though a half on an older version still works with it: the files are then compared
  one by one, as before. The build's checksums differ, so the mismatch band shows until both have it. The build warns that the split link changed, as its fingerprint has all of
  `storage_files.h`, where `DIGEST` is new; the link itself is as it was. No `EE_CLR`.
- **What was wrong** (issue 50): the minute check listed the files on both halves, and `LIST` read the folder from its start for
  each name. With a file for each layer (6.0.0) and 5 older versions of each, that was ~28,400 flash reads on the half with
  USB. By Arc Host's telemetry: 5-6 s at ~1,300-1,350 scans/s, 10 s at ~2,550 and 3 s at ~2,000, every ~80 s.
- **`DIGEST`** (`_FILES` `0x0D`, `keyboard-files.md`): one checksum for all the files that the halves share. Each half works it
  out after a start or a change and keeps it. The files are compared one by one only when the two differ.
- **`LIST`** goes on from the last name, so a whole list is two passes over the folder. The host's lists are quicker too.
- Tested on a computer only (`claude-tools/replicate-test/run.sh`: both halves' code, each on a flash chip in ram). **To check on
  a board:** Insights in Arc Host, an hour after both halves have it: no dips every 80 s, and a layer saved in the app is
  on the other half with the cable moved to it. Wrong if `storage_ms` still goes to ~360 each minute with nothing saved.

### 6.9.0 (2026-12-27, the other half in 10 s)

- minor; the half with USB does all of it, so the first install of 6.9.0 already goes this way. Any other half from 5.13.0 on
  can be written. Nothing on the link between running halves changes. No `EE_CLR`.
- **Its own image** (`rom_link.c`, `_FIRMWARE` `0x08` with `[10]` 1): the half with USB has the build by then, so it sends its
  program flash. The file on its storage chip is only for a request without that, as older hosts send.
- **The fast loader** (`rom_fast.c`, `rom_loader/`; `build-and-flash.md`, "The fast loader"): 2 KB that the rom bootloader puts in
  the other half's ram. It runs at 1 Mbaud, goes back to 115200 by itself when the line is bad, and checks each block's crc
  on the way and in the flash. tinyuf2 can't be touched, and the vector table goes last, once the rest is right.
- **The slow way** is still there: `[11]` 1, which Arc Host asks for after a loader that didn't answer.
- **Not before it has started:** a request waits until the half with USB has been on for 4.5 s, for its startup screen and chime.
- **For the log:** progress steps 11 (each request sent again, a change of rate, each sector's time), 12 (how it ended)
  and 13 (the times).
- `_IDENT` byte 7 is 2.
- Tested on a computer only (`claude-tools/loader-test/run.sh`: the loader's own bytes on a pretend chip). **To check on a
  board:** Arc Host's `docs/firmware.md`, "The fast loader". Wrong if the log says `method: slow`, or has many retries.

### 6.8.0 (2026-12-27, one colour after the volume)

- minor; **flash both halves**, as both draw it and an older half refuses a layer that uses it. No `EE_CLR`.
- **The leds after the volume** (`LED_ANIM_VOLUME`, `encoder_leds.c`) show their own colours dimmed, as in 6.7.0, or one
  colour with a brightness of its own, where 0% is off. Which of them, and the colour, is set in Arc Host.
- **In a layer's file** (`layer-files.md`): the animation's flags go on to 201, and there's a field 6, which is only there when
  it's used. So every other layer has the cells and the sum that it had. `_IDENT` byte 3 is 17.
- **Going back to an older version:** 6.7.0 refuses a layer's file that uses it, so set it back to dimmed and save first.
- **To check on a board:** Arc Host's `docs/testing/any-os.md`, A101.

### 6.7.0 (2026-12-27, the volume is an animation)

- minor; **flash both halves**, as both draw it and an older half refuses the new animation. No `EE_CLR`. It has 6.6.0's
  trackball recording too.
- **Effect 6** (`LED_ANIM_VOLUME`, `layer-files.md`) is a VU meter: 6 parts green, 4 yellow and 2 red, which is 8, 5 and 3 of
  a ring's leds and 2, 1 and 1 of a top encoder's. The leds are bright up to the volume and dim after it, each in its own colour.
- **Set in Arc Host, without new firmware:** the three colours, the brightness (60% to start with, about what 6.5.1's green
  was) and how bright the dim ones are (70% of that). `VOLUME_*_COLOUR` and `_BRIGHTNESS` are gone from the keymap's `config.h`.
- **It counts** only on an encoder that changes the volume on the layers that are on. Elsewhere it's as if it weren't there. The
  demo leaves it out.
- **6.5.x's cell 17** is still read and does nothing. Arc Host makes the animation of it. `_IDENT` byte 3 is 16.
- **Going back to an older version:** it refuses a layer's file with this animation, so take that off and save first.
- **To check on a board:** Arc Host's `docs/testing/any-os.md`, A86 to A89 and A100.

### 6.6.0 (2026-12-27, recording the trackballs)

- minor; **flash both halves**, as the setting goes over to the other one with the CPIs. No `EE_CLR`.
- **What for:** Arc Host records it over months, to see from it when a bearing needs cleaning (its `docs/trackball-care.md`).
  All the maths is there, so better formulas need no new firmware.
- **What's sent** (`motion.c`, `motion_packets.c`, `_MOTION`, `0x1A`): each ball's readings as the sensor gives them, five in a
  packet, and each change of the mouse buttons. That's about 20 packets a second while a ball moves and none otherwise, at
  most one each ms. Nothing goes out without a heartbeat, or while the input test runs. `_IDENT` byte 16 is 2.
- **The pointer is as it was:** it reads a copy of each report, in the hook that the input test had (`kb_ball_report_user`,
  now in `pointing.c`, for both).
- **The setting** is `motion_record`, in the byte that was `kb_unused`: 0 and 1 are off, 2 is on. Set in Arc Host, with a
  restart. It needs an Arc Host that's newer than 0.3.0.
- **Going back to 6.5:** the byte is ignored, and cleared when a CPI is changed on the keyboard.
- **To check on a board:** Arc Host's `docs/testing/any-os.md`, A90 to A97. The scans while both balls move should be a few
  a second lower at most (an estimate).

### 6.5.1 (2026-12-27, the volume from left to right)

- patch; flash both halves, as each draws its own ring. No `EE_CLR`, and the packets are the same.
- The bar on a ring began at the right (the user, on the left one). The chain runs from right to left, against what
  `keyboard.json`'s led positions say, which was a guess (`led-animations.md`, "Checking the positions"). Both rings are
  turned round, as they're the same pcb.
- `VOLUME_REST_BRIGHTNESS` is 30, from 20.

### 6.5.0 (2026-12-27, encoders show the volume)

- minor; **flash both halves**, as the ui sync between them carries the bar. No `EE_CLR`.
- **The bar** (`volume_leds.c`, `encoder_leds.c`): bright green up to the volume and dim white after it, from left to right on
  the rings and from the bottom up on the top encoders. The led where the green ends is part of each. Muted is all dim white.
  Its colours and brightness are `VOLUME_*` in the keymap's `config.h`.
- **When:** the encoder's turns are volume keys on the layers that are on, and the highest layer with a say wants it (cell
  kind 17, `layer-files.md`). A layer that gives the encoder something else hides it. Nothing has it until it's set.
- **From the computer:** `_VOLUME` (`0x19`), on each change and every 2 s. After 5 s without it (`VOLUME_TIMEOUT_MS`) the
  encoders look as before. `_IDENT` byte 3 is 15. It needs an Arc Host that's newer than 0.3.0.
- **Going back to 6.4:** it refuses a layer's file with a cell that it doesn't know, so untick the box and save first.
- **To check on a board:** Arc Host's `docs/testing/any-os.md`, A86 to A89. Also the scans in the log's telemetry while the
  volume changes: about the same as before.

### 6.4.0 (2026-12-27, falling asleep led by led)

- minor; the split link is the same, so the halves can be flashed one at a time, but each half does its own leds: one that
  isn't flashed keeps its normal lighting for the 10 s and then switches at once. No `EE_CLR`.
- **Falling asleep:** each led's turn comes at a random time within `SLEEP_FADE_MS` (10 s), and it cross-fades to dark or to
  its twinkle in `SLEEP_FADE_LED_MS` (2 s). **Waking**, also halfway: everything fades in over `SLEEP_WAKE_MS` (2 s) from
  what's on show. `SLEEP_FADE_SCATTER` makes it a wipe across the board instead. All in the keymap's `config.h`, with
  `sleep-mode.md`.
- **The pedals and WLED:** `_LAYER_STATE` and `_WLED_SLEEP` say both times after the palette (`_IDENT` bytes 15 at 4 and 12
  at 2). The pedals need 2.2.0, and WLED an Arc Host that's newer than 0.3.0; older ones sleep and wake as before.
- **To check on a board:** Arc Host's `docs/testing/any-os.md`, A83 to A85. Also the scans in the log's telemetry during the
  10 s, against the second before: a few less at most.

### 6.3.1 (2026-12-26, no false faults in the log)

- patch; both halves, as either can be the one on usb. They can be flashed one at a time: the split link is the same. No
  host change, no `EE_CLR`. Issue 47.
- Right after a flash the self-test could print the other half before that had checked anything: `--` for every check, and
  its chips with every value 0 and `FAULT`. Now it waits for its first results (`fetch_other`).
- The haptic driver's line says `calibration stopped at start` where it said `last calibration failed`: the firmware stops
  it on purpose (`haptic_abort_calibration`).
- To check on a board: after flashing, and after plugging in, no chip's line in Arc Host's log ends with `FAULT`.

### 6.3.0 (2026-12-26, the motors' values)

- minor; **both halves**: the haptic message between them carries the motor, not only the effect. The ui sync no longer
  has it. Host: Arc Host from its phase 7 sets the values; an older one still sets the kind. No `EE_CLR`: the values take
  the 4 bytes at the end of the user datablock that were free and 0 (`haptic_drive`), and 0 is `config.h`'s value, so a
  board feels as it did. Flashing older firmware ignores them.
- The values, what they do and how they're saved: `haptics.md`, "the motors' values". An LRA has its rated and peak
  volts, its resonance, the brake factor and the loop gain; an ERM its volts, TI's library and the overdrive and braking
  time offsets (registers `0x0D` and `0x10`). A value out of range counts as `config.h`'s, and no voltage is above the
  chip's supply (`HAPTIC_V_MAX`). **That's not the motor's limit**: only the app knows the motors, and refuses more
  than they're rated for.
- `_HAPTIC` (`0x17`) with byte 3 at 2 plays an effect with a motor's values without saving them. Keys play it too, until
  `HAPTIC_TRY_MS` (30 s) after the last one. `_IDENT` haptic at 2.
- Setting the kind back to LRA no longer runs QMK's whole init again, only what differs between motors.
- To check on a board: with nothing set, clicks feel as before on both halves; a lower voltage in the app (for an LRA the peak one too, which clicks go by) is felt at once
  on both halves, and is gone 30 s later; saved, it's there after the restart, with the cable in either half.
- Cost: nothing per scan; a few ms of i2c on each half when the values change. One more message at the start.

### 6.2.0 (2026-12-26, what the chips say)

- **minor; both halves** (the self-test's results between them are bigger, so the split link's fingerprint changes); no
  `EE_CLR`. Checked on two boards with 6.3.0 (the user, 2026-12-26).
- After each self-test the console has a line for each chip of each half, `chip: left haptic: …`, `ball` and `flash`
  (`print_chips` in `selftest.c`), where a failure used to be one word. The haptic driver's: the i2c error, its status
  register with over-current, too hot and how its last calibration went, what that found, the supply and the resonance
  (known only once something has played). The ball sensor's ids, revision and firmware, read once at boot before its
  first motion. The flash's id, its boot test and the erase time. One that ends in `FAULT` is a warning in Arc Host's log.
- Nothing is driven or set to find this out. The driver's own diagnostic mode is left out, as it runs the motor.
- To check on the board: the lines are there for both halves with `Run the self-test` or DIAG, the ids are
  0xEF4018 for the flash and 7 for the haptic driver, and both balls still work.

### 6.1.0 (2026-12-26, which side a half is)

- **minor; both halves** (the band needs each to say its side); host: Arc Host warns too, and works without. No
  `EE_CLR`. On two boards with 6.3.0 since
  2026-12-26, but the band **hasn't been seen on one yet.**
- Each half sends what its left/right switch says in the identity swap (`FW_LEFT`, `FW_SAYS_SIDE` in `firmware.c`'s
  flags). If both say the same, both screens have a red band like FIRMWARE MISMATCH: `BOTH SET TO` / `LEFT` or `RIGHT` /
  `CHECK THIS SWITCH` or `CHECK OTHER SWITCH`. It takes the half on usb to be the right one, as it usually is, so it's a
  hint. `_FIRMWARE` INFO gives the other half's own side in its flag 8, where it was always the opposite of this one's.
- The input test says which switch to look at when a paddle lands where only the other half has one, instead of "a
  short?". This works with the link down and with one half alone.
- Seen on 2026-12-26: a new mainboard set to left on the right half, whose paddles did nothing.

### 6.0.0 (2026-12-26, one kind of layer)

- **major; both halves; host:** needs Arc Host from its phase 7, which works with 5.50.0 too, so the app goes first.
  qmk-hid-host doesn't work with it: it has no `_PROFILE` and no live edits. No `EE_CLR`: nothing saved changes. Built
  and tested on a computer, then checked on two boards with 6.3.0 (the user, 2026-12-26).
- Every layer, `_APP` too, is one `layer_t` in memory, is sent with the same packets and is looked up in one place
  (`layer_store.c`, `layers_run.c`, `layers_split.c`, for `layers_overlay.c`, `app_profile.c` and `layers_seed.c`). Each
  has room for its own 32 animations, where the keyboard's own shared 32 and an app layer had 8. Design, formats and
  packets: `layer-files.md`.
- Files: one for each layer, `keycodes`, and `setup`, which lists the others' checksums and makes a save all or nothing.
  `layers.json`, `layers.bin` and `profiles.json` stay on the keyboard, unused: flashing 5.50.0 again brings back the
  setup of the day of the change.
- `_IDENT`: layers 14, profiles 0, keycodes 2. The layout id is another one than 5.50.0's.
- What's different to see: an animation that one of the keyboard's own layers gives a led now runs when the led's colour
  comes from a lower layer too, as an app layer's did; safe start leaves app layers out too; an app layer can turn an
  encoder's led off.
- 252 of 448 KB of flash, and 32 KB of heap left (35 before).
- To check on a board: `layer-files.md`, "To check on a board".

## 4.x: settings on the SPI flash

### 5.50.0 (2026-12-26, the haptic motor is a setting)

- minor; **both halves**: the ui sync has a new field. Host: Arc Host's haptic settings have it from its next version;
  an older host never asks. No `EE_CLR`: `user_eeprom_t.haptic_motor` (+ 1, 0 `HAPTIC_DEFAULT_MOTOR`) takes the
  datablock's padding byte, which was always 0. Checked on a board with ERM motors by the user.
- `kb_set_haptic_motor` (`arcboard_mk22.c`) sets a half's DRV2605L up for it, at boot and when it changes. The slave
  gets the master's over the ui sync and saves it too.
- Replaces 5.49.0's `HAPTIC_MOTOR=erm` build. **A board that had it is on lra after this flash, and quiet, until it's
  set to erm in the app.** The erm's values are the same (`HAPTIC_ERM_*`, keyboard `config.h`).

### 5.49.0 (2026-12-26, haptics with erm motors)

- minor; the link is unchanged, but each half sets up its own DRV2605L, so flash both. No `EE_CLR`: nothing saved
  changes. Checked on a board with erms on 2026-12-26: both halves buzz.
- `HAPTIC_MOTOR` (keyboard `rules.mk`): `lra`, the default, or `erm`. An erm driven as an lra stays still, while the
  self-test's `HAPTIC` says ok, as that only asks the chip. The two builds have the same version: the archive's name
  doesn't say which one it is.
- The erm settings (keyboard `config.h`) are for a 10mm coin motor with no part number, taken to be a 3V one: open loop,
  3V at most, TI's library C.

### 5.48.1 (2026-12-24, the split watchdog after a link flash)

- patch; nothing the halves send each other changes, so the link is unchanged. No `EE_CLR`: nothing saved changes.
- `rom_link.c`'s `rom_leave` clears qmk's split watchdog state on the half doing a link flash
  (`split_watchdog_update(false)`), so its next scan sends `PUT_WATCHDOG`. The flash blocks that half's scans, so no
  failed scan marked the link down and it never pinged the reflashed half, which reset itself 3 s after each boot
  until one restart happened to take long enough to be noticed (issue 45; seen twice on the dev board, mechanism from
  the code). It only takes effect on a link flash done by a half already on 5.48.1.

### 5.48.0 (2026-12-24, the board id)

- minor; **the half on USB** answers it, so the link is unchanged (the halves have swapped chip ids since 5.41.0).
  Flash both anyway, so either half can be on USB; until then the FIRMWARE MISMATCH band shows. Host: qmk-hid-host
  keys boards by board id (an older host never asks). No `EE_CLR`: nothing saved changes.
- `_FIRMWARE` `FW_UID` (`0x0B`, no key): reply `[6]` flags (`0x01` the other half's id is known, `0x02` this half is
  the left), `[7..18]` this half's 12-byte chip id, `[19..30]` the other's, zero until the halves have swapped them.
  The bytes are in the order QMK's USB serial prints them, so the left half's id with `00000000` after it is that
  half's serial.
- `_IDENT` byte 4 (firmware info) at 2.

### 5.47.0 (2026-12-24, input test: success sounds, first boot, new map)

- minor; **both halves**: the slave now plays its own success sounds from the master's map, and the map's layout
  changed on both. No new rpc, the map's payload unchanged. Host: none. No `EE_CLR`: nothing saved changes.
- A half whose 47 inputs have all registered shows a green `THIS HALF` / `INPUTS OK` band and plays `INPUT_OK_HALF`
  (`piezo_songs.h`: an upward trill in A major, C#-D, E-F#, G#-A, 559 ms) on that half alone. Both halves done:
  `ALL` / `INPUTS OK` and `INPUT_OK_ALL`, the same trill at half speed as a duet in thirds (1119 ms), the master's
  melody started once the message carrying it has reached the slave, which starts the harmony as it lands. Checked
  with `song_tool.py`.
- Starts by itself on a board's first boot as well (title `FIRST BOOT: INPUT TEST`): the master's file system on boot
  1, a new or wiped SPI flash, known a few seconds in once it has mounted.
- The map: the title centred (`INPUT TEST`, `AFTER WIPE: INPUT TEST`, `FIRST BOOT: INPUT TEST`), `keys off` gone; the
  footer centred (`hold any key 3s to quit`), the count gone; paddles 16 px tall (were 8); the ball a circle with a thick
  arc inside for each direction, centred in the thumbs' arc, the thumbs round it; the ring two thick arcs under the
  thumbs across their width, split at the bottom; each top wheel a thick `(` split in the middle. Arrows are gone.
  Rendered on the Mac with `claude-tools/render-screen/render.sh input-map` (QMK's painter into its surface, the real fonts).
- Cost: as 5.46.0; an arc redraw scans its bounding box (the ring's half ~80 x 45 px) with integer and float compares,
  only while the test is on (estimated ~0 scans otherwise).

### 5.46.0 (2026-12-24, the input test)

- minor; **both halves**: firmware.c's sync rpc carries the slave's map (`input_test_view_t`, by size and tag), no
  new rpc. Host: none. No `EE_CLR`: nothing saved changes (the post-wipe marker is a word of CCM RAM, beside the
  wipe's and rom_link.c's, kept over a reset but not a power cut).
- `input_test.c` (input-test.md, phase 2): while it's on, `pre_process_record_user` hands every key and encoder record
  to the test first and drops it, so no keycode, layer, tap / hold, combo, macro, haptic or key click happens, and a
  new weak keyboard hook, `kb_ball_report_user` (`arcboard_mk22.c`, each ball's report before the layers' settings),
  has both balls' reports emptied. Each half's 47 inputs (24 keys, 5 thumbs, 3 paddles, 5 dpad, 3 encoders both ways,
  the ball four ways at 5 mm of roll) light on that half's screen, the left mirrored; a key down now is white, a
  registered one green, and two keys that went down in the same ms twice are orange (a short, perhaps). Ends with
  `ALL 94 OK` for 5 s, or by holding any key 3 s; input stays off until every key is up.
- Starts from `DIAG`'s new `INPUTS` line (right), which then shows the last result, and by itself on the boot after a
  factory wipe (title `AFTER WIPE: TEST INPUTS`), again after the host's settings reboot that follows a wipe that
  keeps the settings. A power cut, or the test's end, clears that.
- The qmk console (the half on USB): a line at the start and why, a line per input as it first registers with the
  count, a line for a matrix position that isn't a key going down, one for each suspected short, and a closing line
  (all ok, or the first 8 untested and how many more).
- The slave: its map comes from the master on change and every 500 ms; with none for 1.5 s it says `NO LINK` / `can't
  test this half` (link down), or leaves the test (the link's up: the master was reset).
- Cost: ~0 scans while off (a check per record and per ball report, a branch per pass). While on, typing and mousing
  are off, so the floor doesn't apply: a timer read per pass and up to 6 cells redrawn per frame (estimated).

### 5.45.0 (2026-12-24, glitch counters)

- minor: two new lines at the end of the config screen's `DIAG` tab, for issue 44 (the slave's screen flashing for a
  moment). `GLITCH L<n> F<n> M<n> S<n>`: how many times since boot the normal screen's panel was swapped out for the
  no-connection panel, the flash run's stripes, the FIRMWARE MISMATCH band or the self-test band, each of which blanks
  and redraws the panel when it ends. `LINK GAP <ms>`: the longest wait since boot between answers from the other half
  (the slave: the master's ui state arriving; the master: a send succeeding), to set against the 2 s that shows the
  no-connection panel. RAM only, each half its own. Nothing synced changes, but flash both so the halves match (a
  different version puts up the mismatch band). No host change, no `EE_CLR`: nothing saved changes. Cost: a few
  compares per frame on the normal screen, ~0 scans (estimated). `config-screen.md`.

### 5.44.0 (2026-12-23, the self-test)

- minor; **both halves**: `ui_state_t` gains the self-test's run counter, and firmware.c's sync rpc carries the
  self-test's request (`selftest_rpc_t`, by size and tag) and reply; no new rpc (qmk's 32 are all taken). Host: none.
  No `EE_CLR`: nothing saved changes.
- `selftest.c` (input-test.md, phase 1): each half checks what can answer back. `BALL` qmk's pointing init result
  (its init checks the PMW3360's signature; not read again at runtime, as a register read could knock the sensor out
  of burst mode); `HAPTIC` the DRV2605L's status register over I2C, its device id 7; `LINK` the other half there and on
  the same build (live, failing only after 10 s from boot); `KEYS` this half's matrix with nothing held, waiting for
  every key to be up 500 ms, and a position closed for the whole 5 s reported stuck (half-local `R<row>C<col>`);
  `FLASH` storage.c's boot test, counted but shown on its own line as before.
- The config screen's `DIAG` tab: `SELFTEST` (summary; right runs it again on both halves, through the ui sync's
  counter) and a line per check, after `EEPROM`; the tab now scrolls. `config-screen.md`.
- At boot a failure shows a red band in place of the panel (`SELF-TEST` / `N FAILED` / `CONFIG > DIAG`) on that
  half, behind the no-link and mismatch bands, until the config screen opens or 60 s pass.
- The qmk console: the master prints a line per half when its results are complete or change
  (`selftest: right (usb), run 0: BALL ok, HAPTIC ok, LINK ok, KEYS ok, FLASH ok: all ok`), fetching the other
  half's over the split link.
- Encoders aren't checked: with `ENCODER_RESOLUTIONS` 2 an encoder rests at both 00 and 11, so a stuck line passes
  half the time (input-test.md). The input test (phase 2) covers them.

### 5.43.0 (2026-12-22, the factory wipe takes both halves)

- minor; **both halves** for the both-halves wipe (the other half must run 5.43.0 to take the command; the sync's
  struct and size are unchanged, so the halves still talk); host: the Bootloader sub-tab sends it. No `EE_CLR`.
- The user (2026-12-22): the other half's files are backups and conveniences, and the run has already pulled what's
  kept, so wiping one half wipes the other. 5.42.0 on the board showed why: a file on the other half came back onto
  the wiped half within 15 s (`storage_replicate.c`, newer wins).
- `_FIRMWARE` `FW_FACTORY_WIPE` gains `[10]`: 0 (the default) both halves, 1 this half only (a half on its own, the
  split cable out, as the Bootloader run has it). For both, the master first sends the wipe command on an identity swap
  (`firmware_send_command`, `RPC_ID_USER_FW_SYNC`'s `command`); the other half answers with `FW_WIPE_ACCEPTED` in its
  reply's flags and resets to wipe 50 ms later, as the master does. No answer is status 4 (`FW_OTHER_NO_ANSWER`), an
  answer without the flag status 5 (`FW_OTHER_NO_WIPE`: older firmware), and then nothing is wiped.
- Each half's sync carries its own wipe result (`FW_WIPED`, `FW_WIPE_FAILED`), so INFO's flags 32 and 64 now describe
  either half: `INFO 1` says whether the other half wiped.
- `_IDENT` byte 6 3.

### 5.42.0 (2026-12-22, the factory wipe)

- minor; one half is enough (only the half on USB is wiped, and nothing synced changed); host: the Bootloader sub-tab's
  pull, wipe and push (`bootloader.md` step 4) sends it. No `EE_CLR`: it is one, and more, on request. Step 3 of
  `bootloader.md`.
- `_FIRMWARE` `FW_FACTORY_WIPE` (`0x0A`, `[6..9]` the key `WIPE`): replies `[6]` status (0 ok, 2 bad key, 3 not built:
  `STORAGE_EEPROM` off), then 50 ms later sets a marker in ccm ram (`STORAGE_WIPE_MARKER_ADDR`, `0x1000FFF8`) and soft
  resets. `storage_wipe.c`, called from `backing_store_init` before qmk reads the settings, clears the marker and
  erases the settings' 64 KB block at `0x400000` and littlefs's blocks 0 and 1. The boot then takes the factory-new
  path: qmk's defaults, a format, the layers seeded, the boot count from 1. Nothing runs yet, so nothing is mid-write
  and no scans are lost; the boot is ~0.25 s longer (datasheet typical, from memory). The rest of littlefs's 4 MB keeps
  stale bytes until reused; the self-test sector, the program flash, the rtc and the other half aren't touched.
- INFO for this half: flags 32, a wipe erased this boot; 64, one was asked for and an erase didn't finish (or the
  marker wouldn't clear, so nothing was erased).
- The other half's files come back onto the wiped half over the split link when they're newer (`storage_replicate.c`,
  and seeded files are mtime 0), so a wiped half beside an unwiped one isn't a clean slate for the host's files.
- `_IDENT` byte 6 (reboot and bootloader) 2.

### 5.41.0 (2026-12-22, the config screen tells boards apart)

- minor; **both halves** (`ui_state_t` gains `host_inactive`, so the ui sync's size changes); host: qmk-hid-host's
  multiple boards phase 1 sends `_INACTIVE`. No `EE_CLR`. Phase 1 of `multiple-boards.md`.
- The config screen's GENERAL tab is about the board: `SERIAL` over two lines (this half's chip id, the USB serial
  qmk sends, grouped in fours as the app shows it), `HALF` (left or right, `USB` on the master), `HOST` (`active`,
  `INACTIVE`, `none`), and the other half: `OTHER` and its `SERIAL`, or `link down`.
- The halves swap their chip ids over `RPC_ID_USER_FW_SYNC` as a 12-byte `fw_uid_t`, told apart from the identity swap
  (26 bytes) and a live layer edit (30) by its size, as every split transaction is taken: from the master on its
  once-a-second identity swap until it has the other's, then every `FW_UID_RESEND_SYNCS` (10) swaps, and again after the
  link was down long enough for the other half to count as gone (5 s). No new rpc id. Its old lines (`EEPROM` to `APPSENSE`) moved unchanged to a new last tab, DIAG.
- `_INACTIVE` (`0x18`, host to keyboard, no data): the host sends it once a second to a board it sees but isn't using.
  While it arrives and the heartbeat doesn't, the appsense cell reads INACTIVE on medium blue
  (`UI_APPSENSE_INACTIVE_COLOUR`), timed out like the heartbeat (`UI_HEARTBEAT_TIMEOUT`), and losing it pulses as
  losing the heartbeat does. An inactive board sends the host nothing (no telemetry, palette or layer state: those
  wait for the heartbeat).
- `_IDENT` byte 19 (the inactive look) 1.

### 5.40.0 (2026-12-21, the pedals sleep with the keyboard)

- minor; one half is enough (the master sends it); host: none (the relay already passes `_LAYER_STATE` to the pedals);
  the pedals need 1.7.0 to show it. From the inbox idea "pedals do not follow the sleep animation".
- `_LAYER_STATE` byte 9 gains 4, asleep (however it went to sleep: `SCREEN_TIMEOUT`, `UI_SLEEP`, `KC_MACLOCK`), with
  bytes 14-23 the sparkle palette as `_WLED_SLEEP` carries it (1 for rainbow, then three colours as rgb; `put_palette`,
  which now writes at the offset it's given). Sleeping ends a demo, so the two don't share bytes 14+. `wled_sleep_task`
  sends the state again at once on sleeping and waking, then the 2 s resend carries it.
- `_IDENT` byte 15 (the layer state) 3.

### 5.39.0 (2026-12-21, haptics per app profile)

- minor; one half is enough (the master walks the haptics); host: qmk-hid-host with `profiles.json`'s haptics
  (trackball-and-haptics.md, T3's haptic part).
- Profile entry type 7 (`app-profiles.md`): on a key slot its effect and when, on an encoder direction slot that
  turn's effect, on slot `0xFD` the profile's own field (ring, upper, lower, keys, when) and value; `0xFF` leaves one
  to the layers below. `app_profile.c` keeps them on the master (`key_haptic`, `enc_haptic`, `haptic`), and
  `haptics.c`'s walk reads them at `_APP`'s place instead of the compiled layer's (`app_profile_key_haptic`,
  `app_profile_encoder_haptic`, `app_profile_haptic`).
- `_IDENT` profiles 8.

### 5.38.0 (2026-12-21, haptics per layer and per key)

- minor; one half is enough (the master picks the effect and sends the other half's over the rpc as before); host:
  qmk-hid-host with `layers.json`'s haptics to set any, and for the preview (trackball-and-haptics.md, T2).
- A layer's `haptic` (`keys`, `ring`, `upper`, `lower`, `when`), each key's cell in `haptics` (effect and when) and
  each encoder turn's in `encoderHaptics`, compiled into `layers.c` (`layer_haptics`, `key_haptics`,
  `encoder_haptics`) or from `layers.bin` entry kinds 14-16. `haptics.c` walks the active layers per press or
  release: the key's cell, then the layer's field, effect and when apart; past the bottom, the four global effects and
  a new global when (`user_eeprom_t.haptic_when`, + 1, 0 `HAPTIC_DEFAULT_FEEDBACK`; added at the end, so the
  datablock's version stays). Core's feedback is set to both at boot, so `get_haptic_enabled_key` chooses press or
  release itself; an encoder step buzzes on its press only.
- `_HAPTIC` (`0x17`, host to keyboard): subtype 1 plays an effect on a half or both, the menu-bar app's preview.
- The `NO_HAPTIC_*` groups (all commented out) and `haptics_key_allowed` are gone: a quiet key is an `OFF` cell.
- `_IDENT` layers 13, byte 18 (haptic preview) 1.

### 5.37.0 (2026-12-20, trackball per app profile)

- minor; one half is enough (the master runs the pointing and takes the profile); host: qmk-hid-host with a profile's
  `trackball` to set any (trackball-and-haptics.md, T3).
- An app profile's `trackball`, shaped as a layer's, pushed as entry type 6 (`ENTRY_TRACKBALL`) on slot `0xFC`: the
  part, the field and its value as `layers.bin`'s kind 13, only the fields it sets. `pointing.c`'s walk takes them at
  `_APP`'s place, so a profile's field beats the layers under `_APP` and a field it leaves out falls through; the
  profile's swap-in works the trackballs out again.
- Older hosts send none; a profile without one behaves as before.
- `_IDENT` profiles 7.

### 5.36.0 (2026-12-20, trackball per layer)

- minor; one half is enough (the master runs the pointing and the layer file; the left ball's CPI goes over the split
  sync as before); host: qmk-hid-host with `layers.json`'s `trackball` to set any (trackball-and-haptics.md, T1).
- A layer's `trackball` (`layers.json`, compiled into `layers.c`'s `layer_trackballs[]` or from `layers.bin` entry kind
  13): each ball's mode (pointer, scroll, off), CPI, scroll divisor, invert X / Y and swap, and the automouse (on, its
  timeout), each falling through the active layers to the keyboard's own (the config screen's CPIs, `config.h`).
  `pointing.c` works it out on a layer change, a new file or a live edit; `arcboard_mk22.c` applies the CPIs (only when
  they change) and the automouse timeout on the next housekeeping pass, and each ball's mode and axes per report.
  `DRG_TOG` still wins on the right ball. The left ball raises the automouse only when a layer makes it a pointer.
- Nothing set (the template sets none) behaves as before.
- `_IDENT` layers 12.

### 5.35.0 (2026-12-20, the pedals in step)

- minor; one half is enough (only the master sends it); host: none needed (the relay passes it on as before), but the
  pedals need 1.6.0 to use it.
- `_LAYER_STATE` (`0x14`) adds byte 9 (1: the clock follows; 2: a demo is on), bytes 10-13 the master's `g_rgb_timer`
  big-endian, and in a demo bytes 14-22 the preset running (effect, depth, period (2), colour, colour2, flags). The
  pedals (1.6.0) animate on it, in step with the keyboard (led-animations.md R6). Older pedals read only bytes 4-8.
- Sent at once (`send_layer_state_again`) when a demo starts, steps to its next preset or ends, besides on a layer
  change and every 2 s.
- `_IDENT` byte 15 (the layer state) 2.

### 5.34.0 (2026-12-20, demo mode)

- minor; both halves (the ui sync grows by the demo's state, so an older half ignores the new message: flash both);
  host: needs qmk-hid-host's side of R5, which sends `_DEMO` when the app's Start Demo is pressed.
- `_DEMO` (`0x16`, host to keyboard): type id 1 starts demo mode, 0 ends it. While it's on, every key, dpad and encoder
  led runs the board's presets one after another, `LED_ANIM_DEMO_MS` (6 s) each, in the table's order (the layer
  file's when it has animations), construction as moving stripes; the layer fin too, and `_WLED` carries each preset
  as a layer animation, so WLED's layer segment follows. A led keeps its colour unless the preset has its own; white
  leds show the base effect as ever.
- A key press ends it (the key still does what it does), as does the keyboard sleeping (the screen timeout or
  `UI_SLEEP`); WLED goes back to the layer's own. The trackball and encoders don't end it.
- `_IDENT` byte 17 (demo mode) 1.

### 5.33.0 (2026-12-20, encoder animations)

- minor; both halves (each half draws its own encoders, and the profile's encoder part rides the 5.32.0 animation rpc,
  which grows by one message); host: needs qmk-hid-host's side of R4 (older firmware counts the entries as ignored).
- An encoder's still colour can take an animation as a key's led does, set on any layer (`encoderAnims`, entry kind 9
  sub 2) or app profile slot (entry type 4 on its led slot `0xF0 + encoder`); the highest active layer that sets one
  wins, whichever layer the colour comes from. The turn colours still fade over it.
- A turn style per encoder and layer (`encoderTurns`: `sides`, the old fade on the side it heads to, or `meter`;
  entry kind 12, profile entry type 5): the meter fills `ENCODER_METER_STEPS` (6) steps from empty to full in the turn
  colour, growing towards the side the turn heads to, holds `ENCODER_METER_HOLD_MS` (150) and empties over
  `ENCODER_METER_DECAY_MS` (700), so turning faster fills it further. Keyboard only, no host packet.
- `_IDENT` layers 11, profiles 6.

### 5.32.0 (2026-12-20, app profile animations)

- minor; both halves (the other half animates only with this firmware: its part goes over `RPC_ID_USER_APP_KEY_SYNC`,
  told from the key colours by its size, as qmk's 32 transaction ids are all used; an older half ignores it); host:
  needs qmk-hid-host's side of R3, which sends the entries (older firmware counts them as ignored).
- The profile push carries a table of up to 8 animations (entry type 2 its effect, depth, flags and period, type 3 its
  colours, both on slot `0xFA`), each key or dpad slot's (type 4 on the slot) and the profile's own with its targets
  (type 4 on slot `0xFB`). `_APP` then animates as a layer: its leds, the keys that fall through it, the fin and WLED.
- The master sends the slave half's part of them in 5 rpcs with the view's generation, only while the profile has any
  (and once after a change). `_IDENT` profiles byte 5.

### 5.31.0 (2026-12-20, layer animations)

- minor; not both halves (each draws its own leds and fins); host: the layer file's layer animations and WLED's side
  need qmk-hid-host's side of R2.
- `layers.json`'s layer `animation` (a preset's name, or `{"preset", ...tuning, "targets"}`; targets `leds`, `fin`,
  `wled`, `["leds", "fin"]` without them), compiled into `layers.c`'s `layer_anims` or from `layers.bin` (entry kind
  11: the table entry, then the targets).
- `rgb_ledmaps.c`: a led with no animation of its own on the layer its colour comes from takes the highest active
  layer above that one whose animation runs on its leds; construction runs there as diagonal stripes moving across the
  board (`led_anim_rgb`'s wave). The layer fin runs it when it's on the fin.
- `_WLED` adds the animation when it's on WLED: `data[7]` effect, `[8..9]` period, `[10]` depth, `[11]` flags,
  `[12..14]` colour2; its own colour in `[4..6]`. Older hosts ignore it. `_IDENT` layers byte 10.

### 5.30.0 (2026-12-20, led animations)

- minor; not both halves (each draws its own leds; a half left on 5.29 just doesn't animate); host: the layer file's animations need
  qmk-hid-host's side of R1, without which only the compiled ones show (none: the template animates no key yet).
- `led_anims.c`: a key or dpad led animates as the layer its colour comes from sets it (`ledAnims`, `dpadAnims` in
  `layers.json`), from a table of resolved presets (`animations`, top level). Effects: breathe, pulse, blink,
  construction (yellow and black), rainbow; timed off `g_rgb_timer`, so both halves are in step; `stagger` offsets each
  led by its x (5.29.1's positions). The meeting keys, the startup charge and sleep still draw over them.
- `layers.bin`: entry kinds 9 (a led's animation) and 10 (a table entry's field); a file with any kind 10 replaces the
  compiled table and cells. `_IDENT` layers byte 9.
- The template's presets (template 1.2.0): breathe, breathe-wave, pulse, blink, construction, rainbow.

### 5.29.1 (2026-12-20, led positions)

patch: `keyboard.json`'s `rgb_matrix.layout` gives each of the 266 leds its real x and y, where every one sat at 4, 0 (led animations R0, [`led-animations.md`](led-animations.md); improvements.md's "real LED x/y positions"). Worked out by qmk-hid-host's `tools/led-positions.py` from its device definition (`devices/arcboard_mk22.json`, the board the menu-bar app draws), the ring and top encoders from their KiCad pcbs, scaled evenly into QMK's 224 x 64; only x and y change, not the flags. Nothing reads positions yet (the enabled effects don't), so nothing looks or acts differently; they're for the led animations to come and QMK's positional effects. The ring's and fins' direction and the panel's led order are assumed until checked on the board (`led-animations.md`, "Checking the positions"). **Host:** none. Nothing saved changes, no `EE_CLR`. Halves on different builds show FIRMWARE MISMATCH as always, but the link isn't affected.

### 5.29.0 (2026-12-20, the wing panel in app profiles)

minor: an app profile can colour the wing panel (the user's ask). Four new slots, colour only (the keycode means nothing, the host sends `KC_TRNS`): `0xF6 + half * 2 + part`, the left half's logo and surround, then the right's (`app-profiles.md`, "Positions and slot IDs"). The master keeps all four (`app_profile_t.panel`) and sends the slave its half's two with its encoder colours (`app_enc_sync_t`, now 24 bytes); `rgb_ledmaps.c`'s `panel_colour` takes `_APP`'s from the profile, as `layer_stack_color` does for a key, and a part the profile doesn't set goes on down the layers. Older firmware counts the slots as ignored in its ack; the pedals keep only their own. `_IDENT`'s profiles byte is 4. **Host:** qmk-hid-host from 2026-12-20 (`PANEL_SLOTS`). Nothing saved changes, no `EE_CLR`. **Flash both:** `app_enc_sync_t`, synced to the slave, is 4 bytes longer (the build's split link check says so).

### 5.28.0 (2026-12-20, the wing panel by layer)

minor: the wing's led panel follows the layers (the user's ask; `improvements.md`'s "panel colours by layer"). Each layer in `layers.json` can carry `panelLeds`, a row per half, left then right, each the logo and the logo's surround (the rest of the panel), as leds take them; `gen-layers.py` compiles them into `layers.c` (`panelmaps`, all `___t___` for a layer without them). `rgb_ledmaps.c`'s `panel_colour` finds each part's colour down the layer stack as a key led does (`___t___` goes on down, `___o___` off, `___b___` the base effect), once a frame per part rather than per led, and with nothing set on any layer it's the panel's usual colours, the logo cyan and the surround white, which shows the base effect, so a board without `panelLeds` looks as before. `layers.bin` takes a new entry kind, read only from a file built for this firmware: 8, a panel part's colour (index half * 2 + part, h, s). `_IDENT`'s layers byte is 8. **Host:** qmk-hid-host from 2026-12-20 sends kind 8 only to a keyboard whose layers byte is 8; an older keyboard would take the file as damaged. Nothing saved changes, no `EE_CLR`. Flash both: each half lights its own panel from its own copy of the file.

### 5.27.4 (2026-12-20, DO NOT is the big word)

patch: the flashing screen (`ui.c`) is DO NOT in the big font, blinking white and black on the other half as UNPLUG did, and UNPLUG THE CABLE on one line under it in the small font (the user, 2026-12-19, improvements.md). The host app's band stays as it is, at the user's word. Not yet flashed.

### 5.27.3 (2026-12-19, template 1.1.0)

patch: the image's defaults are board template arcboard-mk22 1.1.0, released from the menu-bar app as a test of Release: `_QWERTY`'s top row, 4th key, is `KC_YAY` with a GOLD led (it was transparent and off). A board on 1.0.0 keeps its own key there; from qmk-hid-host's phase 4 a flash no longer merges the new default in by itself. Not yet flashed.

### 5.27.2 (2026-12-19, the defaults are a board template)

patch: no change in behaviour meant. The layers are built from the board template, `board-templates/arcboard-mk22/template.json` 1.0.0, instead of the keymap's `layers.json`, which is now a board (board-templates.md, phase 1): the factory `layers.json` the image writes to the flash names `"template": {"id": "arcboard-mk22", "version": "1.0.0"}` and no longer carries a `homeBase`. Phase 2: the colour names (`TOG_NAV`, `SPACE`, ...) are the template's `colours.names`, generated into `template_colours.h`, which `keymap.h` includes in place of its `#define`s, and the encoders' colours below the bottom layer are its `colours.encoders`, generated into `layers.c` as `encoder_default_colours`, which `encoder_leds.c` reads in place of `config.h`'s `LEFT_RING_COLOUR` ... `RIGHT_ENC2_DOWN_COLOUR` (removed). The numbers are the same as before (checked against `config.h`'s), and `layer-names.json` lists the same colours, now with an `encoders` section (each encoder's still, up and down colour) for the host. Check on the board: every key, encoder ring and top encoder looks as on 5.27.1, still and turning both ways. No `EE_CLR`. Not yet checked on the board.

### 5.27.1 (2026-12-19, a tap / hold's tap no longer follows its hold)

patch: holding `HOLD_N` sent ⌘⇧N and then an n, and holding `MAGIPLAY` skipped and then played / paused (seen on the board, 5.27.0). Qmk's tap dance calls `on_each_release` on the key's release even when the dance finished at the term, and `custom_keycodes_dance_release` decided it a second time, as a tap. It now returns when the state is already finished. Flash both halves (the layout id is 5.27.0's). Not yet checked on the board.

### 5.27.0 (2026-12-18, custom keycodes run by the keyboard)

minor: phase 2 of custom-keycodes.md. The keymap's own keycodes are data, layers.json's `keycodes` section (phase 1 moved them there), and nothing is hand-written in keymap.h but the keyboard actions (`CUSTOM_KEYCODE_LIST`) and the colour names. gen-layers.py writes the single keycodes (combinations, mod-taps, layer keys, aliases) into `factory_keycodes.h` as #defines, so they number as before, and the behaviours (text, macros, tap / holds) into `layers.c`'s `factory_keycodes`, numbered from `CUSTOM_BASE` (after the actions) in name order, which `custom_keycodes.c` runs: a text or macro is played a step a housekeeping pass (a wait is a timer, never `wait_ms`; one at a time; what its down steps held is released at the end or when the layer file changes), a tap / hold is qmk's tap dance (`TAP_DANCE_ENABLE`, one shared set of callbacks, `tap_dance_count` / `tap_dance_get` overridden, its number looked up as `TD()`): tap, hold, double tap and tap-then-hold, decided at once on release when there's no double tap or tap-then-hold, a hold that's a modifier or layer key held for as long as the key is and anything else tapped once (so a shortcut doesn't repeat), and the keys pressed while one is undecided held back and replayed in order once it is, so the hold applies to them. `KC_YAY` (text), `KC_FINDER` (macro), `MAGIPLAY` and the hold-N key (`HOLD_N`, the cell that was `LT(0,KC_N)`) moved out of `process_record_user`'s cases, and `KC_YAY` and `KC_FINDER` out of `CUSTOM_KEYCODE_LIST`, so the actions after them number one or two lower (the host asks for them on connect; no profile used either). `layers.bin` format 4 (layers-overlay.md): format 3 and a keycode section after the cells, the user's behaviours over the factory's and the hold mode overrides, checked whole (`keycode_section.c`, tested on a computer against the built table); `_IDENT` layers byte 7; its limits (64 behaviours, 16 overrides, 4 KB of text and steps) are in the layout id. The tapping term (`DYNAMIC_TAPPING_TERM_ENABLE`'s `g_tapping_term`, `TAPPING_TERM_PER_KEY` for a tap / hold's own), the one-shot timeout (`ONESHOT_TIMEOUT` reads a variable) and the hold mode (Vial: a hold is the key down at the term; QMK permissive: also when another key goes down and up inside it, `PERMISSIVE_HOLD_PER_KEY` with a mod-tap's own override) are three new fields at the end of the user datablock (`hold_mode`, `tapping_term`, `oneshot_timeout`), 0 their config.h defaults (225 ms, 2 s, Vial: as before), so nothing saved changes and no `EE_CLR`. No synced struct or rpc changes (the split link is unchanged), but the layout id is new, so the host's `layers.bin` only reaches a half on 5.27.0: flash both. Host: the factory behaviours work with the current qmk-hid-host (it leaves a cell it can't number out, and the compiled one shows); making new ones in the app is phase 3. Estimated scans: ~0 while idle (the player and the held-back replay return at once; `tap_dance_task` too when no dance is active); a timer read a pass while a macro waits. Not yet checked on the board: custom-keycodes.md's "Testing (on the board)" list.

### 5.26.0 (2026-12-18, the file thread rests)

minor: with 5.25.0's read cache most of littlefs's reads no longer wait on the bus, so the file thread, which sits above the main loop, ran up to 11-12 ms without a switch while a file was stored, and the main loop's longest pass reached 12-13 ms then (2.2 normally; scan telemetry, `./pipeline.sh savetest`, qmk-hid-host issue 41). Now `bd_read` checks how long since the thread last slept (on the chip, between pages, or waiting for work), and after `STORAGE_FS_RUN_US` (1 ms) it rests `STORAGE_FS_REST_US` (0.25 ms), long enough for one main loop pass. Nothing stored changes, no `EE_CLR`. Each half's file thread does it; flash both. Estimated scans: the longest pass back to ~2-3 ms during a save, the dip's low about the same, storing a file up to a quarter longer (estimated, not measured). Measured 2026-12-18 (`savetest`, both halves on 5.26.0): the file thread's longest run 1.0 ms (was 11-12), the main loop's longest pass 2.8-5 ms while it works; the save's low 1,468 and 1,728 (was 1,297 and 1,568); `layers.bin` landed 5.3-6.1 s after a save, about as before. The 9-10 ms passes left come when the layers are applied (the live edit, then `layers.bin`), on the main loop, not from storage.

### 5.25.0 (2026-12-18, a read cache under littlefs)

minor: 5.24.0's telemetry showed that storing `layers.json` (13.7 KB) takes ~165,800 spi reads of ~19 bytes (3.2 MB, ~20,000 a second for ~7 s), each a transfer on the bus the main loop shares with the display and trackball, which is where a save's dip to ~400 scans comes from (qmk-hid-host issue 41). The guess (not measured): littlefs reads its file records in small pieces, and looking a file up alternates between two places in a block (the record walk and the name it compares), which keep evicting each other from its one 256-byte read cache; each of the kept versions' renames does it again. So `bd_read` now answers a read smaller than 256 bytes from 8 recent 256-byte lines of the chip (2 KB of ram, least recently used), filling a line on a miss; reads of 256 bytes or more go to the chip as before, and a program or erase drops the lines it touches first (only littlefs writes its part of the chip, from the file thread; the settings are past it). Nothing stored changes, no `EE_CLR`. The telemetry's reads and KB (bytes 25-28) now count the chip's spi reads, after the cache, and byte 31 is the share of littlefs's reads the cache answered (percent, 255 with none). Each half has its own chip; flash both. Estimated scans: if the reads are mostly repeats, several times fewer spi transfers while a file is stored, so the dip from ~400 toward ~2,500 (estimated, not measured); a miss reads 256 bytes instead of 16 (~0.1 ms against ~0.03), so if they aren't repeats the dip gets a little deeper. `./pipeline.sh savetest` measures it. Measured 2026-12-18 (`savetest`, both halves on 5.25.0): the cache answered 90-95% of littlefs's reads while a file was stored; storing `layers.json` took ~13,200 spi reads instead of ~165,800 (the bytes read about the same); the save's low rose from ~400 to 1,297 and 1,568, the file thread's time per save fell from ~4.7 s to 0.9-1.3 s, and the scans were back to normal 25-26 s after a save instead of 35-39 s. Seen with it: the file thread now runs up to 11-12 ms without a switch (a hit doesn't wait on the bus), and the main loop's longest pass reaches 12-13 ms then (2.2 normally).

### 5.24.0 (2026-12-18, flash reads in the telemetry)

minor: the scan telemetry (5.23.0) showed where a save's deep dips are (qmk-hid-host issue 41, `./pipeline.sh savetest`): while the keyboard stores `layers.json` (~4 s) and `layers.bin` (~3 s, a ~30-byte file), the file thread runs 500-590 ms a second and the master's scans fall to ~400-520, yet only 0-10 pages are programmed and nothing is erased. The guess, not measured: littlefs's reads (file records, the renames of the kept versions, the read-back, the allocator's scan) run without a break, since `bd_read` never sleeps (only `bd_prog` and `bd_erase` do) and the thread sits above the main loop. To measure it, the `_TELEMETRY` packet adds, in bytes that were 0 (same format, 1): that second's flash reads (`bd_read` calls, bytes 25-26) and the bytes they read in 16s (27-28), counted in `storage_stats`, and the file thread's longest run without a thread switch in 0.1 ms (29-30, `cpu_stats`: how long it kept the main loop out at once). Long runs and many reads in the dips would confirm the guess; short runs would mean the main loop is losing time some other way. Checked on the board 2026-12-18 (`./pipeline.sh savetest`): storing `layers.json` took ~165,800 reads, 3.2 MB, ~20,000 a second at ~19 bytes, with the file thread's longest run 0.1-0.2 ms, so not long runs: the reads themselves, each a spi transaction on the bus the main loop shares (qmk-hid-host issue 41). Estimated scans: ~0 (two adds per flash read, one compare per thread switch). Nothing saved changes, no `EE_CLR`. Only the master sends; flash both so the halves match.

### 5.23.0 (2026-12-18, scan telemetry)

minor: the `SCANS` cell, read by eye, was the only measure of a scan dip (qmk-hid-host issue 41: ~483 after a save, then ~2,700 for ~40 s). Now the master sends the host one `_TELEMETRY` (`0x15`) packet a second while the host's heartbeat is there (`telemetry.c`; layout at its top): that second's main loop passes (its scans), its longest pass, and how long the file thread, the idle thread (the main loop waiting on something) and any other thread ran instead, with that second's flash pages programmed and sectors erased, `_FILES` packets from the host, file rpcs to the other half and the copy's state. The thread times come from a cycle counter read in chibios's thread switch hook (a keyboard `chconf.h` replacing the empty one; `cpu_stats.c`), and the second is closed by counting cycles in `housekeeping_task_kb`, so no timer is read. The storage counts are the keyboard's (`storage_stats`, `storage_fs.h`). `_IDENT` byte 16 (telemetry 1). The host writes them to a csv (qmk-hid-host). Estimated scans: ~0 (one raw hid send a second, a few cycles per thread switch and per pass). Nothing saved changes, no `EE_CLR`. Only the master sends; flash both so the halves match.

### 5.22.0 (2026-12-18, a smaller layers.bin)

minor: phase 3 of `live-layer-edits.md`. A format 2 `layers.bin` has every cell (1,053, ~6.3 KB), so it doesn't depend on the compiled layers; after each save the copy to the other half moves it all, and the scan rate dips while it does (qmk-hid-host issue 41). Format 3 is format 2's header, then the crc-32 of the factory `layers.json` the compiled layers are built from (bytes 20-23; the one in this image, `layers_seed_factory_crc`), then only the cells that differ from that file, as format 1 had over the compiled layers. A format 3 file whose factory crc isn't this image's is other firmware (3), and the host builds it again from `layers-factory.json`, which the keyboard writes from its image. Formats 1 and 2 still apply. `_IDENT` layers byte 6; the host sends format 3 only to a keyboard with it. Nothing saved changes, no `EE_CLR`. Each half reads its own copy, so flash both: an older half takes a format 3 file as damaged and shows the compiled layers. Estimated scans: ~0 at idle; after a save the copy is ~6 KB shorter (of ~20 KB), so the dip after a save is about a third shorter (latency only, estimated). Measured 2026-12-18 (the user, `SCANS` on the master through a save): no shorter. Before (5.21.0) a low of ~483, then ~2,700 while copying; after (5.22.0) the same low and ~2,700, back to 3,100-3,200 after ~40 s. The host's log shows format 3 at work (`layers.bin` of 2 cells, then 0, against 1,053), so `layers.bin` wasn't what the dip cost: `layers.json` (13.7 KB), pushed by the host and copied to the other half, is what's left (qmk-hid-host issue 41).

### 5.21.0 (2026-12-18, live layer edits)

minor: phase 1 of `live-layer-edits.md`. A base layer change saved in the menu-bar app reaches the half with USB in ~7 s and the other half in 40-54 s, through `layers.json` and `layers.bin`. Now the host can also send the changed cells as a live edit: `_LAYERS` `0x03` begin (batch number, the crc of the `layers.json` the cells are from and of the one they were compared with, the layout id, the cell count), `0x04` cells (4 per packet, `layers.bin`'s entry format, no reply), `0x05` commit (ok / full / bad / refused / other firmware). The master checks it as a file (each cell, the way out), writes it over the layers in use once every key is up, and sends its led cells to the other half; both halves keep each batch (up to 4, 64 cells in all, ~0.4 KB) and write it again over every new file until they've applied a `layers.bin` built from its `layers.json` or a later batch's. A `layers.bin` from the `layers.json` it was compared with is the older file still arriving and keeps it; any other drops them all (a reset, a merge, a save sent as files only), as does `LAYERS_RESET`. `LAYERS_INFO` adds bytes 15-16, batches held and the newest's number. `_IDENT` layers byte 5.

The other half gets the led cells over `RPC_ID_USER_FW_SYNC`, as a 30-byte rpc told from the 26-byte identity swap by its size: qmk's 32 split transactions are all taken, so the design's own rpc couldn't be added. The master sends a batch on commit and every 2 s until the other half answers with a `layers.bin` that has it, so a restart there is repaired; the other half never takes a batch it already dropped as in its file. Nothing saved changes, no `EE_CLR`. Flash both halves: an older half ignores the rpc and never shows the live edits (the split fingerprint changes). The host doesn't send live edits yet (qmk-hid-host, phase 2); `claude-tools/layers-live.swift` sends one. Checked on the board 2026-12-18 (both halves, `layers-live.swift`: leds on each half and a key changed at once). Estimated scans: ~0 at idle (nothing is sent without a batch); a few HID packets and rpcs per save, then up to ~1 ms of rpcs every 2 s while the other half's files catch up.

### 5.20.1 (2026-12-18, no revert while layers.bin catches up)

patch: a format 2 `layers.bin` is used only while `layers.json`'s crc matches the one in its header, and a change to either file reloads it. A save changes both, and they arrive one after the other: on the half with USB the host writes `layers.json` ~3 s before `layers.bin`, and the copy to the other half brings `layers.json` (~13.7 KB) ~15-20 s before `layers.bin`. In between the half found its file stale and went back to the compiled layers, so every earlier change went away for a while (seen 2026-12-18 on the left half, three saves in a row: an encoder ring set to cyan turned green, then the saved layers appeared; qmk-hid-host issue 42). Now `layers_overlay_task` keeps the file in use when the newly loaded one is stale (`live_in_use`), until the matching pair applies; no file, a damaged one, other firmware, a refused one or safe start still go back to the compiled layers, so `LAYERS_RESET` (which deletes `layers.bin`) works as before. `LAYERS_INFO` still reports `stale` meanwhile, so the host still resends a `layers.bin` it lost. Either copy order now ends the same way. Nothing saved changes, no `EE_CLR`. Each half reads its own copy, so flash both; the left half (the copy's end) is where it showed.

### 5.20.0 (2026-12-17, base layer labels and colours)

minor: base layers get an app profile's top fields (`improvements.md`). Each layer in `layers.json` can carry a `label` (up to 8 printable ASCII characters, the screens' layer cell; without one the name without its `_`) and a `colour` (one of QMK's colour names or `[hue, sat]`, as an app profile writes it; white without one). `gen-layers.py` compiles them into `layers.c` (`layer_labels`, `layer_colours`), replacing `ui.c`'s `layer_names` and `keymap.h`'s `LAYER_<name>_COLOUR`, so they're the same as before. `layers.bin` takes two new entry kinds, read only from a file built for this firmware: 6, a layer's colour (index 0, h, s), and 7, its label (index n: characters 2n and 2n + 1, 0 past the end), `_APP`'s included, where an app profile's own label and colour still come first. `layer_colour()` (the fin, `send_wled_layer`) and the layer cell take them over the compiled ones; a new file redraws the cell and resends `_WLED`. The pedals' indicators still take the compiled colour (their layer block has no place for it). `_IDENT`'s layers byte is 4. **Host:** qmk-hid-host from 2026-12-17 sends them only to a keyboard whose layers byte is 4; an older keyboard would take them as damaged. Nothing saved changes, no `EE_CLR`. Flash both: each half draws its own screens from its own copy.

### 5.19.0 (2026-12-17, the layer state for the pedals)

minor: phase 2 of the pedals' `layers-on-pedals.md`, the pedals following the keyboard's layers. A new packet, `_LAYER_STATE` (`0x14`, keyboard to host): `payload[0..3]` the layer state, big-endian, without the automouse layer (as `_WLED`, so the pedals don't change when the trackball moves); `payload[4]` the default layer. The master sends it from `layer_state_set_user` when what the pedals see changes, before `_WLED`, and every 2 s while the host's heartbeat is there (`layer_state_host_task`, `LAYER_STATE_RESEND_MS`); the host relays it to the pedals. The pedals' layer keys come back as `_LAYER` type ids `0x10` (press) and `0x11` (release), `payload[0]` the operation (1 `MO`, 2 `TG`, 3 `TO`, 4 `OSL`), `payload[1]` the layer, done as the keyboard's own key would (`pedal_layer_key`). Known gap: a pedal's `MO()` held while the pedals or the host go away leaves that layer on until it's pressed again. `_PEDAL_LAYERS` (`0x13`) is reserved for the pedals (phase 3). `_IDENT`: byte 14 (the pedals' layers) 0, byte 15 (the layer state) 1. **Host:** today's relays it already; qmk-hid-host from 2026-12-17 sends it only to the pedals. Nothing saved changes, no `EE_CLR`. Only the master sends it, but flash both so they match.

### 5.18.2 (2026-12-17, the pedals' cells in `layers.json`)

patch: `layers.json` gains the foot pedals' parts (`pedalKeys`, `pedalLeds`, on `_QWERTY` and `_MGMT`; arcpedals_mk2's `layers-on-pedals.md`, phase 1), which this firmware ignores: its `layers.c` doesn't use them and the host leaves them out of `layers.bin`. What changes in the image is the factory file it carries (`layer_files.inc`), so a reflash writes a new `layers-factory.json`, merged into an edited `layers.json` by the host. Also compiled in for the first time: the five cells the 2026-12-15 saves put in `layers.json` (the left top encoder's turns and colours, two `_MGMT` leds), which the keyboard has run from `layers.bin` since, so nothing changes on the board. **Host:** qmk-hid-host from 2026-12-17 keeps the pedal parts; an older one drops them when it merges the factory file. Nothing saved changes, no `EE_CLR`. Flash both.

### 5.18.1 (2026-12-15, `LAYERS_RESET` on `_MGMT`)

patch: `LAYERS_RESET` goes on `_MGMT`, the left half's top row, third key, next to `QK_BOOT`. The factory `layers.json` changes by that one cell, so a keyboard whose `layers.json` is still 5.18.0's untouched seed gets this one instead (`layers_seed.c`); an edited one keeps its own. Nothing saved changes, no `EE_CLR`. Flash both.

### 5.18.0 (2026-12-15, the factory layers on the flash)

minor: phase 2 of `layers-on-keyboard.md`. The image carries the `layers.json` it was built from and its names (`layer-names.json`), generated by `gen-layers.py` into `layer_files.inc`. At each mount the half with usb writes them to `/host` as `layers-factory.json` and `layer-names.json` when they differ (`layers_seed.c`, through `storage_files_put`: the host commit's checks and versions, writer `firmware`, mtime 0), and seeds `/host/layers.json` from the factory file when there's none, or when it's still the factory file it last seeded (crc in `/sys/layers-seed`); an edited one is left alone. Replication copies the factory and names files from the half with usb whatever their mtimes. `layers.bin` gains format 2: format 1's header plus the crc of the `layers.json` it was built from, used only while that's the keyboard's `layers.json` (new status 7, stale); format 1 files apply as before, so today's host and its overlay are unaffected. A new keycode, `LAYERS_RESET` (on no key yet), deletes `layers.bin` and `layers.json`: the keyboard runs its compiled layers at once, and `layers.json` is seeded again. With today's host the overlay comes straight back, since the host rewrites `layers.bin` from `layers-overlay.json`. Adding the keycode changes the layout id, so the host rebuilds `layers.bin` on its next connect; until it does, the compiled layers run. `_IDENT`'s layers byte goes to 3. Nothing saved in settings changes, no `EE_CLR`. Only the half with usb writes the files, but flash both so they match.

### 5.17.0 (2026-12-15, encoder leds by layer)

minor: every layer can colour the ring and top encoders, each one's own colour and its counter-clockwise and clockwise turn colours, the three an app profile sets. `layers.json` takes an optional `encoderLeds` per layer (`[[own, ccw, cw] x 6]`, led colour names; all `___t___` without it), generated into `layers.c` as `encoder_ledmaps[]`. The layers overlay gains entry kind 5 (encoder led: encoder 0-5, `[3]` 0 own, 1 ccw, 2 cw, then h, s); `layers.bin`'s format and the layout id don't change, so a file from 5.16.0 still applies. `encoder_leds.c` takes each colour from the layer stack as a key led does: the highest active layer that sets it, `_APP`'s from the profile as before, the others' from the overlay or `encoder_ledmaps[]`; `___t___` goes down a layer, `___b___` (or no layer setting it) is `config.h`'s colour as before, `___o___` is off. Since every factory layer is transparent, the encoders look as they did, and a profile's colours still show unless a layer above `_APP` sets its own. `_IDENT`'s layers byte goes to 2, which tells qmk-hid-host it may send kind 5 (an older keyboard would take the whole file as damaged). Each half reads its own copy of the overlay, so no split traffic changed; flash both for both halves' encoders. Nothing saved changes, no `EE_CLR`.

### 5.16.0 (2026-12-13, construction stripes while flashing)

minor: a new host-to-keyboard `_FIRMWARE` subtype, `FW_FLASH_RUN` (`0x09`): `data[6]` 1 while the menu-bar app's Build & Flash walkthrough runs, 0 when it's over; no reply. qmk-hid-host sends it on a change and every 2 s while on, and again on reconnect, since the usb half's reboot into tinyuf2 clears it. The master drops it 10 s (`FW_FLASH_RUN_TIMEOUT_MS`) after the last one if the host goes away without saying it's over; flashing the other half blocks the main loop for about a minute, so a gap of a second or more between passes restarts that wait rather than counting as silence. The master syncs it in `ui_state_t` (`flash_run`), and while it's on both halves' middle panel shows diagonal yellow and black stripes (`panel_flash_stripes`, `UI_FLASH_STRIPE_*` in the keymap `config.h`), wiped in 12 rows a frame, then still; the clock is hidden meanwhile. When it ends, the panel goes back to sparkle or bongocat as on any mode change. The FIRMWARE MISMATCH and no-link bands still take the panel's place while they show, as for any panel. `_IDENT` gains feature byte 13 (flash run, 1). An older host doesn't send it, so nothing shows. **Both halves**: `ui_state_t` changed. Nothing saved changes, no `EE_CLR`.

### 5.15.0 (2026-12-13, `_IDENT`)

minor: a new HID packet, `_IDENT` (`0x12`, design in `ident.md`). The host sends `BA CE 12 01 <id>`; the half with usb answers with the id echoed, the packet's format (1), its version, flags (master, left) and one byte per host feature giving that feature's version, 0 for one the build leaves out (`ident.c`: profiles 3, custom keycodes 1, files 2, layers overlay 1, firmware info, settings, reboot and bootloader 1 each, flashing the other half 1, meeting 1, palette 1, clock 1, wled 1, wled sleep 1). An older host ignores it; qmk-hid-host uses it from its `_IDENT` change on. Nothing saved changes, no `EE_CLR`. Only the half with usb answers, but flash both so they match.

### 5.14.2 (2026-12-13, the flashing bar is the whole flash)

patch: the user saw 5.14.1's bar jump to nearly full and sit there. The bar only ever grows, and it measured each step on its own, so the image check (a few seconds) filled it and erasing and writing (~50 s) had nowhere to go. `ui_flashing_progress` now draws the whole flash on one bar (`flash_overall`: checking 0-10%, erasing 10-20% by sector, writing 20-97%, restarting to 100%), the same split as qmk-hid-host's band (`FlashOtherStatus.fraction`); the erase reports each sector to the display. The bottom row's Writing n% is still the write's own percent. Only the usb half needs it; nothing on the link or in the settings changes, so no `EE_CLR`.

### 5.14.1 (2026-12-13, flashing the other half shows its progress)

patch: the user's ask after the first flash over the split link (5.14.0), which looked hung for its ~54 s. The usb half's display shows a bar under the DO NOT UNPLUG THE CABLE band and what it's doing in the bottom row (Checking image, Erasing, Writing n%, Restarting), redrawn every `UI_FLASH_PROGRESS_MS` from the flash's loop, the big word blinking every `UI_MISMATCH_BLINK_MS` as on the other half; an erase's wait for its ack is sliced so it keeps moving. The band now goes up as the main loop blocks, before the image check (a second or two), rather than after it. The host gets a progress packet at once and every 32 KB of the image check, not only from the erase on, so it knows from the start (qmk-hid-host 2026-12-13 shows it in the app and holds its writes meanwhile, issue 32). The other half can't show anything: it's in its rom bootloader, running none of this code. Only the usb half needs it (the half doing the flash); the split link is unchanged. No `EE_CLR`.

### 5.14.0 (2026-12-13, flash the other half over the split link)

minor: the flash the 5.13.0 spike was for (`build-and-flash.md`, "Flashing the other half over the split link"). The host writes the image to the usb half's spi flash as `fw-other.bin` over the file protocol (a 16-byte header, `ARFW`, address, length, crc-32, then the bytes for `0x08010000`); files named `fw-` are never copied to the other half. A new `_FIRMWARE` request, `FW_FLASH_OTHER` (`0x08`, key `FLOT`), has the usb half check the staged image against its crc, send the other half to its rom bootloader as the probe does (or, if it doesn't answer, sync with it anyway, in case a failed flash left it there), check the chip and the bootloader's commands, erase the app sectors (from sector 4: tinyuf2's 0-3 are never touched), write the image 256 bytes at a time with each read back, the first chunk (the vector table) last, and reset it onto the new image. Progress goes to the host every 4 KB. The usb half's main loop blocks for it (~45 s, estimated): its keys are released first and its display shows the DO NOT UNPLUG THE CABLE band, fading back to the normal screen after. The file thread takes a request of the firmware's own (`storage_fs_local_request`), through the host's mailbox. `claude-tools/flash-other.swift` stages a `.uf2`, runs it and checks the other half comes back on the image's crc; the menu-bar app doesn't use it yet. Both halves: the usb half needs it to flash, and either half can be the usb one. The build's split fingerprint changed (it counts `storage_files.h`, which gained a define), but no split payload did: a 5.13.0 half talks to a 5.14.0 one, so the first 5.14.0 flash of the other half can come from a 5.14.0 usb half. No host change. Nothing saved changes, so no `EE_CLR`.

### 5.13.0 (2026-12-13, rom bootloader spike)

minor: the spike for flashing the other half over the split link (`build-and-flash.md`, "Flashing the other half over the split link"). A new `_FIRMWARE` request, `FW_ROM_PROBE` (`0x07`, with its key), has the master send the other half a command, `ROMB`, in a new field of the identity swap (`fw_sync_t.command`, `RPC_ID_USER_FW_SYNC`: qmk's 32 split transactions are all taken); the other half leaves a marker in ccm ram and resets, and early in its next boot (`early_hardware_init_pre`, before the clocks are set up) goes to the f407's rom bootloader, which listens on usart1 at A9/A10, the split pins. The master switches its usart to the bootloader's 8E1 at 115200, syncs, reads the chip id and the bootloader's commands, writes a 24-byte stub to the other half's ram, reads it back, and goes to it; the stub resets that half, which boots normally. The master then puts its usart back to qmk's split settings and answers the host with what it saw (`claude-tools/rom-probe.swift`). Nothing in flash is written. The master's keys stall for the probe (up to ~3 s). If the other half is left in its rom bootloader (it never times out), unplugging and replugging the usb cable brings it back: the marker is in ccm ram, which a power cut clears. Both halves: `fw_sync_t` changed. No host change. Nothing saved changes, so no `EE_CLR`. To go back: 5.12.1 is kept as known-good (`..._pre-rom-spike`).

### 5.12.1 (2026-12-13, DO NOT UNPLUG while flashing)

patch: the flashing screen (`draw_flashing` in `ui.c`) is now a red band in the mismatch band's style, DO NOT / UNPLUG / THE CABLE, with "Flashing" under it, in place of the flash logo ("Ready to flash"), which is out of the build (its `graphics/flash-logo.qgf.*` files are kept). The other half shows it for as long as the half being flashed is in its bootloader, the big word blinking white and black every `UI_MISMATCH_BLINK_MS`, like the menu-bar app's own DO NOT UNPLUG band during a flash (the user's ask, after the first flash from the app); the half going into its bootloader shows it unblinking until it resets. Both halves: the slave draws it, so flash both (the app's Build & Flash does). No host change. Nothing saved changes, so no `EE_CLR`.

### 5.12.0 (2026-12-12, build & flash, firmware side)

minor: the firmware side of the menu-bar app's Build & Flash (`firmware.c`, `settings_schema.c`, design in `build-and-flash.md`). Each half takes a crc-32 of its own image (the linker's `__flash0_base__` to `__flash0_free__`, exactly what the `.uf2` writes) 1 KB a pass after boot, and the master swaps version, crc and split fingerprint with the other half every second over a new rpc, `RPC_ID_USER_FW_SYNC`. When the halves differ, the panel on both shows a red band, FIRMWARE / MISMATCH / FLASH THIS HALF (the older one), FLASH OTHER HALF or FLASH BOTH HALVES (same version, different images), the big word blinking, until they match; the no-connection panel now also says `CABLE? FW MISMATCH?`. A new raw hid type, `_FIRMWARE` (`0x11`): either half's identity (version, image length and crc, split fingerprint, qmk's hash, side and master), the settings schema (every field's name, offset, size and format, from `offsetof` / `sizeof`, with asserts that stop the build when qmk or the keymap adds a field that isn't listed), reading and writing this half's settings, a reboot and the bootloader (each write, reboot and bootloader needs a key). Bootmagic (holding the usb half's first thumb key while plugging in) now only enters the bootloader: it no longer clears the settings first; `EE_CLR` still does. The flashing screen reads "Ready to flash". `build_info.py` works out the settings formats (a crc of each qmk typedef behind a setting) and the split fingerprint on every compile, and fails the build when an rpc has no entry in its table. `build.sh` now runs `build-checks.py` before and after the compile (the factory layers' way out, release.md, VERSION, uncommitted changes, lint, which now stops the build, size, the settings layout against the last archived build, the split link) and archives each build's `.elf` and a sidecar `.json` with its image crc, settings schema and checks; `./build.sh checks` shows them. Both halves: a new rpc, so flash both, by hand this once (`QK_BOOT` and `./build.sh flash`, moving the cable). Host: qmk-hid-host's Build & Flash uses `_FIRMWARE`; the old host ignores it. Nothing saved in the EEPROM changes, so no `EE_CLR`. Cost: the crc for ~1 s after boot (~0.1 ms a pass), one 22-byte rpc each way a second.

### 5.11.0 (2026-12-12, the layers overlay)

minor: the layers overlay (`layers_overlay.c`, `LAYERS_OVERLAY_ENABLE`, design in `layers-overlay.md`). Each half reads `/host/layers.bin` from its own SPI flash once the file system mounts (about 5 s after power-up) and whenever the host or the other half changes it (a new weak hook, `storage_file_changed_user`, from `storage_files.c`'s commit, delete and mount), checks it (format, size, checksum, every cell one this firmware has, and the layout id, a hash of the layers, custom keycodes and qmk's keycode ranges, so a file built for other numbering isn't used), and refuses one that would leave no key that is `QK_BOOT` or reaches `_MGMT` (unless the compiled layers have none either). The master swaps a new one in once every key is up. Its keycodes are read through `app_profile.c`'s `keymap_key_to_keycode` and its key and dpad colours through `layer_stack_color`, over the compiled layers'; anything it doesn't set is the compiled cell. Holding the second thumb key on the half with usb while plugging in (safe start) ignores the file until the next power-up; the slave half's leds still show the file's colours then. A new raw hid type, `_LAYERS` (`0x10`): info (the overlay's status, the layout id, the layer count, the cells in use) and each layer's name, which `gen-layers.py` now generates into `layers.c` as `layer_enum_names[]`. Both halves: each reads its own copy for its leds (`storage_replicate.c` copies the file across), and the storage hook changed, so flash both. Host: qmk-hid-host builds and sends `layers.bin` from the menu-bar app's `layers-overlay.json`; the old host never sends one, so nothing changes. Nothing saved in the EEPROM changes, so no `EE_CLR`. RAM: two 3.6 KB copies of the overlay (the live one and the one being loaded). Cost: one bit test per key and dpad led per active layer per rgb frame, ~-2 scans (estimated); loading reads the file on the file thread.

### 5.10.0 (2026-12-12, key colours from app profiles)

minor: a key slot's led byte now colours that key's or thumb's led while the profile is on, as it already did on the dpads; unset ones fall through to the layers below as before. `app_profile.c` finds a key's led from its matrix position the way `meeting.c` does, through the `LAYOUT` and `LEDMAP` macros, and `layer_stack_color` (`rgb_ledmaps.c`) asks `app_profile_key_colour` for `_APP`. The paddles have no leds. The wire format is unchanged (the led bytes were ignored on these keys), so the old host works as before. Both halves: a new rpc, `RPC_ID_USER_APP_KEY_SYNC`, sent twice per profile sync, carries the slave half's 29 key colours (15 and 14 per rpc; 58 bytes don't fit one 32-byte rpc), so flash both. Host: qmk-hid-host with a colour in a key's popover on the Keyboard tab's APP board. Nothing saved changes, so no `EE_CLR`. Cost: one more lookup per key led per rgb frame while `_APP` is on, and two more 32-byte rpcs per profile sync (on a change and every 1 s, ~0.8 ms of serial a second), ~-3 scans (estimated).

### 5.9.0 (2026-12-11, encoder colours from app profiles)

minor: an app profile can set an encoder's own colour (new slots `0xF0`–`0xF5`, from the reserved range) and its colour for each turn direction (the encoder direction slots' led bytes, which were ignored), while the profile is on; unset ones keep `config.h`'s. `encoder_leds.c` maps a direction to the top or bottom leds with `*_ENCODER_UP_CW`. The wire format is unchanged apart from the new slots, so the old host still works (no colours) and older firmware ignores the new entries. Both halves: a new rpc, `RPC_ID_USER_APP_ENC_SYNC`, carries the slave half's 18 bytes of encoder colours with the view sync (the view is 29 of the rpc's 32 bytes), so flash both. Host: qmk-hid-host with `ccwLed`, `cwLed` and an encoder's `led` in `profiles.json`, set from the board view's encoder popover. Nothing saved changes, so no `EE_CLR`. Cost: up to three more lookups per encoder per rgb frame, and one more rpc per profile sync (on a change and every 1 s), ~0 scans (estimated).

### 5.8.0 (2026-12-11, encoder leds follow the turn)

minor: new `encoder_leds.c` draws the ring and top encoder leds (was `set_rgb_range` in `rgb_matrix_indicators_user`). After a step, the encoder's top leds (turning up) or bottom leds (turning down) fade in to its up or down colour (`*_UP_COLOUR`, `*_DOWN_COLOUR`, white and red by default) over `ENCODER_TURN_FADE_IN_MS` (60 ms), hold until `ENCODER_TURN_LED_MS` (300 ms) after the last step, then fade back over `ENCODER_TURN_FADE_OUT_MS` (300 ms); the rest stay its usual colour. A quarter of the ring (4 of 16), half of a top encoder (2 of 4). The up and down sides fade separately, so turning the other way crossfades them. Which leds are the top and which direction is up are per half and per encoder in the keyboard `config.h` (`*_ENCODER_TOP_A`, `*_ENCODER_UP_CW`), from the pcbs and the keymap; confirmed on the board by the user (2026-12-11). Each half reads its own steps from qmk's encoder queue, so nothing new goes over serial. ENC1 is now documented as the top lower encoder and ENC2 the top upper (from the loom and mainboard netlists). The still colours draw as before; white now shows as white on these leds instead of the base effect, though none of the defaults are white. Cost: one 8-byte copy of the encoder queue, a few multiplies per lit side and the same 24 led writes per rgb frame, timed from `g_rgb_timer` (~0 scans, estimated). Nothing saved changes, so no `EE_CLR`. Each half draws its own encoder leds, so flash both to see it on both.

### 5.7.1 (2026-12-11, issue 35, chip selects at boot)

patch: `backing_store_init` (`storage_eeprom.c`) drives `PMW33XX_CS_PIN` (E8) and `DISPLAY_CS_PIN` (C4) high along with the flash's own (B0). QMK reads the saved settings there, in `keyboard_setup`, before the pointing device and display drivers set those pins up; neither has a pull-up and the trackball shares spi1's miso with the flash, so a floating select could corrupt the boot read (issue 35's second lead: `OSL` dead for one boot, cleared by a re-flash without `EE_CLR`). Not yet confirmed: the issue is intermittent, so it needs a few days of flashes and replugs. Nothing saved changes, so no `EE_CLR`. Each half reads its own settings, so flash both.

### 5.7.0 (2026-12-11, meeting keys breathe)

minor: while the host reports a meeting, `MTG_MIC` and `MTG_CAM`'s red or green breathes: a raised cosine dips the brightness by `MEETING_PULSE_DEPTH` (30%, so 120 to 84) and back every `MEETING_PULSE_MS` (2 s), both keys in step. Idle white (no meeting, or no host) stays steady. The phase comes from `g_rgb_timer`, the rgb frame's timestamp, so it reads no timer; the cost is one division and a few multiplies per rgb frame, not per scan (~0 scans, estimated). Nothing saved changes, so no `EE_CLR`. The keys are on the right half, so flashing it is enough to see it; flash the left too to keep the halves on one version.

### 5.6.0 (2026-12-11, the commit that adds `_PALETTE`)

minor: a new HID packet, `_PALETTE` (`0x0F`, keyboard to host): `type_id` is the sparkle palette (`UI_SPARKLE_*`), and the payload is laid out as `_WLED_SLEEP`'s (`data[4]` 1 for rainbow, `data[5..13]` three colours as rgb, from the shared `put_palette`). `palette_host_task` (`hid_functionality.c`, called from `ui_task` on the master) sends it when the palette changes, when the host's heartbeat starts, and every `PALETTE_RESEND_HEARTBEATS` (10) heartbeats; heartbeats do the counting, so it reads no timer (~0 scans: a bool and two compares per pass). qmk-hid-host saves it for its menu-bar app's "keyboard palette" colours; an older host ignores it. Nothing saved changes, so no `EE_CLR`. Only the master sends it: flashing the usb half is enough to see it; flash the other to keep the halves on one version.

### 5.5.0 (2026-12-10, meeting keys dim white)

minor: with no meeting state, `MTG_MIC` and `MTG_CAM` are drawn `MEETING_IDLE_COLOUR` (white) at `MEETING_IDLE_BRIGHTNESS` (a quarter of `MEETING_BRIGHTNESS`, so 30) over the ledmap's `___o___`, instead of dark. The keyboard can't tell no meeting from no host, so a stopped host shows the same. Nothing saved changes, so no `EE_CLR`. The keys are on the right half, so flashing it is enough to see it; flash the left too to keep the halves on one version.

### 5.4.1 (2026-12-10, meeting key leds)

patch: 5.4.0's meeting keys never lit. `meeting.c` found each key's led in `g_led_config.matrix_co`, but `keyboard.json` gives none of its 266 leds a matrix position, so every lookup was `NO_LED` and the leds were skipped. They're now found as the ledmaps find them: the keyboard's `LAYOUT` macro gives each matrix position its layout argument, and `LEDMAP` puts those in chain order (mic led 140, camera 144, the right half's top row). Nothing saved changes, so no `EE_CLR`. Each half colours its own leds and the keys are on the right, so flashing the right half is enough to see it; flash the left too to keep the halves on one version.

### 5.4.0 (2026-12-10, meeting keys)

minor, both halves, host: two new keycodes, `MTG_MIC` and `MTG_CAM` (appended to `CUSTOM_KEYCODE_LIST`, so the others keep their numbers), on `_QWERTY`'s right top row, second and third keys. On the master a press sends `_MEETING` (`0x0E`) type 1 or 2 to the host; the host's `_MEETING` type 0 reports the meeting's mic and camera state, and the keys' leds show it over the ledmap (red off, green live, `MEETING_*` in the keymap `config.h`) until `MEETING_STATE_TIMEOUT_MS` passes without one. The state reaches the slave in `ui_state_t`, which is why both halves need it. An older host ignores the keys, and their leds stay dark. Design: `meeting-controls.md`.

### 5.3.0 (2026-12-10, the commit that adds `___o___`)

minor: a new ledmap value, `___o___` (`{254, 255}`), draws its led black and stops the layer walk like a colour. Black itself can't do this, since hue 0 sat 0 is skipped and shows the base effect (issue 3 in `wont-do.md`). `_QWERTY`'s ledmap uses it for the unmapped keys: on the left, the top row's third to sixth keys and the home row's first key (under Tab); on the right, the top row's second and third keys. They're dark on every layer that doesn't colour them. `_NAV` maps the right's third key (`KC_SFTARROW_U`) without a colour, so it gets `___b___`, a new name for `{0, 0}`: it shows the base effect as before but stops the layer walk, so the `___o___` below doesn't darken it.

### 5.2.0 (2026-12-10, the commit that removes the top-row Chrome keys)

minor: on `_QWERTY`'s top row, `KC_TAB_L` and `AM_Toggle` (left, fourth and sixth keys), `KC_CHROMEWIN` and `KC_TAB_R` (right, second and third keys) are now `_______`. Their `ledmaps[]` entries, and the left's fifth key's, are `___t___` (were red, spring, spring, spring, green), so those LEDs show the base effect. The thumb `KC_CHROMEWIN` and `AM_Toggle`s and the encoder's tab left/right stay.

### 5.1.2 (2026-12-10, issue 30)

patch: `raw_hid_receive`'s `_TOGGLE_KB_RECT` handler called `set_oneshot_layer(4, …)`, a number left from when `_RECT` was layer 4; since layers were added, 4 is `_NAV`. It now uses `_RECT`. qmk-hid-host doesn't send this packet, so nothing changes on the board.

### 5.1.1 (2026-12-10, issue 31)

patch: there were three drag-scroll keycodes and only `DRG_TOG` (`DRAGSCROLL_MODE_TOGGLE`, `0xFFF1`) did anything; the keymap's `DRAG_SCROLL` and the board's `DRAGSCROLL_MODE`/`DRGSCRL` (`0xFFF0`) had no handler. Both are removed and `DRG_TOG` keeps `0xFFF1`. The keymap's custom keycodes after `KC_YAY` move down by one; profiles name them, and the host asks for the numbers on every connect, so only a profile that gives one as a raw number needs changing. The `KEYCODE` reply now lists the keyboard's own keycodes (just `DRG_TOG`) after the keymap's, so a profile can say `"keycode": "DRG_TOG"`; the wire format is unchanged, so the current host picks it up.

### 5.1.0 (2026-12-10, the commit that adds `_WLED_DRAGSCROLL`)

minor, host: a new raw HID packet, `_WLED_DRAGSCROLL` (`0x0D`), type_id 1 while drag-scroll is on and 0 when it goes off. `wled_dragscroll_task` (`hid_functionality.c`, called every scan from `matrix_scan_user`) reads `kb_get_pointer_dragscroll_enabled` and sends only on a change, and again after a WLED wake, like the mouse packet. qmk-hid-host pulses wled-pipeline's dragscroll segment (id 5) orange with the toggled mouse's Fade; an older host ignores the packet, so nothing changes until it's updated.

### 5.0.1 (2026-12-10, the commit that fixes issue 41)

patch: `housekeeping_task_user` moves from `ui.c` to `keymap.c`, which calls each subsystem's task (`haptics_task`, `clock_task`, `app_profile_task`, then `ui.c`'s, now `ui_task`), like `keyboard_post_init_user` does for init. Before, all three ran from inside `ui.c`, so a build with `QUANTUM_PAINTER_ENABLE=no` failed to compile, and would have stopped passing buzzes to the other half and syncing the clock and app profile. The haptic functions only the config screen uses are guarded by `QUANTUM_PAINTER_ENABLE`. On this board the only difference is that those three tasks run before the display's work in each pass rather than partway through it.

### 5.0.0 (2026-12-09, the commit that adds the config screen's tabs and per-device haptics)

major: the keymap's eeprom moves from QMK's 32-bit user word to its user datablock (`EECONFIG_USER_DATA_SIZE` 16, `user_eeprom_t` in `keymap.h`), so each subsystem owns its own field (issue 6). The user word becomes the datablock's version stamp, so the first boot on 5.0.0 resets the datablock, and with it the sparkle palette, to the `config.h` default (once per half); nothing else is reset.

- The config screen's top row is a strip of tabs, `GENERAL`, `HAPTIC`, `MOUSE`, in place of the `SPI EEPROM LEFT`/`RIGHT` title, which becomes `GENERAL`'s first line (`EEPROM   SPI LEFT`). The screen opens on `GENERAL` with the strip highlighted; up/down go between the strip and the tab's lines, left/right on the strip change tab. The `HAPTIC` line (QMK's saved effect) is gone; the trackball CPIs move to `MOUSE`.
- Four haptic devices, each with its own effect: the ring encoder, the upper and lower top encoders (shared by both halves), and the keys (combos too). Defaults are `HAPTIC_*_EFFECT` in the keymap `config.h` (all `SHARP_CLICK_100`, the old `DRV2605L_DEFAULT_MODE`, so nothing feels different until changed); left/right on a `HAPTIC` line step that device's effect through the library (0 `off` to 123), play it on both halves, and save it to both halves' datablock. Which encoder is which is `ENCODER_INDEX_*` in the keyboard `config.h`.
- A buzz for the slave's half now goes over a new one-byte RPC, `RPC_ID_USER_HAPTIC_PLAY`, instead of core's `split_haptic_play`: the slave's end of core's transaction calls `haptic_set_mode()`, which would write its eeprom on every switch between devices with different effects. One transaction per slave buzz, where core's sent two (the effect, then its reset).
- The ui sync gains the tab and the four effects (16 bytes to 21). New RPC and synced struct: both halves.

### 4.6.0 (2026-12-09, the commit that brings back the trackball CPIs)

minor: the config screen gets back its `R BALL`, `L BALL` and `DRAGSCRL` lines (removed in 3.2.0 for room), after `HAPTIC`, now adjustable: left/right step the CPI by the PMW3360's increment (`PMW33XX_CPI_STEP`, 100) between `PMW33XX_CPI_MIN` and `_MAX` (100-12000), stopping at the ends. It applies at once through `pointing_device_set_cpi_on_side`, the same path as `DRG_TOG`, so no restart. The settings live in `arcboard_mk22.c` (`kb_get_cpi`, `kb_step_cpi`), saved one byte each in the eeprom's kb block, where 0 (an untouched block, or `EE_CLR`) means the `config.h` default; nothing else used that block, so no settings reset. The master's settings ride the `kb_config` sync (1 byte to 4) and the slave saves them too, so either half can be the master next. With 11 lines and 8 rows the middle now scrolls, by one line once the highlight would leave it; the scroll is a new ui sync field. Both synced structs changed: both halves.

### 4.5.0 (2026-12-09, the commit that adds the config screen's dpad)

minor: the right dpad on `_MGMT` is `UI_CFG_UP`/`RIGHT`/`DOWN`/`LEFT` (new keycodes, appended to the keymap's list). While the config screen is up, up and down move an inverted highlight over its lines, stopping at the ends; left and right step the highlighted line's setting, which so far only `SPARKLE` has (the palette, round in either direction, saved like `UI_PALETTE`'s). The `SPARKLE` line is redrawn when the palette changes. Outside the config screen the four keys do nothing (they were arrows through to `_QWERTY`). The screen opens on the top line and no longer closes on any key press: only `UI_CONFIG` again, or `_MGMT` going off (any other layer key, or `TG(_MGMT)`), closes it. The highlighted line is a new field in the ui sync, so both halves highlight the same line: both halves.

### 4.4.0 (2026-12-09, the commit where `_MGMT` locks on)

minor: the two `_MGMT` keys on `_NAV` are `TG(_MGMT)` instead of `OSL(_MGMT)`, so the layer stays on after `_NAV` is released and through any number of `_MGMT` keys. `process_record_user` turns `_MGMT` off when any other layer key is pressed (`MO`, `OSL`, `TG`, `TO`, `DF`, `LM`, `TT`, or `LT` to a layer other than 0), and that key then works as normal, so `MO(_NAV)` both unlocks and opens nav. Doesn't depend on keymap oneshot settings (issue 35). Master only, nothing synced changes.

### 4.3.1 (2026-12-09, the commit that adds issue 35's diagnostic)

patch: a diagnostic for issue 35 (oneshot dead until `EE_CLR`). The config screen gets an `EE` line: `EE <keymap settings> L<log entries played back at boot> B<erases during that playback> R<failed reads> V<writes that didn't read back>`. `storage_eeprom.c` now reads back every write it makes to the settings store and counts mismatches; nothing it stores or returns changes. `keyboard_pre_init_kb` marks the end of the boot playback. Healthy: `1400`, an `L` of about 7 or more (estimated: the entries a reset writes, plus one per setting changed since), and zeros elsewhere. Each half counts its own store. Nothing synced changes.

### 4.3.0 (2026-12-09, the commit where WLED sleeps on every sleep)

minor: the master sends `_WLED_SLEEP` whenever the keyboard goes to sleep (`ui_asleep()`: the screen timeout, `UI_SLEEP` or `KC_MACLOCK`) and the wake when it wakes, from `wled_sleep_task` next to `rgb_sleep_task`; before, only `KC_MACLOCK` sent it. The packet is unchanged, so the current qmk-hid-host works. Master only, nothing synced changes. Goes with wled-pipeline's base segment going dark, so the whole strip only lights up while asleep.

### 4.2.2 (2026-12-09, the commit that pads `SYNCING`'s dots)

patch: the slave's `SYNCING` message pads its dots to three with spaces, so it's always the same length. It's centred as a whole, so before this the word moved half a character on each dot. Slave only, nothing synced changes.

### 4.2.1 (2026-12-09, the commit where `SYNC FAILED` pulses)

patch: the slave's message area shows `SYNC FAILED` as a filled cell, like the master's appsense cell when it loses qmk-hid-host: the same orange pulse while the fins flash red (`SYNC_FAIL_FLASH_MS`), then solid red for `SYNC_FAIL_NOTICE_MS`. Slave only, nothing synced changes.

### 4.2.0 (2026-12-09, the commit that removes the config screen's stress run)

minor: opening the config screen no longer rewrites the 8 KB test file back to back for 10 s (`storage_fs_stress`, `STORAGE_FS_STRESS_MS`, the `FILES` line's `writing <n>`, from 3.3.0). Host requests were only answered between rewrites, so a sync then crawled or got "no reply" (issue 40). `INFO` keeps state 4 (stress-testing) in its numbering but never reports it. The fins' bar: once storage says the data is done, the remaining fins fill by `SYNC_MIN_MS` alone instead of the time estimated from the last sync's speed, which after one slow sync held a finished one on the fins for up to 20 s (issue 38). Goes with qmk-hid-host retrying a failed sync after 1 s instead of 30 s (issue 39). No synced struct changed: only the half with USB needs it; flash both so either can be.

### 4.1.0 (2026-12-09, the commit where the sync bar ends at `SYNC_END`)

minor: a host sync's bar counts only the host's bytes and ends at `SYNC_END`. The copy to the other half (still 2 s after the host goes quiet, ~1 KB/s) runs afterwards in the background, off the bar, so a sync shows done roughly 8-9 s sooner for a 6.5 KB profile edit (estimated). The bar's shortest run is 2 s instead of 6 s (`SYNC_MIN_MS`), with the filling fin blinking 250 ms on/off instead of 750 ms (`SYNC_BLINK_MS`), so a quick sync isn't held on the fins. A failed copy never failed the sync, so nothing that showed before is lost; `INFO` and the config page still report the other half's state. `STORAGE_SYNC_COPY_WAIT_MS` is gone. Goes with qmk-hid-host's faster syncs (1.5 s debounce, no 10 ms sleeps per packet), which work with older firmware too. No synced struct changed: only the half with USB needs it; flash both so either can be.

### 4.0.0 (2026-12-09, the commit that turns `STORAGE_EEPROM` on)

major: phase 8 of `keyboard-files.md`. `STORAGE_EEPROM` defaults to `yes` (keyboard `rules.mk`), so QMK's settings live on the SPI flash (3.7.0's backing store) instead of the MCU's last flash sector. Every setting (palette, haptics, RGB and the rest) starts from its default once. Turned on before the "chip has proven itself" checks were done, by the user's decision; the trial on 3.7.0 passed. Both halves: each half keeps its own settings, so a half left on 3.x keeps the internal store. To go back: `STORAGE_EEPROM=no ./build.sh flash` on both halves (or change the default in `rules.mk`), which finds the internal settings as they were. If `OSL` taps do nothing after switching (a half read QMK's keymap settings as zero, issue 35), `EE_CLR` on that half fixes it.

## 3.x: app profiles

### 3.7.0 (2026-12-09, the commit that adds `storage_eeprom.c`)

minor: phase 7 of `keyboard-files.md`, built but **off**. `STORAGE_EEPROM = yes` (keyboard `rules.mk`, which includes `storage_eeprom.mk`) moves QMK's settings from the MCU's last flash sector to a 64 KB block of the SPI flash just after LittleFS, through a custom wear-leveling backing store (`storage_eeprom.c`). Turning it on resets the settings once, and is a major change. With it off, what changes is that every chip command in `storage_flash.c` now takes a lock and only goes ahead on an idle chip, so two users (the file thread and the main loop's settings) can share it; the file thread waits for the chip to go idle before retrying. No synced struct changed.

### 3.6.2 (2026-12-09, the commit that caps the sync bar)

patch, issue 34. The copy to the other half waits up to 5 s for each reply instead of 1 s (`STORAGE_SPLIT_TIMEOUT_MS`): a `COMMIT` there (read-back, 6 renames, generation) took longer, `INFO` showed `commit on the other half: no reply`. While it waits, the file thread now answers host requests, so a slow copy doesn't hold the host up. The fins' bar runs between `SYNC_MIN_MS` and `SYNC_MAX_MS` (20 s), the learned speed is kept between `SYNC_MIN_BYTES_PER_S` and `SYNC_MAX_BYTES_PER_S`, and each phase starts from the same clock reading it's measured against: one slow sync (waiting on its copy) had stretched the next bar until it seemed stuck on the first fin. The half with USB needs it; flash both so either can be.

### 3.6.1 (2026-12-09, the commit where `INFO` reports copy failures)

patch: diagnostics for issue 34. The copy to the other half records its last failed request (which request, on which half, and the answer or "no reply"), and `INFO` reports it in bytes 22-23; `keyboard-files.swift info` prints it. No behaviour change. Only the half with USB needs it.

### 3.6.0 (2026-12-09, the commit that adds `sync_ui.c`)

minor: phase 6 of `keyboard-files.md`. The host announces each sync with `_FILES` `SYNC_BEGIN` (bytes to push and pull) and `SYNC_END`; the keyboard counts the bytes moved (including the copy to the other half) and the fins become one orange progress bar for the whole sync, paced by time as well as bytes (at least 6 s). Done: all four pulse and fade; failed: red flashing for 3 s. The slave's row C is now a message area (`SYNCING…`, `SYNC FAILED`, `SYNCFAILS n`) instead of its scan count, and the config screen gains a `SYNCFAILS` line. Host: needs qmk-hid-host with `sync_begin`/`sync_end` for the bar; an older host gets no bar. Both halves: the UI sync struct gained the sync state.

### 3.5.0 (2026-12-09, the commit that adds `storage_replicate.c`)

minor: phase 5 of `keyboard-files.md`. The half with USB copies the host's files to the other half's chip, over a new split RPC (`RPC_ID_KB_STORAGE`) carrying the same file protocol, so whichever half is plugged in has them. Each file goes in whichever direction has the newer host mtime. It runs 2 s after a host commit or delete, once a minute, and 10 s after a failed try; each RPC is 10 ms apart while copying. `INFO` byte 21 reports the other half (same files, copying, failed). Both halves: a new RPC ID, so flash both. Checked on the board 2026-12-09: files copied across, matched on both halves, and an edit made with either half plugged in reached the other.

### 3.4.0 (2026-12-09, the commit that adds `storage_files.c`)

minor: phase 3 of `keyboard-files.md`. The half with USB answers raw HID `_FILES` (`0x0C`) requests: info, list, meta, write (begin, data, commit, abort), read, delete and format, for files in `/host`, keeping 5 older versions of each. `claude-tools/keyboard-files.swift` drives it from the terminal. A chip that has LittleFS on it but won't mount is no longer formatted automatically: it's reported, and only `format` wipes it. Host: qmk-hid-host doesn't use it yet and ignores the new type. No synced struct changed: halves can be flashed one at a time. Checked on the board 2026-12-09: put, ls, get (byte-identical), versions; ~6.5-8 KB/s writing, ~10 KB/s reading; a cable pull mid-write left the old version intact.

### 3.3.0 (2026-12-09, the commit that adds `storage_fs.c`)

minor: phase 2 of `keyboard-files.md`. Once the chip passes its self-test, a ChibiOS thread mounts LittleFS (v2.11.3, copied into `littlefs/`) on the first 4 MB of the chip, formatting it the first time, counts the boot in `/sys/boots`, and writes and checks an 8 KB test file. Opening the config screen rewrites the test file back to back for 10 s, so `SCANS` shows the scan rate while it writes. The config screen's new `FILES` line shows boots, space used and the last write time, or where it failed. No synced struct changed: halves can be flashed one at a time. Checked on the board 2026-12-09: both halves mount, count boots across a replug and write 8 KB in ~253 ms; `SCANS` ~300-400 lower while writing and ~100 lower idle (`performance.md` item 8, parked).

### 3.2.0 (2026-12-09, the commit that adds `storage.c`)

minor: phase 1 of `keyboard-files.md`. Each half tests its own W25Q128 SPI flash about 5 s after boot (id, erase, blank check, write, read back, on the chip's last sector) and the config screen shows the result on a new `FLASH` line. The three trackball CPI lines are gone from the config screen to make room. No synced struct changed, so the halves can be flashed one at a time; flash both to test both chips. Checked on the board 2026-12-09: right `ok 46ms`, left `ok 45ms`.

### 3.1.0 (2026-12-09, the commit that adds `_WLED_SLEEP`)

minor: `KC_MACLOCK`'s sleep also sends `_WLED_SLEEP` (`0x0B`) with the sparkle palette as three rgb colours, and a wake packet when the keyboard wakes, after which it resends the WLED layer colour and mouse state. Host: needs qmk-hid-host with `_WLED_SLEEP` handling for the strip to sleep; an older host ignores the packet. One half is enough (no synced struct changed), but flash the master.

### 3.0.0 (2026-12-08, the commit that removes the per-app layers)

major: the AppSense app ID packets (`0x01`) are no longer handled, so the host must be the one that pushes app profiles (qmk-hid-host `499072c` or later). Both halves: the UI sync struct lost its app field.

- per-app layers `_VSCODE`, `_FUSION`, `_CHROME`, `_KICAD` removed, with their ledmaps, dpadmaps and encoder maps; their behaviour lives in qmk-hid-host's `profiles.json` (app profiles phase 3)
- layers renumbered: `_APP` 1, `_MOUSE` 2 (`AUTO_MOUSE_DEFAULT_LAYER`), `_SYMBOLS` 3, `_NAV` 4, `_RECT` 5, `_MGMT` 6
- the keyboard lists its custom keycodes by name when asked (`_PROFILE` subtype `KEYCODE`, `0x06`); the enum is now `CUSTOM_KEYCODE_LIST` in `keymap.h`, same order and values
- the config screen shows the profile's label in place of the app ID

## 2.x: the WLED rework onward

### 2.8.0 (2026-12-08, the commit that adds `app_profile.c`)

minor: a new HID packet the current host doesn't send, so nothing changes until a profile is pushed. Both halves: new split RPC (`RPC_ID_USER_APP_SYNC`). Host: qmk-hid-host needs phase 2 of `app-profiles.md` to send profiles; until then `claude-tools/app-profile-push.swift` does.

- `_APP` layer (app profiles, phase 1): keycodes for any key or encoder direction, dpad led colours, a label and a colour, pushed over raw HID type `_PROFILE` (`0x0A`) and acked; swapped in once every key is up; synced to the slave
- layers from `_MOUSE` up move one higher (`_MOUSE` is 6, `AUTO_MOUSE_DEFAULT_LAYER` with it); the old app layers stay, and WLED only uses the layer colour, so the current host is unaffected

### 2.7.0 (2026-12-08, the commit that adds `VERSION`)

minor: the screen shows something new.

- the version is semver, kept in `VERSION` and bumped with `claude-tools/bump-version.sh`; this file logs releases
- the version line reads `v2.7.0+<first 6 of the git hash>` instead of `v1.0` and the build date and time

### 2.6.0 (2026-12-07, `45318db9f5`..`7df46d8eb2`)

minor: three features, none needing other changes.

- `KC_MACLOCK` also puts the keyboard to sleep (no screensaver); sleep requests wait until every key is up, so the release doesn't wake it
- blue/grey sparkle palette, added last in the `UI_PALETTE` cycle so saved palettes keep their meaning (EEPROM-compatible, so not major)
- slave clock moved from the appsense cell to an overlay on the sparkle panel, in Avenir Next Bold with an outline; hidden on bongocat

### 2.5.0 (2026-12-06, `2270e69767`)

minor.

- while the master is in its bootloader, the slave's fins pulse in a wave front to back, with a pause between waves

### 2.4.1 (2026-12-06, `ff62f25db9`)

patch: fixes issue 28. the hold came in with 1.4.0's logo hold during boot.

- a master booted or reset without the slave held the startup screen forever and never chimed. it now finishes the startup alone and plays its melody; both halves still chime when the slave connects

### 2.4.0 (2026-12-06, `469b3fa6c0`)

minor. **both halves** (new clock sync RPC). **host**: the time comes from qmk-hid-host's `_CLOCK` (`0x09`) packet; without it the clock runs from the RTC but is never set.

- `HH:MM` clock on the slave, kept in each half's RTC (LSE + CR2032), set from the host and synced master to slave

### 2.3.0 (2026-12-06, `5319bea2a0`)

minor. **host**: new `_SCREENSAVER` (`0x08`) packet; an older host ignores it.

- `UI_SLEEP` also starts the macOS screensaver

### 2.2.0 (2026-12-06, `516bf56624`..`0e9e8ae226`)

minor. **both halves**: the startup time was added to the UI sync struct.

- startup charge-up: key rows then fins light in turn, timed to the startup screen hold
- both halves start the startup screen, lights and chime at one shared moment

### 2.1.0 (2026-12-06, `dc3fa45e7a`..`86ede7a99b`)

minor. **host**: `_WLED_MOUSE` gains a third state (2, toggled on), which the host turns into a pulse.

- the WLED mouse segment pulses while the automouse is toggled on
- startup and flashing logos 20% smaller so they clear the layout border
- `SUP_ALT_TAB` temporarily also on the right hand, until the left paddle's FFC is replaced (issue 25)

### 2.0.1 (2026-12-05, `e986643815`)

patch: fixes issue 24.

- after `EE_CLR` or a soft reset, the right half's DRV2605L could come back stuck. `keyboard_pre_init_kb` now holds the haptic rail and SDA/SCL low before powering it
- right-half bootmagic (right Space), which the investigation needed

### 2.0.0 (2026-12-05, `3318ded480`..`c94eb491ff`)

**major**: qmk-hid-host and wled-pipeline had to change with it. Against a 1.x host and WLED presets, the layer numbers point at the wrong presets and the mouse segment is driven wrongly.

- new `_WLED_MOUSE` (`0x07`) packet: the mouse segment snaps on with the automouse and fades out with the fin
- the `_WLED` layer packet no longer reports the mouse layer (it has its own packet), and carries the layer's RGB colour, so WLED no longer needs a preset per layer. **Breaking**: the same packet means something different. Fixes issue 21
- layers renumbered: the app layers sit just above `_QWERTY`, below the held layers, so holding nav or symbols in an app wins. **Breaking**: the layer number sent to WLED changed. Fixes issue 23
- fixed WLED flashing between layers during app switches

### 1.4.0 (2026-12-05, `3e5fdf6c91`..`6309b8464f`)

minor. **both halves**: sleep state added to the UI sync.

- sleep on `UI_SLEEP` or after `SCREEN_TIMEOUT`, with a whole-board sparkle effect
- every whole-screen change fades through the backlight; the QMK logo is held during boot
- better disconnected-state animation
- fixed sleep-mode flicker at low brightness

## 1.x: the Quantum Painter UI

### 1.3.0 (2026-12-03, `2fd0fee9b5`)

minor.

- `AM_Toggle`: automouse manual toggle
- the alt-tab keys no longer end or extend the automouse

### 1.2.0 (2026-12-01, `624ab4d230`)

minor.

- haptics only fire on the half the key is on (`HAPTICS_PER_HALF`), with no extra serial traffic; haptic setup moved to its own file

### 1.1.2 (2026-12-01, `3d55d42f85`..`a55ba5ba16`)

patch. **both halves**: the serial speed changed back.

- split serial back from 2 Mbaud to 1.2 Mbaud: 2 Mbaud made the slave flicker and send stray commands
- trackball `PMW33XX_CPI` 600 → 500, for cursor overshoot
- issue 2: a keymap can add mouse keycodes (`is_mouse_record_user` was unreachable)
- issue 10: raw HID rebroadcast filter used mk19's product ID
- appsense cell blanked on the slave, which has no host state; layer text centred
- build time added to the version line
- unused LVGL config removed

### 1.1.1 (2026-11-29, `c820e3f2d2`..`d82707e30a`)

patch: cosmetic.

- app name taken out of the top row, layer label bigger, bottom row moved clear of the bezel

### 1.1.0 (2026-11-29, `355245ffe1`)

minor: no new features, but a large measured gain (scan rate ~1,900 → ~4,100/s, on the `SCANS` label). **both halves**: matrix state sync off and serial at 2 Mbaud.

- settle delay only after columns with a key down, `-O2`, forced resync throttle, matrix mirroring off, display SPI at 42 MHz

### 1.0.0 (2026-11-29, `0de480a284`..`e08c2696f3`)

**major**: the first build that called itself v1.0, and the first with user EEPROM settings (a fresh layout; nothing earlier was saved). **both halves**: new UI sync RPC.

- Quantum Painter UI rebuilt: app | layer, mouse lock | drag-scroll, middle panel, scans | appsense heartbeat
- panel modes: colour sparkle and bongocat (the wpm graph and blank panel were tried and removed the same day)
- sparkle palettes, saved to EEPROM on both halves
- config screen showing this half's EEPROM
- no-connection panel when the split link is down

## 0.x: bring-up

### 0.6.0 (2026-11-28, `48f1fff823`..`e09ce08d47`)

minor. **both halves**: piezo sync RPC.

- piezo startup chime as a duet (master melody, slave harmony), with `song_tool.py`
- DRV2605L haptics
- the automouse fin fades out
- encoder filter work against phantom steps on the long loom

### 0.5.0 (2026-11-25..27, `531258b62f`..`1a509215af`)

minor.

- dpad brightness and per-layer dpad ledmaps
- oneshot fins fade out over the oneshot timeout; separate fin brightness
- per-side ring colours
- drashna drag-scroll module removed, own `DRG_TOG` kept

### 0.4.0 (2026-11-24, `d90561ca7a`..`861a43d689`)

minor.

- LED code reorganised; encoder brightness and per-segment brightness in the keymap
- left trackball: always scroll, own CPI, doesn't trigger the automouse
- indicator fins (layer, shift, cmd, mouse) with pulsing

### 0.3.1 (2026-11-23..24, `0e37d7ad08`..`4fe119a4f3`)

patch.

- indicator LED fix; missing logo LEDs added

### 0.3.0 (2026-11-23, `241c81d11a`..`ee72f1d3c6`)

minor.

- keymap rework and a working LED layout in `keyboard.json`

### 0.2.1 (2026-08-04, `25016e97c6`)

patch.

- right-half RGB matrix fixed (the total LED count was wrong)

### 0.2.0 (2026-08-03, `b8f3738411`..`60b3519502`)

minor. **both halves**: split serial set up.

- matrix, encoders and ledmaps working; raw HID (appsense, heartbeat, WLED layer); split serial and the right half's RGB in progress

### 0.1.0 (2026-07-06, `1388867c15`)

- first commit: pins, `keyboard.json`, keymap skeleton, ported from mk20
