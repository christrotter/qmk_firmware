# Improvements: made, tried, ideas

A running list of what the mk22 setup does, what was tried and taken out, and ideas not yet done. It covers three repos:

- **firmware**: this folder (`qmk_firmware`, branch `arcboard-series`)
- **qmk-hid-host**: `~/git/qmk-hid-host` (branch `arc-hid-host`), the macOS host app: AppSense, relay, WLED calls, screensaver
- **wled-pipeline**: `~/git/wled-pipeline`, which generates and deploys the WLED strip's segments and presets. Only its entries that also need the keyboard or the host are here; its own are in its `improvements.md`

How to keep it up to date:

- Update this file in the same change as the work: a new feature goes under **Current feature set**; a feature taken out moves to **Tried and removed**; an idea raised in conversation goes under **Ideas** straight away, even if it's half-formed.
- One line per entry, with the date (or commit) and repo when it isn't this one. The detail lives in `readme.md`, the keymap docs, `performance.md` or the other repo; link to it rather than repeating it.
- This file is about features. Bugs go in `issues.md`, rejected fixes in `wont-do.md`, scan-rate items in `performance.md`. An idea that's also tracked there gets a pointer here, not a copy.
- When an idea is done, move it to the feature set. When it's dropped, move it to **Tried and removed** (if it was tried) or delete it with a note in `wont-do.md` (if it was ruled out without trying).
- An idea the user wants done next gets **Do next** in its Idea cell, with who and when ("**Do next** (the user, 2026-12-18)"); qmk-hid-host's `ok-whats-next` skill lists these right after open bugs. Remove the flag when the idea moves to the feature set.
- Sub-groups are free to change as the list grows.

Dates are from git history; entries before 2026-12-01 were reconstructed from commit messages and code on 2026-12-06.

## Current feature set

### Hardware (per half)

Full list and PCB links in `readme.md` ("Features", "Links").

- STM32F407 mainboard (`arcboard-stm32-mk2`) with tinyuf2, 16 MB SPI flash, handedness pin, RTC with CR2032, protection circuits, SWD and I2C broken out, onboard and remote boot/reset buttons
- single 60-pin FFC loom (`arcboard-mk22-ffc`) to every peripheral board; JST-PHD for USB and the bottom shell
- 4x6 + 5 thumbs (Cyboard), 3 paddles, 5-way dpad, 2 top encoders + 1 ring encoder, PMW3360 trackball, four-fin indicator array, LED wing panel with logo
- ST7789 240x280 IPS display, PWM backlight
- piezo with a tuned resonator chamber, PAM8302 amp off the DAC
- DRV2605L + LRA haptics
- foaming TPU palm rest and feet; no heat-set inserts
- SPI flash self-test (W25Q128, `storage.c`): each half checks its chip after boot, result on the config screen; phase 1 of [`keyboard-files.md`](keyboard-files.md) (2026-12-09, 3.2.0; both halves pass, erase 45–46 ms)
- LittleFS on the SPI flash, on its own thread: mounts, counts boots, writes and checks a test file, `FILES` line on the config screen; phase 2 (2026-12-09, 3.3.0)
- raw HID file protocol (`_FILES`, `0x0C`): list, meta, write with checked commit, read, delete, format, 5 older versions per file; `claude-tools/keyboard-files.swift`; phase 3 (2026-12-09, 3.4.0)
- host sync engine (qmk-hid-host `src/sync/`): profiles, history and config backed up to the keyboard and pulled on another Mac; three-way merge per profile, conflicts handed to the menu-bar app; phase 4a (2026-12-09, checked with the keyboard). Faster since 2026-12-09: backs up 1.5 s after a change (was 5 s, checked every 500 ms), and the HID write and read threads no longer sleep 10 ms per packet; quick saves don't queue up: a push whose file changes mid-way is dropped and the latest sent instead (issue 37); a failed try is retried after 1 s, doubling to 30 s while failures repeat (was 30 s at once, issue 39)
- menu-bar app: "Keyboard backup" status lines and an icon badge, conflict alerts showing both sides, Keyboard Backup History window with restore; editor history capped at 5 per profile (qmk-hid-host `macos/Sync.swift`); phase 4b (2026-12-09, checked); Sync Now in the App Profiles tab's bottom section, which has the host compare every file at once (`sync-request.json`, 2026-12-12)
- both halves keep the host's files: the half with USB copies them to or from the other half over a split RPC, newer wins; phase 5 (2026-12-09, 3.5.0, checked on the board)
- a host sync on the board: the fins as one orange progress bar for the whole sync (host `SYNC_BEGIN`/`SYNC_END`), red flash on failure, the slave's row C a message area (`SYNCING...`, `SYNC FAILED`, `SYNCFAILS n`) instead of its scan count, `SYNCFAILS` on the config screen; phase 6 (2026-12-09, 3.6.0-3.6.2, both repos, checked on the board). Since 4.1.0 the bar ends when the half with USB has the files; the copy to the other half runs afterwards in the background. Since 4.2.0 a finished sync is never held on the fins by a slow one before it. Since 4.2.1 the slave's `SYNC FAILED` pulses orange, then goes solid red, like a lost appsense
- settings on the SPI flash (`STORAGE_EEPROM`, on since 4.0.0; `rules.mk` says how to turn it off): a custom wear-leveling backing store, and a chip lock so the settings and the file thread can share it; phases 7 and 8 (2026-12-09, 3.7.0 built, 4.0.0 on)

### Keymap and input

- layers: `_QWERTY`, `_APP` (app profiles, below; replaced the per-app layers in 3.0.0), `_MOUSE`, `_SYMBOLS`, `_NAV`, `_RECT`, `_MGMT`. App layers sit just above the base so held layers win (2026-12-05, issue 23)
- `_MGMT` key on `_NAV` (both top corners) locks the layer on until any other layer key is pressed, which then does its own thing (`TG(_MGMT)`, was `OSL`) (2026-12-09)
- home row mods (`HOME_*`), oneshot shift/cmd with `ONESHOT_TAP_TOGGLE`
- tap-hold keys: `n` hold = cmd+shift+n, play hold = next track, `KC_YAY` types `\o/`
- `ALT_TAB` / `SFT_ALT_TAB` / `SUP_ALT_TAB` hold cmd for 1 s so repeated taps walk the app switcher; they don't end or extend the automouse (2026-12-03)
- `KC_FINDER` (Spotlight); `KC_PD_LAYER`, which cycled the foot pedals' layer over the relay, does nothing since pedals 1.3.0 (the pedals follow this keyboard's layers)
- paddles and dpad in the matrix; matrix mirroring off (`performance.md` 3b)
- bootmagic on the first thumb key of the USB half

### Pointing

- right trackball: mouse at `PMW33XX_CPI` 500 (lowered from 600 for overshoot, 2026-12-01), drag-scroll toggle (`DRG_TOG`) at `DRAGSCROLL_CPI` (2026-11-24)
- trackball CPIs (`R BALL`, `L BALL`, `DRAGSCRL`) set from the config screen's dpad, live, in steps of 100, saved on both halves; the `config.h` values are the defaults (2026-12-09, 4.6.0)
- left trackball: always scroll, own CPI and divisor, doesn't trigger the automouse (2026-11-24)
- automouse layer, with a manual toggle (`AM_Toggle`) (2026-12-03)
- `MOUSE LOCK` / `DRAGSCROLL` shown on the display

### Encoders

- encoder map per layer: alt-tab, media, volume, Chrome tab left/right, page up/down
- custom `encoder_driver_task` with a time filter (`ENCODER_FILTER_MS`) and MCU pull-ups off, fixing phantom steps on the long loom (2026-11-28 onward)

### Display and UI

Detail in `readme.md`, "display".

- startup screen: version, QMK logo, held until the link is up and at least 2 s (2026-12-05)
- version line `v<semver>+<first 6 of the git hash>` on the startup, flashing and config screens, replacing the build date and time (2026-12-08)
- startup charge-up: key rows then fins light in turn, timed to the screen hold (2026-12-06)
- startup sync: both halves start screen, lights and chime at one shared moment (2026-12-06)
- startup alone: a master booted without the slave finishes the startup and plays its melody solo, instead of holding the logo until the slave connects (2026-12-06)
- normal layout: app | layer, mouse lock | drag-scroll, middle panel, scan rate | `APPSENSE` heartbeat cell (2026-11-29)
- middle panel modes (`UI_MODE`): colour sparkle, bongocat with alternating paws (2026-11-29)
- sparkle palettes (`UI_PALETTE`): eight, saved to EEPROM on both halves (2026-11-29, blue/grey added 2026-12-07)
- `APPSENSE` heartbeat: green, pulsing orange, then red; master only (2026-11-29, slave cell blanked 2026-12-01)
- clock on the slave, overlaid on the middle of the sparkle panel (hidden on bongocat), white with a 3px black outline, in Avenir Next Bold at 52px (moved from the appsense cell 2026-12-07): `HH:MM` 24h from each half's RTC (LSE + CR2032), set from qmk-hid-host's time and synced master to slave; bold (2026-12-06, both repos)
- no-connection panel when the split link is down (2026-11-29, animation improved 2026-12-05)
- config screen (`UI_CONFIG`): this half's EEPROM decoded; since 5.0.0 on tabs (`GENERAL`, `HAPTIC`, `MOUSE`) along the top row, chosen with left/right on the strip; since 4.3.1 an `EE` line with the settings store's boot playback and write checks (issue 35's diagnostic, to come out once it's solved); since 4.5.0 the right dpad on `_MGMT` moves an inverted highlight over its lines and left/right step the highlighted setting (the sparkle palette; since 4.6.0 the three trackball CPIs, with the screen scrolling), and only `UI_CONFIG` or leaving `_MGMT` closes it
- flashing screen on `QK_BOOT`, mirrored on the other half, with boot gradient on the fins (2026-12-05); a red DO NOT UNPLUG THE CABLE band since 5.12.1, blinking on the other half (2026-12-13)
- the other half's boot fins pulse in a wave rolling front to back, with a pause between waves, while it waits for the usb half (2026-12-06)
- backlight fades on every whole-screen change, hiding the full-screen draw (2026-12-05)
- `SCANS` scan-rate label (`DEBUG_MATRIX_SCAN_RATE`)
- VT323 font, logos and bongocat sprites converted with QP tools; text padded and only changed labels redrawn

### RGB

Detail in `readme.md`, rgb section.

- per-layer ledmaps for keys/thumbs (`ledmaps[]`) and dpad (`dpadmaps[]`), with `___t___` fall-through (2026-11-25); `___o___` turns a led off, used for unmapped `_QWERTY` keys (2026-12-10, 5.3.0)
- per-side ring and encoder colours (2026-11-27), per-segment brightness defines (2026-11-24/25)
- encoder leds that follow the turn: after a step, the ring's top or bottom quarter and a top encoder's top or bottom half fade in to its up or down colour, hold 300 ms from the last step and fade back (fade in and out each configurable), the rest its usual colour; each half reads its own steps, nothing over serial (2026-12-11, 5.8.0, confirmed on the board). Details: `readme.md` (RGB)
- encoder colours from app profiles: a profile sets each encoder's own colour and its colour per turn direction, in the menu-bar app's board view (an encoder's popover) or list; the slave gets its half's over a new rpc (2026-12-11, firmware 5.9.0 and qmk-hid-host, confirmed on the board). Details: [`app-profiles.md`](app-profiles.md) ("The profile file")
- encoder colours by layer: every layer can set the ring's and top encoders' own colour and each turn's, as a profile can, in `layers.json` (`encoderLeds`) or from the menu-bar app's base layer editor (an encoder's popover: LED still, turning ⟲, turning ⟳) through the layers overlay; taken from the layer stack like a key led, `_APP`'s from the profile, `config.h`'s below the bottom layer (the user's ask, 2026-12-15, firmware 5.17.0 and qmk-hid-host; built, not yet checked on the board). Details: [`layers-overlay.md`](layers-overlay.md), `readme.md` (RGB)
- four indicator fins: layer colour, shift, cmd, mouse. Oneshots fade out over `ONESHOT_TIMEOUT`; the mouse fin fades over the automouse timeout and is synced to the slave (2026-11-24 to 2026-11-28)
- whole chain layout in `config.h` segment defines, with a build-time check against `keyboard.json`
- startup and boot fin gradients from the current sparkle palette

### Sleep

Detail in `keymaps/christrotter/sleep-mode.md`.

- sleep after `SCREEN_TIMEOUT` (15 min) or at once on `UI_SLEEP` (2026-12-05)
- whole-board `SLEEP_SPARKLE` custom effect in the sparkle palette; six QMK built-ins compiled in as alternatives (2026-12-05)
- `UI_SLEEP` starts the macOS screensaver via qmk-hid-host (2026-12-06, both repos)
- `KC_MACLOCK` (`_NAV`) also sleeps the keyboard, without the screensaver (2026-12-06)
- every sleep (`SCREEN_TIMEOUT`, `UI_SLEEP`, `KC_MACLOCK`) also sleeps the WLED strip: the whole strip twinkles (Twinklefox) in the sparkle palette until the keyboard wakes, then goes back to how it was (2026-12-09: `KC_MACLOCK` only in firmware 3.1.0 and qmk-hid-host, every sleep in 4.3.0; 2026-12-10, host only: a sixteenth as many new twinkles, lasting twice as long, at half the brightness; 2026-12-12, host only, checked on the strip by the user: Twinklefox instead of Colortwinkles, to look more like the keyboard's `SLEEP_SPARKLE`: each twinkle rises from black and fades out over ~5 s (3-9 s), fewer at once, "Cool" on so they don't drift red, a black background, so the palette's middle colour is left out)

### Audio

Detail in `keymaps/christrotter/songs.md`.

- startup chime as a duet: master plays melody, slave harmony (2026-11-28)
- chimes whenever the slave connects or reconnects, not only at boot; lands with the startup sequence (2026-12-06)
- `song_tool.py` checks songs and plays a stereo preview (2026-11-28)

### Haptics

Detail in `keymaps/christrotter/haptics.md`.

- per-key click, only on the half the key is on (`HAPTICS_PER_HALF`), with no extra serial traffic (2026-12-01); since 5.0.0 a slave buzz is one byte over its own RPC instead of core's split haptic sync, which would have written the slave's eeprom on every change of effect
- an effect each for the ring encoder, the upper and lower top encoders and the keys, set from the config screen's `HAPTIC` tab (played as it changes, saved on both halves); `HAPTIC_*_EFFECT` in `config.h` are the defaults (2026-12-09, 5.0.0)
- timing re-applied every boot; auto-calibration aborted; power-on greeting off
- power-cycle with SDA/SCL held low so a soft reset doesn't leave the DRV2605L stuck (2026-12-05, issue 24)

### Split link

- USART at 1.2 Mbaud; `FORCED_SYNC_THROTTLE_MS` 500
- user RPCs: piezo sync, UI sync (app, heartbeat, mouse lock, panel, palette, haptic effects, key count, config screen with its tab and highlighted line, sleep, bootloader, startup time), clock sync (2026-12-06), kb_config (automouse state), haptic play (5.0.0)
- WPM synced for the slave's panel
- construction stripes while a flash runs (firmware 5.16.0 and qmk-hid-host, 2026-12-13, the user's ask; not yet seen on the board or the strip): from Flash Keyboard until the walkthrough is over, the menu-bar app keeps `flash-run.json` next to the config; the host sends `_FIRMWARE` `FW_FLASH_RUN` (`0x09`) on a change, every 2 s and on reconnect, and both halves' middle panel shows diagonal yellow and black stripes instead of sparkle or bongocat; the bezel's left and right sides (the meeting segments) go yellow and black, 4 leds each (WLED's Solid Pattern), and fade back to the meeting state over 2 s when it's over. The keyboard drops it 10 s after the host goes quiet; the app's file counts as over 30 s after it stops being rewritten. [`build-and-flash.md`](build-and-flash.md)
- flash the other half over the split link, no cable move (firmware 5.13.0-5.14.1 and qmk-hid-host, 2026-12-13; the user's ask, prompted by Argos): the USB half puts the other into the F407's ROM bootloader on the split pins and writes the image staged on its SPI flash (AN3155, `rom_link.c`, `claude-tools/flash-other.swift`), tinyuf2 untouched; ~52 s plus the upload, progress on the keyboard and in the menu-bar app's band, the host holding its writes through the stall (host issue 32). The app's Build & Flash walkthrough does the USB half by tinyuf2, then this for the other, with the cable move as the fallback; working on the board, through the app (the user, 2026-12-13). Not done: a key held to start it, a faster baud. [`build-and-flash.md`](build-and-flash.md)

### Performance

Detail and numbers in `performance.md`.

- settle delay only after columns with a key down (+1,200 scans)
- `-O2` (+100), forced resync throttle (+50), matrix mirroring off (+30), display SPI at 42 MHz (+25)
- overall ~1,900 → ~4,100 scans/s on 2026-11-29 (commit message; measured on the `SCANS` label)
- scan telemetry (5.23.0, firmware and qmk-hid-host): the master sends the host its scans for each second and where its main loop's time went (`_TELEMETRY`, `0x15`; the file thread's, idle and other threads' time from chibios's thread switch hook, the longest pass, flash pages and erases, host file packets, copy rpcs), only while the host's heartbeat is there; the host writes them to `~/Library/Logs/qmk-hid-host-scans.csv` (5 MB a file, 10 files at most), `./pipeline.sh scans` prints each dip with the host's log lines around it, and `./pipeline.sh savetest` makes a layer save and its undo itself and reports each one: live edit, `layers.bin`, the copy to the other half, the dip. Checked on the board 2026-12-18 (5.23.0 on both halves).

### Host integration (qmk-hid-host)

- AppSense: the focused macOS app picks the app layer (VS Code, Chrome, Fusion, KiCad) (2025-05, KiCad 2025-07); from 2026-12-08 it pushes the focused app's profile instead of an app ID (below)
- app profile editor (phase 4 of [`app-profiles.md`](app-profiles.md), 2026-12-08, confirmed): "Customize an App…" in the menu-bar app picks an app (and Chrome tab) with a crosshair, lists its menu-bar shortcuts through Accessibility, records shortcuts from the keyboard, offers the keyboard's custom keycodes, and saves the profile so it works on the next switch back. "App Profiles…" opens every profile in one window: apps then sites, running ones first and the rest dimmed at the bottom, the one in use marked; search, +/−, duplicate, Revert to Previous (20 saved versions per profile), shortcuts cached for apps that aren't running, Edit as JSON; no dialogs while working (pending edits kept per profile, undo instead of confirmations) and keyboard shortcuts for everything
- app profiles, host side (phase 2 of [`app-profiles.md`](app-profiles.md), 2026-12-08, confirmed on the keyboard): `profiles.json` next to the config, matched by bundle id, app name or Chrome domain, pushed on each switch and on connect, acked and resent; reloaded when it changes. Channels hold 64 packets (host issue 2)
- app profiles, firmware side (phase 1 of [`app-profiles.md`](app-profiles.md), 2026-12-08, confirmed on the board): the `_APP` layer takes a profile pushed over raw HID (`_PROFILE`, `0x0A`: begin, entries, commit, ack): keycodes for any key or encoder direction, dpad led colours (and from 5.10.0 the keys' and thumbs'), a label for the layer cell, and a colour for the layer fin and WLED. Swapped in once every key is up, synced to the slave. `claude-tools/app-profile-push.swift` pushes test profiles; 3.0.0 (phase 3, confirmed on the board) removes the per-app layers, and lists the keymap's custom keycodes by name so profiles can use them; 5.1.1 adds the keyboard's own (`DRG_TOG`) to that list (2026-12-10)
- any QMK keycode in an app profile (2026-12-11, qmk-hid-host only; not yet checked in the editor or on the board): the host reads every keycode name in QMK's `keycodes.h` and the US symbols, plus its keycode functions (`MO()`, `TG()`, `LT()`, `MT()`, `OSM()`, `LM()`, the mod-taps and mod wrappers), from tables `tools/gen-keycodes.py` generates; the editor's slot menus add a "QMK keycodes" submenu laid out like docs.qmk.fm/keycodes and "Type a keycode…", both checked as the host reads them, for the pedals too. Record takes any keyboard plugged into the Mac, including a modifier on its own (a pedal's Hold ⌘), F13–F20 and the keypad
- app profiles on the foot pedals (2026-12-11, pedal firmware 1.1.0 and qmk-hid-host; not yet checked on the pedals): the pedals read the same push and fill their own `_APP` layer from `PEDAL_*` slots (`0xE0`–`0xE7`, ignored here), with pedal led colours and the profile colour on their ring; the host's slot table and the App Profiles editor have the 8 pedals, mouse keycodes (`MS_*`) are valid profile keycodes, and `dist/profiles.json`'s Fusion carries the old pedal `_FUSION` layer. Details: [`app-profiles.md`](app-profiles.md) ("Positions and slot IDs"), `../arcpedals_mk2/readme.md`
- Chrome tab detection: a mapped domain (e.g. `cad.onshape.com` → Fusion) switches like an app, by AppleScript polling (2026-02-14); with app profiles, a profile's `match` names the domain instead of `chromeTabMappings`
- relay: packets between devices, used for the foot pedals' layers (2025-01 upstream; layer control moved from pedals to keyboard 2025-11-30): since 2026-12-17 this keyboard's `_LAYER_STATE` to the pedals and their layer keys back (`KC_PD_LAYER`'s cycle retired with pedals 1.3.0)
- 1 s heartbeat to the keyboard's `APPSENSE` cell (2025-12-04, interval lowered 2026-12-01); sent only while the host's providers are started, so the cell shows they're up, not just that the host can write (host issue 8, 2026-12-10, not yet confirmed on the keyboard)
- WLED layer segment set to the keyboard's layer colour (2026-12-05)
- WLED mouse segment follows the automouse fin; pulses while the automouse is toggled on (2026-12-05/06)
- WLED dragscroll packet (`_WLED_DRAGSCROLL`, `0x0D`, firmware 5.1.0): pulses the dragscroll segment (5) with the mouse's Fade while drag-scroll is on, off at once when it goes off; ignored while WLED is asleep and resent by the keyboard on wake (2026-12-10, confirmed on the board)
- WLED reboot recovery (qmk-hid-host, 2026-12-11; the layer colour checked on the strip with a reboot from `/json/state`, restored 7 s after the reboot was sent; the mouse, dragscroll and sleep replays not yet): the host reads WLED's uptime every 1 s and, when it goes back (the board resets on power dips, wled-pipeline `power-issues.md`), posts the keyboard's last layer colour and the mouse and dragscroll segments that were on, or the sleep sparkle while asleep; the WLED-restart half of firmware issue 22. The meeting segments recover through their own check (host #26)
- screensaver packet runs `open -a ScreenSaverEngine` (2026-12-06)
- WLED sleep packet (`_WLED_SLEEP`, `0x0B`): saves the segments' state to `wled-sleep.json` next to the config, runs Twinklefox (Colortwinkles until 2026-12-12) on the whole strip in the keyboard's palette colours, ignores layer and mouse packets while asleep, and puts the saved state back on wake (2026-12-09; 2026-12-10: all six segments of the split bezel, 0-5, not just 0-2)
- time provider re-enabled on macOS, rewritten for this fork's packet layout (`_CLOCK`, `0x09`, with date and seconds): sent 1.5 s after connecting, then every minute (2026-12-06)
- SwiftBar menu-bar app and `install.sh` (2026-12-01)
- menu-bar icon: the QMK logo (`docs/public/qmk-logo-*.svg`) with 3 wider pins per side so it reads at 18 pt, as a template image; a tinted badge cut into its corner (orange ! for a sync conflict, red × while the host restarts), dimmed when stopped, and a slash while a device that connected since the host started is unplugged, or none is connected (qmk-hid-host `macos/Icon.swift`, 2026-12-09, checked in the menu bar)
- `apiEndpoint` and `chromeTabMappings` in config, added if missing (2026-02-14)
- menu-bar app as one window with tabs (qmk-hid-host `macos/MainWindow.swift`): App Profiles, Backup History, Host, Logs, Configuration, Settings, ⌘1 to ⌘6, the menu's items opening their tab (step 1, 2026-12-12, checked by the user). App Profiles is now the Keyboard tab (step 4b, 2026-12-12, not yet checked by the user): a layer picker over it, where APP is the profiles as before and each base layer shows the whole board read-only, true to life (both halves from a render of the right, `macos/LayerBoardView.swift`), from the firmware repo's `layers.json` (the repo set in Settings), with keycodes as labels, led colours as fills and transparent keys showing QWERTY's faintly. The APP layer's editor draws the same whole board (the controls a profile can set clickable, the rest QWERTY's, faint), with the pedals under it as before, and each half's screen drawn as the keyboard draws it (VT323, the layer's name or the profile's label in the top row; the right as master, as it always is). The Board / List switch is gone (board only); a profile can name a ring (`label`, shown in its box on the board, "ring encoder" by default); the display label and profile name share a row. Every key is now a profile slot (step 4d, 2026-12-12, not yet checked by the user; names `L_R1_C1`, `L_THUMB_1`, `L_PADDLE_1` and so on, in `app-profiles.md`), with a colour for the keys and thumbs too from firmware 5.10.0 (2026-12-12, checked on the keyboard by the user; the paddles have no leds). The Host tab (step 2, 2026-12-12, checked by the user) is `pipeline.sh status` as a page: the host process with Start / Restart / Stop, the installed and previous builds, keyboards, the last acked profile, WLED's state with the layer colour, the keyboard backup, and this run's errors. The menu-bar icon opens the window on a left click (the first time on App Profiles with the IN USE profile selected) and shows a short menu on a right click: open, the host's state with start / restart / stop, a waiting sync conflict, quit. Plan and next steps: [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md)
- Keyboard tab's save section and editor (qmk-hid-host, 2026-12-12, the user's asks; checked offscreen in each look, not yet by the user): Save glows in the accent colour, pulsing (still with Reduce Motion), with its title bold, white with a black outline, while the profile has unsaved changes; the backup's progress bar is always there, empty with no save to follow, at most 16 blocks sharing its width evenly; Sync Now removed; the shortcuts page and the shortcut lookup's status moved to the bottom of the editor pane, above For:
- Keyboard tab: one Layers & Profiles list, no layer picker (qmk-hid-host `macos/ProfilesWindow.swift`, 2026-12-13, the user's ask; working for the user): the base layers at the top, then the profiles, apps and sites together (no Sites section), each row tagged BASE LAYER / APP PROFILE / SITE; a base layer's board shows in the editor pane, its Save Layers bar in the bottom section; the IN USE pill twice the size
- keycode search in the app profile editor (qmk-hid-host, 2026-12-12, the user's ask; checked offscreen, not yet by the user): a Search… button by each slot's Record, and the menu's Search or type a keycode…, open a field that lists what matches as you type (the app's menu items, the keyboard's own keycodes or the pedal's keys, every QMK keycode with its description), best first, so `a` puts `KC_A` at the top; ↑ / ↓ and Return pick, a function (`MO(layer)`) fills the field to type its arguments, and a typed keycode (`MO(3)`, `LT(2, KC_SPC)`) is still taken as typed
- custom colours in the app profile editor (qmk-hid-host, 2026-12-12, the user's ask; checked offscreen, not yet by the user or on the keyboard): every colour popup (the layer colour, a key's or an encoder's led) ends with Custom…, a hue and saturation wheel (blocky in 8-bit) with a hex field; the colour is saved as `[h, s]` and shows in the popup, on the board and in the list as its hex code at full brightness, since the keyboard sets the brightness (said in the picker)
- keyboard navigation on the app profile editor's board (qmk-hid-host, 2026-12-12; checked offscreen, not yet by the user): Tab reaches the board, Tab / ⇧Tab step through the slots, the arrow keys move to the nearest slot that way, Return or Space opens it
- the layers overlay (kept for firmware older than 5.18.0; replaced by the layer file below): every layer configurable from the app without flashing (firmware 5.11.0 and qmk-hid-host, 2026-12-12, the user's ask; checked on the keyboard by the user 2026-12-12: a change saved and used, Reset Layer, safe start; the lockout refusal not yet seen). The compiled `layers.json` stays the factory defaults; Save Layers on the Keyboard tab writes the cells that differ to `layers-overlay.json` (by layer and keycode name, synced to the keyboard and merged per cell like `profiles.json`), the host builds it into `/host/layers.bin` with the numbers the keyboard reports (`_LAYERS`, `0x10`) and writes it, and both halves read it over the compiled layers (the master once every key is up). The keyboard ignores a file built for other numbering (a layout id), a damaged one, and one that would leave no way to `QK_BOOT` or `_MGMT`; safe start (the USB half's second thumb key at power-up) ignores it until the next one. The board marks changed keys with a dot; Use Factory and Reset Layer go back; the bar shows what the keyboard did with it (`layers-status.json`). Design: [`layers-overlay.md`](layers-overlay.md); the user's guide: [`configuring-the-keyboard.md`](configuring-the-keyboard.md)
- the layer file: the keyboard's own `layers.json` is the one source of truth, every layer by name, on its SPI flash and both halves, synced and merged per cell; the firmware writes `layers-factory.json` and `layer-names.json` from its image and seeds `layers.json` (or reseeds an untouched one) at mount, `LAYERS_RESET` on `_MGMT` goes back to the factory layers, and the host builds `layers.bin` from every cell (format 2, tied to the `layers.json` it came from). One Mac is the home base (Settings switch; its copy is the repo's `layers.json`, named in `homeBase`), others are away (the keyboard's copy; Build & Flash dimmed); back at home base the Keyboard tab asks before taking changes made away (Bring Them In / Keep the Repo's / Later). A new factory file is merged in, the current file winning. The overlay was moved into `layers.json` on the first connect. Making the current layers the factory defaults is now commit, build, flash at home base. (firmware 5.18.0-5.18.1 and qmk-hid-host, 2026-12-15/16; the user's ask; checked on the board and on both Macs 2026-12-16; [`layers-on-keyboard.md`](layers-on-keyboard.md), [`configuring-the-keyboard.md`](configuring-the-keyboard.md))
- build & flash, firmware side (5.12.0, 2026-12-12, the user's ask; on both halves 2026-12-13): each half checksums its own image and the halves swap versions, so a half left on other firmware shows a blinking FIRMWARE MISMATCH band on its panel (the user: annoying enough not to live with); raw hid `_FIRMWARE` (`0x11`) for either half's build, the settings schema, settings read and write, a reboot and the bootloader; bootmagic keeps the settings; `build.sh` runs checks like a pre-commit hook (`build-checks.py`: the factory layers' way out, release notes, version, lint now fatal, size, the settings layout against the last build, the split link) and keeps each build's `.elf` and a sidecar. Step 1 of [`build-and-flash.md`](build-and-flash.md). The host's side (qmk-hid-host `src/firmware.rs`: both halves' builds, settings backups on connect, the app's requests) built 2026-12-13, and the menu-bar app's Build & Flash tab (build, the archive, a preflight per build, a walkthrough over both halves that carries the settings, a FIRMWARE MISMATCH band across the window and a badge on the icon) the same day; the host's side working with the keyboard 2026-12-13, the tab's walkthrough working for the user the same day; then a DO NOT UNPLUG THE CABLE band while a half is being written
- the focused app pushed on start and reconnect, not only on the next switch (qmk-hid-host issue 16, fixed in `499072c` with app profiles phase 2: `AppSenseProvider::start` pushes `frontmost_app()`; confirmed by the user 2026-12-13)
- requests and replies in one place (qmk-hid-host `src/keyboard/requests.rs`, 2026-12-13, from the Argos review; `4e5f40d`..`874fe5f`): a requester registers a matcher for its reply, the read threads hand it straight over, and `request()` sends, waits and resends per a policy and says what failed; the layers, firmware, custom keycode, profile ack and file clients each moved onto it and were checked on the keyboard one at a time. Each keeps its own timings; one timeout policy is still open if wanted
- `_IDENT` (`0x12`, keyboard 5.15.0, pedals 1.2.0, qmk-hid-host `src/ident.rs`, 2026-12-13, from the Argos review; working on the board the same day): one reply per device on connect with its version, master and left flags, and one byte per host feature giving that feature's version, so the host and app know at once what each device does; each request goes only to devices with its feature, and the pedals ack profile pushes. Design in [`ident.md`](ident.md)
- board view overhaul (qmk-hid-host `ui-change-proposal.md` phases 0-4, 2026-12-17, the user's ask; checked by the user): the Keyboard tab's board true to life in 8-bit (the shell, fins, lit encoders, dark caps with led bars, the screens blacked out, a pixel grid), the pedals a panel of their own drawn from the real mk2 and editable on the base layers, both drawn by one view from per-device definition files (`devices/*.json`, the editor's slot list built from them and tested against the host's tables and each `keyboard.json`), and Settings' Keyboard and Pedals (Automatic from what's connected, a definition, or None for the pedals; a profile's slots on no device shown kept and listed); `pipeline.sh render` draws the boards offscreen and compares them pixel for pixel
- base layer labels and colours (2026-12-17, the user's ask; firmware 5.20.0, qmk-hid-host; built, not yet checked on the board): each layer in `layers.json` has an app profile's top fields, `label` (the screens' layer cell, up to 8 characters) and `colour` (a QMK colour name or `[hue, sat]`: the layer fin, wled's layer segment, the pedals' indicators), compiled into `layers.c` in place of `ui.c`'s names and `keymap.h`'s `LAYER_<name>_COLOUR`, and changed without a flash through `layers.bin` (entry kinds 6 and 7, `_APP`'s too, a profile's own label and colour still first). The menu-bar app's base layer page has Display label, Layer name (shown, not changed: keys and profiles use it) and Layer colour (QMK's names and Custom…) along its top, saved with Save Layers. The pedals' indicators take a new colour only after a build: their layer block has no place for it. `_APP` has the fields in `layers.json` only: no row for it in the app (decided 2026-12-17), a profile's own label and colour being what shows there
- base layer led colours of their own (2026-12-17, the user's ask; qmk-hid-host and `gen-layers.py`; built, not yet checked on the board): a base layer's led popups (keys, dpad, encoders, pedals) end with Custom…, the hue and saturation wheel an app profile's colours use, beside the keyboard's colour names (which already have QMK's); `layers.json` keeps it as `[hue, sat]`, which `gen-layers.py` writes as `LED_HS(h, s)` (`rgb_ledmaps.h`) and the host compiles into `layers.bin` and the pedals' block; the app shows it by its hex code
- the pedals on this keyboard's layers (2026-12-17, the user's ask; firmware 5.18.2-5.19.0, pedals 1.3.0-1.5.0, qmk-hid-host; checked on the board and both feet the same day): each layer in `layers.json` carries the pedals' cells (`pedalKeys`, `pedalLeds`), which `gen-layers.py` also writes into the pedals' `layers.c`; the keyboard sends its layer state (`_LAYER_STATE`, `0x14`, not the automouse layer) through the relay to the pedals, which follow it and send their layer keys back (`_LAYER` `0x10`/`0x11`), so a held ball pedal turns on `_MGMT` here; the host builds the pedals' layer block from `layers.json` and writes it over `_PEDAL_LAYERS` (`0x13`) into both feet's eeprom (qmk-hid-host `src/pedal_layers.rs`), and the menu-bar app's base layer page edits the pedals as it does the keys. Design: `../arcpedals_mk2/layers-on-pedals.md`; the user's guide: [`configuring-the-keyboard.md`](configuring-the-keyboard.md)

### WLED (wled-pipeline)

wled-pipeline's own features, removals and ideas are in its `improvements.md` (`~/git/wled-pipeline/improvements.md`). The WLED features that need the keyboard or the host stay here, under Host integration, Sleep and the Host and WLED ideas.

### Tooling and process

- `build.sh` lint + compile, uf2 copies to the userspace repo
- firmware history and revert (2026-12-08): each good build is archived (last 20) in `qmk_userspace/firmware-history/`; `./build.sh revert` steps the root `.uf2` back one build, `flash` then flashes it without rebuilding, `build` returns to the latest, `history` lists them; `./build.sh keep [label]` copies the current build into `firmware-history/known-good/`, which is never pruned, and `restore [name]` puts one back for `flash`. `flash` now deploys the root `.uf2` with `util/uf2conv.py` instead of `qmk flash`
- semver in `VERSION`, bumped with `claude-tools/bump-version.sh`; `release.md` logs releases, back-filled from git to 0.1.0 (2026-12-08)
- qmk-hid-host `./pipeline.sh` (check, test, deploy, rollback, verify, status, logs), non-interactive for Claude, with a permissions allowlist in `.claude/settings.json` (deploy, rollback and push still ask); `install.sh --rollback` and deploy stamps (commit and time of the installed and previous binary); `status` reports host, keyboards, last acked profile, WLED's segments and errors this run; tests for the WLED calls against a fake WLED and for the clock packet; `verify` switches apps and checks WLED's layer segment follows the profile colour, end to end through the keyboard (2026-12-09, checked on the board, including a deliberately broken host it caught)
- `CLAUDE.md`, `issues.md` / `issues-fixed.md` / `wont-do.md` in both firmware and qmk-hid-host (2026-12-01); `CLAUDE.md` in wled-pipeline (2026-12-06)
- `claude-tools/firmware-baseline.sh` and `firmware-compare.sh` for no-behaviour-change edits (2026-12-01)
- debugging write-ups: `drv2605l-debugging.md`, `haptic-issue-24.md`

## Tried and removed

| What | Repo | When | Why it went | Replaced by / detail |
|---|---|---|---|---|
| config screen stress run: opening it rewrote the 8 KB test file back to back for 10 s, to watch `SCANS` while the file thread wrote | firmware | removed 2026-12-09 (4.2.0) | stalled host syncs, which only got answers between rewrites (issue 40) | |
| per-app layers (`_VSCODE`, `_FUSION`, `_CHROME`, `_KICAD`) and AppSense app IDs | firmware, qmk-hid-host | removed 2026-12-08 (3.0.0) | QMK's 32-layer cap, and each app needed a flash | app profiles (`_APP`, `profiles.json`) |
| LVGL integration | firmware | removed 2026-12-01 | not used; UI is Quantum Painter | QP UI (`ui.c`) |
| drashna `drag_scroll` community module | firmware | removed 2026-11-25 ("for now") | | own drag-scroll in `arcboard_mk22.c` (`DRG_TOG`) |
| wpm graph panel mode | firmware | removed 2026-11-29 | | sparkle and bongocat |
| blank (black) panel mode | firmware | removed 2026-11-29 | | as above |
| app name in the top UI row | firmware | removed 2026-11-29 | | bigger layer label |
| `APPSENSE` cell on the slave | firmware | removed 2026-12-01 | slave has no host state | blank cell |
| slave clock in the old appsense cell | firmware | moved 2026-12-07 | wanted it bigger | overlay on the sparkle panel |
| slave clock in VT323 scaled 2x, then 4x | firmware | replaced 2026-12-07 | pixel-font steps looked ragged at 4x | Avenir Next Bold rendered at full size |
| sleep sparkle on the fins only, drawn from the indicators code | firmware | replaced 2026-12-05, same day | | whole-board custom rgb effect |
| WLED sleep sparkle as Colortwinkles (fx 74) | qmk-hid-host | replaced 2026-12-12 | didn't look like the keyboard's sparkle: each twinkle popped on at 25%, peaked in ~0.4 s and was gone in ~1.5 s, already at its slowest fade | Twinklefox (fx 80) |
| sleep sparkle dithering (`SLEEP_SPARKLE_DITHER 1`) | firmware | turned off 2026-12-05 | visible 6-20 Hz flicker near off | rounding; see `sleep-mode.md` |
| QMK `STARTUP_SONG` | firmware | 2026-11-28 | resetting one half left the other silent | link-synced duet chime |
| haptics on both halves for every press | firmware | 2026-12-01 | | `HAPTICS_PER_HALF` |
| split serial at 2 Mbaud | firmware | reverted 2026-12-01 | slave flicker and stray commands | `wont-do.md` |
| trackball SPI divisor 64 (in spec) | firmware | reverted 2026-12-01 | trackball stopped | `wont-do.md` (issue 4) |
| `PMW33XX_CPI` 600 | firmware | 2026-12-01 | cursor overshoot | 500 |
| WLED mouse state tied to layer state | all three | split 2026-12-05 | layer change mid-fade turned the mouse segment off (issue 21) | separate mouse segment calls |
| WLED calls in qmk-hid-host (first round) | qmk-hid-host | removed 2025-04-26 | | re-added later via `apiEndpoint` |
| Volume, Layout providers on macOS | qmk-hid-host | commented out (date not checked) | not used by this keyboard | only Relay, AppSense and Time run on macOS (Time re-enabled 2026-12-06 for the clock) |
| Windows and Linux releases | qmk-hid-host | removed 2025-06-16 | Mac only | |

## Ideas

Not started unless the status says so. "Source" is where it came from, so the reasoning can be found again.

### Display and UI

| Idea | Source | Added |
|---|---|---|
| config screen: more lines adjustable with left/right (the haptic effects done in 5.0.0); candidates: haptics on/off and feedback timing on the `HAPTIC` tab | conversation | 2026-12-09 |
| haptic effects per half for the encoders (left ring vs right ring), if one shared setting per kind turns out not to be enough | conversation | 2026-12-09 |
| `_MGMT`'s dpad LEDs lit while the config screen is up, so it's clear the dpad drives it | conversation | 2026-12-09 |
| icons instead of text labels on the display, e.g. a mouse for mouse lock, a spinner for sync | conversation | 2026-12-09 |
| keep the flashing screen lit through tinyuf2 (tinyuf2 drives B14/B1 high, or pull-ups on them next board rev) | `readme.md`, display | 2026-12-05 |
| APPSENSE pulse: fill only around the text box | `performance.md` 5b | 2026-11-29 |
| sparkle panel: spread cells across loop passes to cut stalls while typing | `performance.md` 5c | 2026-11-29 |
| bigger QP pixdata buffer | `performance.md` 5d | 2026-11-29 |
| low RTC battery warning: read VBAT on ADC1 channel 18 now and then | conversation | 2026-12-06 |
| version mismatch warning: the slave sends its version over the ui sync, and the startup/config screen flags halves on different builds (needs both halves flashed once). Now part of Build & Flash: a blinking `FW MISMATCH` band on the older half's display (the user, 2026-12-12: annoying enough not to live with), `NO LINK` when the halves can't talk; [`build-and-flash.md`](build-and-flash.md) | conversation | 2026-12-08 |

### RGB and sleep

| Idea | Source | Added |
|---|---|---|
| real LED x/y positions in `keyboard.json`, which unlocks ~20 more QMK effects (bands, pinwheels, waves) | `sleep-mode.md` | 2026-12-05 |
| `"matrix"` entries for key LEDs, for `PIXEL_FRACTAL`/`DIGITAL_RAIN` | `sleep-mode.md` | 2026-12-05 |
| unmapped keys dark automatically: a key LED whose keycode is `KC_TRNS`/`KC_NO` all the way down the active layers is off, without marking it `___o___` by hand. needs an LED-to-matrix table (from the `LEDMAP` macro); the slave doesn't know `_APP`'s keycodes | user | 2026-12-10 |
| a key to cycle sleep patterns at runtime | `sleep-mode.md` | 2026-12-05 |
| dither the sleep sparkle only above a level (~4), smooth fades without the flicker | `sleep-mode.md` | 2026-12-05 |
| panel colours by layer (`set_rgb_range` per layer; the ring and top encoders' are done, 5.17.0) | `readme.md` TODO | (old) |
| cache ledmap colours on layer change | `performance.md` 6 | 2026-11-29 |
| `EE_CLR` on `_MGMT` pulses red quickly, so it isn't mistaken for the `_MGMT` layer key | user | 2026-12-12 |
| `RGB_MATRIX_LED_FLUSH_LIMIT` 33 | `performance.md` 6 | 2026-11-29 |
| flush only this half's 133 LEDs | `performance.md` 7 | 2026-11-29 |

### Haptics and audio

| Idea | Source | Added |
|---|---|---|
| try lighter effects for key presses (sharp tick, soft bump); only strong click has been felt | `haptics.md` | 2026-12-01 |
| longer effects (double click, buzz, ramp) for one-off events: layer change, automouse, sleep, connect | `haptics.md` | 2026-12-01 |
| quiet groups (`NO_HAPTIC_*`) or per-key rules | `haptics.md` | 2026-12-01 |
| haptic keycodes on `_MGMT`; continuous mode untested | `haptics.md` | 2026-12-01 |
| a chime when appsense disconnects (the host's heartbeat stops) | user | 2026-12-12 |
| a chime when a host config sync finishes successfully (a sound to go with the fins' progress bar ending) | user | 2026-12-12 |

### Split link and performance

| Idea | Source | Added |
|---|---|---|
| split serial at 1.5 Mbaud (est. +200 scans), with a long soak test | `wont-do.md` | 2026-12-01 |
| file thread: find the ~100 idle scan drop after 3.3.0 (parked as negligible), and a longer page gap to soften the dip while writing | `performance.md` 8 | 2026-12-09 |
| `indicators` sync off | `performance.md` 3c | 2026-11-29 |
| a key held to flash as a safety: entering the bootloader (and flashing the other half over the split link) should need a person at the keyboard, so nothing can start a flash without a human; today `_FIRMWARE`'s bootloader request only needs the firmware's key in the packet. A note for now (the user, 2026-12-13) | user | 2026-12-13 |
| runtime combos, tap dances and macros, stored on the SPI flash and edited in the menu-bar app without a flash, as the layers overlay does for layers. From Argos. **Adopted** (the user, 2026-12-13); designed 2026-12-13, not built; **parked, last in line** (the user, 2026-12-13: after everything else on this list): [`combos-tap-dances-macros.md`](combos-tap-dances-macros.md) (in the layers overlay's files, format 2; combos by key position; Vial-style four-action dances; a non-blocking macro player) (firmware and qmk-hid-host) | Argos review | 2026-12-13 |
| the copy to the other half: carry the next packet and collect the last one's answer in the same rpc, so the other half's "busy" round trip goes away (~2.5 rpcs a packet now, ~1,500-1,700 for `layers.json`); about halves the copy's length, not its cost per second. Low value once the copy waits for idle, since the user said it only needs to happen eventually | conversation (qmk-hid-host issue 41) | 2026-12-18 |
| the copy to the other half (and its compare, the 60 s check and the heal at power-up) only while the keyboard is idle: after ~2 s with no key or trackball movement, pausing on either. Not needed for the scan floor (CLAUDE.md) with 5.26.0, whose copy holds ~2,600; worth it if the copy ever goes under it | conversation (qmk-hid-host issue 41) | 2026-12-18 |
| the host's push of a saved file (and the keyboard storing it, 2-3 s at ~1,500 scans with 5.26.0) waiting until the keyboard is idle too, as the copy to the other half would; a save is usually made with the trackball, so it would mostly wait a couple of seconds | conversation (qmk-hid-host issue 41) | 2026-12-18 |

### Pointing

| Idea | Source | Added |
|---|---|---|
| trackball "oil change light": a "bearings need cleaning" warning. Dust, dirt and hair build up in the trackball's bearings over time and make the ball harder to move, which causes the user physical pain. It shows as the pointer stopping short of targets (rather than the usual overshoot, a separate problem), then a lot more slow, fine movement to creep up on the target. Two ways to trigger it: (1) watch for the trend: the time from starting a move to the click getting longer, or more of the movement being slow fine adjustment, against this user's own baseline; (2) a service interval, as for an oil change: by distance rolled (motion counts added up) or by days since the last clean, reset when the bearings are cleaned. The warning would be an icon on the keyboard's screen and/or the menu-bar app. Needs the firmware to count motion (and, for (1), to time moves and clicks); the host or app could keep the history | user | 2026-12-18 |

### Host and WLED

| Idea | Source | Added |
|---|---|---|
| live layer edits: a saved layer change on both halves in under a second (today ~7 s on the half with USB, 40-54 s on the other). On Save the host sends the changed cells as live edits (`_LAYERS` `0x03`-`0x05`, `layers.bin`'s entries), the master applies them at once and sends the led cells to the other half (over `RPC_ID_USER_FW_SYNC`, by size: qmk's 32 split transactions are all taken), and each half drops them once its own `layers.bin` has the change; the files still sync and copy as now. **Adopted** (the user, 2026-12-18: a must-do): [`live-layer-edits.md`](live-layer-edits.md). Phase 0, no reverting while the files catch up, built and checked as 5.20.1; phase 1, the firmware's side, built as 5.21.0 and checked on the board with the test tool; phase 2, the host, built and checked on the board (under a second on both halves) (firmware and qmk-hid-host) | conversation, qmk-hid-host issues 41 and 42 | 2026-12-18 |
| a smaller `layers.bin` (format 3): only the cells that differ from the compiled layers, plus the factory file's crc, instead of every cell (~6.3 KB to well under 1 KB), so the copy to the other half after a save is shorter and the scan dip with it (qmk-hid-host issue 41). Phase 3 of [`live-layer-edits.md`](live-layer-edits.md); built as 5.22.0 (`_IDENT` layers 6) and checked on the board: the file is a few cells now, but the dip after a save didn't shorten (~40 s, `layers.json`'s push and copy are the rest; qmk-hid-host issue 41) (firmware and qmk-hid-host) | conversation | 2026-12-18 |
| board view overhaul, the rest: definitions for the mk4 pedals and the mk23 when they exist, and the keyboard carrying its own definition on its flash, pulled like `layers-factory.json` (qmk-hid-host `ui-change-proposal.md` phase 5) | user | 2026-12-16 |
| the board view true to the finished keyboard (qmk-hid-host, `DeviceBoardView+Keyboard.swift`'s `KeyboardCase`): today's drawing mixes the CAD view it was first measured from (the internal assembly, no shells) with a photo of the finished board, most visible in the ring encoder. Keep the keys, top encoders, fins, screens, ball and dpad as they are; redo the ring encoder, the shells and the rest to match the real thing. The pedals are fine as they are | user | 2026-12-18 |
| the pedals on Build & Flash: flash the pedals from the menu-bar app as the keyboard is. The USB foot by `_FIRMWARE` bootloader (RP2040 ROM, the `RPI-RP2` drive, the left or right `.uf2` by the foot's side), an image crc in its firmware info and in the pedals' build sidecar, the feet swapping identities for INFO 1; the other foot by moving the cable (the RP2040's ROM bootloader is USB only, so no link flash; a self-written updater over the split link isn't worth the risk); the host's `firmware.rs` per device, the tab a keyboard / pedals choice. Its own phase, not in phase 4 (arcpedals_mk2, qmk-hid-host) | user | 2026-12-17 |
| the keyboard-level keycodes (`DRAGSCROLL_MODE_TOGGLE`, behind `DRG_TOG`) in the keyboard's custom keycode list (`_PROFILE` `0x06`), so the host can number them: today a layer cell using one is left out of `layers.bin` unless it's the factory's ([`layers-on-keyboard.md`](layers-on-keyboard.md), status) (firmware) | conversation | 2026-12-16 |
| Bring Them In marks the keys it brought into the repo's `layers.json`, as the dots mark changes from the factory layout (qmk-hid-host) | plan | 2026-12-16 |
| the keyboard reports its compiled layers (cell by cell over `_LAYERS`), so the app compares against what's flashed rather than the repo's `layers.json`, and a Mac without the repo can edit layers | conversation | 2026-12-12 |
| fall back to `layers.bin~1` when `layers.bin` is damaged or refused, instead of the factory layers | conversation | 2026-12-12 |
| one Reset All Layers in the app, rather than Reset Layer on each | conversation | 2026-12-12 |
| safe start shown on the keyboard (e.g. a `SAFE` line on the slave's status area), not only in the menu-bar app's Keyboard tab: the user looked for it there first | user | 2026-12-12 |
| safe start on the slave too: the master tells the other half, so its leds show the factory colours during safe start | conversation | 2026-12-12 |
| Chrome tab detection by extension or Accessibility API, for lower latency than 250 ms polling | qmk-hid-host `CHROME_TAB_DETECTION_OPTIONS.md` | 2026-02-14 |
| resend WLED layer and mouse state on a host restart (a WLED restart is done: host's WLED reboot recovery, 2026-12-11) | firmware issue 22 | 2026-12-05 |
| app profiles: one chameleon `_APP` layer that takes on the focused app's or tab's controls from a host-side file, edited in the menu-bar app, with a bypass for typing, and actions (zoom, pan, back, …) that feel the same in every app while each app supplies how it's done; replaces the per-app layers (all three repos) | [`app-profiles.md`](app-profiles.md) | 2026-12-07 |
| host files travel with the keyboard: LittleFS on the board's W25Q128 SPI flash, the host backs its files up after each change and pulls them automatically when it's behind, merges per profile when both sides changed and asks when the same profile changed on both, keeps a restorable history; progress on the board as the four fins filling in orange; design in [`keyboard-files.md`](keyboard-files.md) | conversation | 2026-12-09 |
| History window: restore one of the keyboard's own 5 kept versions, not only this Mac's snapshots (qmk-hid-host) | `keyboard-files.md` phase 4 | 2026-12-09 |
| faster copies to the other half (the rest of "faster syncs"; the host sleeps, debounce and ending the bar early were done 2026-12-09, 4.1.0): start the copy on `SYNC_END` instead of after the 2 s settle, and re-poll a "busy" split RPC sooner than 10 ms (~1 KB/s now; costs scans while copying) | conversation | 2026-12-09 |
| meeting mute and camera keys (`MTG_MIC`, `MTG_CAM`) for Zoom, Slack huddles, Teams and Meet, whichever app is focused, with red/green leds for the state (dim white with no meeting), the red/green breathing 30% every 2 s while in a meeting (firmware 5.7.0, 2026-12-11, not yet checked on the board): built 2026-12-10 (firmware 5.4.0 to 5.5.0, qmk-hid-host `meeting.rs` and the `qmk-meeting` helper). Meet checked on a real call 2026-12-10 (keys and leds, ~0.5 s from press to led); Zoom on a real call 2026-12-11 on this Mac (keys and leds, through `meeting-doctor.sh`'s key test), once Accessibility was granted to the current build; Teams and Slack not yet. qmk-hid-host now signs with a stable certificate so the grant survives installs, and `meeting-doctor.sh` checks the whole chain. Moves to the feature set once they are. WLED mirrors the keys' leds (2026-12-11, qmk-hid-host and wled-pipeline, no firmware change; not yet checked on the strip): bezel-left is the mic, bezel-right the camera, red / green / dim white, posted by the host straight from the helper's state so the strip changes with the leds; a meeting's start fades in twinkling and settles, its end twinkles and fades out, and each side lights only its middle 90% (2026-12-11); the host reads WLED's state every 500 ms between changes and posts the meeting state again if those segments don't show it, e.g. after a WLED reboot (2026-12-11, host #26, not yet checked on the strip). Design in [`meeting-controls.md`](meeting-controls.md) (all repos) | conversation | 2026-12-10 |
| one editor for every key, led and encoder, with git as the source of truth (the user's decisions, 2026-12-11/12). **Base layers** (`_QWERTY`, `_MOUSE`, `_NAV`, ...) stay compiled into the firmware so they work without the app; the app edits them only on a Mac with the repo ("home base"), writing the keymap, ledmaps and encoder map back into the firmware code (proposed: generated from a data file in the keymap folder rather than rewriting hand-written C), then build and flash. **App layers** (`_APP`, "apps") are host data, pushed live. On another Mac the app edits app layers only, and the keyboard carries those edits home as a pending changeset (origin Mac, the commit it started from) that is never dropped until home base has committed it; the app shows "unsaved changes, connect to home base" until then. Home base turns the changeset into a git commit on the commit it started from and merges it. Follows from it: names, not numbers, in the repo (the host resolves them per firmware); one file per app / layer for clean diffs and merges; settings split into shared and per-Mac; app layers off when the heartbeat stops (today `_APP` stays on). One home base assumed for now (more later is possible). Possibly later: try a base edit live over HID before flashing; moving away from compiled keymaps. Step 4c (editing base layers in the app: Save writes `layers.json` and `layers.c` through `gen-layers.py`; building, flashing and the version bump stay by hand) built 2026-12-12 in qmk-hid-host, working for the user. Since 5.11.0 (2026-12-12) Save writes the layers overlay instead, which reaches the keyboard without flashing, and base layers are no longer compiled-only (the user's change of mind; see the layers overlay in the feature set). Step 4a done 2026-12-12: the layers are data, `keymaps/christrotter/layers.json`, generated into `layers.c` by `gen-layers.py` (run by `build.sh`), byte-identical firmware; the rest of the plan (4b-4f) is in [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md) | conversation | 2026-12-11 |
| menu-bar app as one window with tabs across the top instead of separate windows (the user, 2026-12-12): apps / layers (the board), build and flash (wrapping the firmware's `build.sh`: build, flash, history, revert, keep; home base only), sync and git (pending changes from other Macs, commit and push), settings (the app's and the host's config), logs, and the host service (status, start / stop / restart). The menu-bar menu stays for status and as a way into a tab; conflict alerts become a badge on their tab. A prerequisite for build and flash in the app; [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md). Steps 1 (the window) and 2 (the Host tab) done 2026-12-12, in the feature set; next Build & Flash | conversation | 2026-12-12 |
| layer keycodes in profiles by name (`MO(_NUMPAD)`, not `MO(5)`): the keyboard lists its layer names the way it lists its custom keycodes, since a profile's layer numbers point at the wrong layer once the keymap's layer enum changes | 2026-12-11 any-QMK-keycode change | 2026-12-11 |
| custom keycodes in app profiles need their own handling in the keymap: a profile sends the bare keycode, so one the keymap only handles inside another (`KC_YAY` only as `LT(0,KC_YAY)` in `keymap.c`) does nothing from a profile, while `KC_A` works (found 2026-12-12). Add a bare `case` for each custom keycode a profile can pick (`KC_YAY` is the only one missing now), or have the keyboard list only the keycodes it handles bare, and note the rule beside the custom keycode enum | user | 2026-12-12 |
| licence compliance before selling boards: QMK is GPL-2.0-or-later, so tag each shipped firmware version and link its source; LittleFS (BSD-3-Clause, in `littlefs/` since 3.3.0) needs its copyright notice and licence text in the docs or a licences page | conversation | 2026-12-09 |
| trackball per app layer: what the trackballs do (pointer, scroll, speed) set by an app profile, as more slots on the board (qmk-hid-host's Keyboard tab draws them; needs firmware for the profile to reach the pointing code) | user | 2026-12-12 |
| menu-bar app look (qmk-hid-host; design and state in [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md)): one coherent 8-bit theme across every window (App Profiles, Logs, Config, Backup History, conflict alerts) in light and dark, heading for a **board view**: the App Profiles editor as a pixel-art drawing of the keyboard and pedals, where clicking a button, encoder or pedal opens a dialog to set what it does (user's pick of the four directions mocked up 2026-12-11, option 4). Step 1, the shared base, done 2026-12-11 (deployed and checked by the user): `macos/Theme.swift` holds every window's colours, fonts and sizes (still the system look), an Appearance menu (System / Light / Dark), `+` / search / `−` centred in the App Profiles toolbar, and 56 pt list rows with 40 pt icons. Iteration 1 of the board view done 2026-12-11 (deployed; the board checked by the user; palette sync not yet tried, as it needs 5.6.0 flashed on the usb half): the editor's controls as a board (left dpad, six encoders, both pedals as pixel art; a click opens a popover with that control's popups and Record) or the list, switched and remembered; a Look menu (System, 8-bit: Game Boy greens / amber phosphor, or 8-bit in the keyboard's sparkle palette, which the keyboard sends as `_PALETTE` from firmware 5.6.0 and the host saves as `keyboard-palette.json`); VT323 bundled for names and headings. Not yet: identify (press a key on the board to open it), the right half's other keys and the thumbs. Iteration 2 built 2026-12-11, not yet checked by the user (options mocked up at https://claude.ai/artifact/99Fbtsrb5i6CYnFPper7oq; picks: dropdowns C, settings P2): the editor's popups and their menus drawn in the theme (`macos/PixelMenu.swift`), the editor pane's content pinned top-left with For: as a footer, and a Settings window (⌘,) where "Match keyboard colour palette" is a switch under 8-bit instead of a third Look; then every button, label and field in the editor in 8-bit, the window title in the pixel font, search / + / − in that order, 2x list swatches, and a backup section under the editor showing the save's backup to the keyboard as a progress bar (the host now writes the pass's progress to `sync-status.json`) | user | 2026-12-11 |
| menu-bar app: custom keycodes (`KC_YAY`, `HOME L`, ...) as their own tab in the window, either pulled in from the firmware's config or defined in the app and pushed to the keyboard; which is better is still open. See the custom keycodes row above for how a profile's custom keycode has to be handled in the keymap (qmk-hid-host, maybe firmware). 2026-12-18: define new ones in the app (`KC_TAB_L`, `KC_YAY`) with a builder derived from QMK's own logic (tap / hold, mod-tap, layer-tap, macros, ...) rather than typing C | user | 2026-12-12 |
| menu-bar app's backup progress bar: its blocks always drawn (outlined when empty) and filling in as the sync goes; when the sync is done the whole bar gets a white outline that fades out over 750 ms (qmk-hid-host; the always-shown, at-most-16-block bar is built, 2026-12-12) | user | 2026-12-12 |
| flash through the STM32's ROM DFU bootloader (`dfu-util` at `0x08010000`, tinyuf2 kept for the by-hand way) instead of tinyuf2's drive: no file system, so no macOS removable-volumes prompt at a moment the keyboard can't click it (qmk-hid-host issue 31) and no "disk not ejected" notice; needs a firmware request that jumps to system memory, and `dfu-util` installed (firmware and qmk-hid-host) | conversation | 2026-12-13 |
| WLED "under construction" mode: while the menu-bar app has focus, or the keyboard is on `_MGMT`, the left and right WLED bars (bezel-left / bezel-right, presumably) show yellow and black construction stripes (qmk-hid-host and wled-pipeline; `_MGMT` needs the host to know the layer, which it may already get through the WLED layer sync) | user | 2026-12-12 |
| piezo song tooling in the menu-bar app: what `song_tool.py` does now (check songs, stereo preview), moved into the app; detail in `keymaps/christrotter/songs.md` (qmk-hid-host) | user | 2026-12-12 |
| demo mode: the menu-bar app runs every tab with no keyboard, against a fake host and an example keyboard (the offscreen tests' fake host made a real mode), for testing and screenshots. From Argos. **Adopted** (the user, 2026-12-13) if it improves testing and reliability, then **shelved** the same day (the user) (qmk-hid-host) | Argos review | 2026-12-13 |
| a floating layer window: a small always-on-top panel showing the current layer's keys, following the layer the keyboard already sends in `_WLED`. From Argos's picture-in-picture layer view. **Adopted** (the user, 2026-12-13), then **shelved** the same day after seeing a render (the panel with the layer's name and colour over `LayerBoardView`): the user wouldn't use it (qmk-hid-host) | Argos review | 2026-12-13 |
| a Test Keyboard tab (press a key, see it light on the board) and typing statistics (presses per key, time per layer, combo triggers, breaks), counted by the firmware. From Argos (firmware and qmk-hid-host) | Argos review | 2026-12-13 |
| one-file export and import of everything (profiles, history, layers overlay, config, each half's settings), on top of the keyboard sync and snapshots. From Argos. **Adopted** (the user, 2026-12-13) on the condition that settings still survive a flash: the flash keeps carrying them over itself; the file is an escape hatch, not the way they survive; then **shelved** the same day (the user: plausible if it's needed down the line, just not needed today) (qmk-hid-host) | Argos review | 2026-12-13 |
| the keycode picker rethought (qmk-hid-host): one searchable menu, a text box that autocompletes as you type, in place of the popup menu with Search… inside it (`KeycodeEntry`); a recording icon in place of the Record text; an icon for Transparent, e.g. a keycap outline dotted / hashed, or dimmed and ghostly | user | 2026-12-18 |
| a telemetry on / off setting, perhaps one part of a wider debug on / off (what "debug" covers is still to be decided). It would gate the usage data other ideas collect: the trackball "oil change light" (Pointing) and the typing statistics (Test Keyboard row above). Where it lives (the menu-bar app's Settings, the keyboard's config screen, or both) is open too (qmk-hid-host, firmware) | user | 2026-12-18 |
| meeting keys for Teams in the browser: a Teams call in Chrome isn't found (the user, 2026-12-18), though Meet in Chrome is. The `qmk-meeting` helper finds Teams only as the desktop app (`com.microsoft.teams2`, through Accessibility), and its Chrome path only looks for `meet.google.com` tabs. Add a Teams web path like Meet's: JavaScript in a `teams.microsoft.com` / `teams.live.com` tab through Chrome's Apple Events, with its own mic and camera matchers (check them with a dump of a real call) (qmk-hid-host) | user | 2026-12-18 |
| a first-run tour of the window's tabs (dismissible, remembered), and weighing a stock look over the hand-drawn `Themed*` controls, whose two looks cost upkeep. From Argos's tour and its component library (qmk-hid-host) | Argos review | 2026-12-13 |

### Hardware (next revision)

| Idea | Source | Added |
|---|---|---|
| move the I2C pull-ups to `HAPTIC_3V3`, or drop the haptic load switch | issue 26 | 2026-12-05 |
| check other switched rails driven while off (LCD, RGB, amp) | issue 27 | 2026-12-05 |
| replace the snapped left paddle FFC, then move `SUP_ALT_TAB` back off the right hand (temp move in `98398265a3`) | issue 25 | 2026-12-06 |
