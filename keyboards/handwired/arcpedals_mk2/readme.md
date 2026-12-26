# handwired/arcpedals_mk2
*QMK-powered feet spaceships!*

![handwired/arcpedals_mk2](https://i.imgur.com/2YFsvdz.jpg)
![handwired/arcpedals_mk2](https://i.imgur.com/et9Df2X.jpg)
![handwired/arcpedals_mk2](https://i.imgur.com/S3UdNZw.jpg)

* Demo of trackball: https://youtu.be/Bjl8MWTQXys
  * This is very silly.  You could easily do the same thing with a simple button.
* Demo of foot switch: https://youtu.be/YfFeX6zHOLo
  * Note this is pre-sanding - the noise is all the layers scraping together
* **More pictures here:** https://imgur.com/a/wuah6Nh

* Keyboard Maintainer: [christrotter](https://github.com/christrotter)

Firmware version: `VERSION` (history in `release.md`). Open problems: `issues.md`. Features: `improvements.md`. Ideas: arc-host's `improvements.md`.

## Hardware

Per foot: a Waveshare RP2040-Plus, four pedals on one matrix row (`GP2`–`GP5` columns, `GP15` row), and eight WS2812 LEDs on `GP20`: one under each pedal, then four indicators. The right foot also has a PMW3360 trackball (SPI1, CS `GP13`) inside a 24-LED ring, chained after its eight, so the right half drives 32 LEDs (`split_count` `[8, 32]`). **The trackball and ring are retired** (retired 2026-12-16: an early prototype, no longer used; its firmware code is still there): the ball flicks and the Ring column below describe that code, not hardware in use. The halves talk half-duplex serial on `GP1` through PIO1, at 800 kbaud (PIO0 dropped packets). Parts and build notes are under "Old notes".

## Layers

The pedals' layers are the mk22's (1.3.0, [`layers-on-pedals.md`](layers-on-pedals.md)): its seven, numbered as its enum, with each layer's pedal cells in the mk22's `keymaps/christrotter/layers.json` (`pedalKeys`, `pedalLeds`: a row per foot, left, toe, ball, right). The mk22's `gen-layers.py` generates `keymaps/christrotter/layers.h` and `layers.c` from it (`build.sh` runs it); edit `layers.json`, never those. A layer without pedal cells, or a cell set to `_______` / `___t___`, shows the layer below's.

| # | Layer | Left foot (left, toe, ball, right) | Right foot (left, toe, ball, right) | Indicators |
|---|---|---|---|---|
| 0 | `_QWERTY` (the base) | left click, scroll down, hold `_MGMT`, scroll right | scroll left, scroll up, hold `_MGMT`, middle click | the layer's colour, pale silver |
| 1 | `_APP` (the host: app profiles) | from the profile; else the layer below | from the profile; else the layer below | the profile's colour, white without one |
| 2-5 | `_MOUSE`, `_SYMBOLS`, `_NAV`, `_RECT` | `_QWERTY`'s | `_QWERTY`'s | each layer's colour |
| 6 | `_MGMT` | mk22 drag-scroll, `EE_CLR`, (held), mk22 oneshot ⌘ | mk22 rect layer, `QK_BOOT`, (held), – | red |

- Each pedal's led and each indicator is the highest active layer's that isn't transparent (`rgb_ledmaps.c`); the indicators take the layer's colour, the mk22's `LAYER_<name>_COLOUR`, as its front fin.
- **Following the keyboard** (1.4.0, with the mk22 5.19.0): the pedals' layers are the keyboard's, from its `_LAYER_STATE` (relayed by qmk-hid-host; not its automouse layer), and a layer key on a pedal (`MO()`, `TG()`, `TO()`, `OSL()`, `LT()`'s hold) changes the keyboard's layer instead: holding a ball pedal turns on the keyboard's `_MGMT`. With no state from the keyboard for 5 s (an older mk22, no host) the pedals keep their own layers, from `_QWERTY`, and their layer keys act on them alone.
- **The layer block** (1.5.0): the host can send the pedals their cells of every layer (`_PEDAL_LAYERS`, `0x13`; qmk-hid-host phase 4), kept in eeprom and used over the compiled layers, so a pedal changes without a flash. The host builds it from `layers.json`'s pedal parts and writes it when the file or either firmware changes; `claude-tools/pedal-layers.swift info` says what the pedals run. **Safe start:** hold the right pedal of the foot with USB while plugging in, and the pedals run the compiled layers until the next power-up.
- **Editing:** qmk-hid-host's menu-bar app, the Keyboard tab: a base layer shows the pedals under the keyboard, and a click on a pedal edits its keycode (QMK's and the pedals' own six, never the mk22's custom ones) and led; Save Layers writes `layers.json` and the host sends the pedals the block. At home base that's the firmware repo's `layers.json`, so the next build compiles it in too.
- The old cycle (`KC_CYCLE_LAYERS`, the mk22's `KC_PD_LAYER`, packet `0xBA`) is retired and does nothing. The retired trackball's flicks still pick `_QWERTY`, `_MOUSE`, `_MGMT` in the code (issue 10).
- Layer changes in code go through `pedal_layer_move()` (`keymap.c`), which keeps `_APP` as the host left it. QMK's `layer_move()` would turn it off.

## App profiles

The pedals take part in the mk22's app profiles (`../arcboard_mk22/app-profiles.md`). qmk-hid-host pushes the focused app's profile (begin, entries, commit, `_PROFILE` `0x0A`) on every app or Chrome tab switch and on connect, and sends every packet to every device. So the pedals read the same push as the mk22 (`app_profile.c`):

- **Their slots:** `PEDAL_L_LEFT`, `PEDAL_L_TOE`, `PEDAL_L_BALL`, `PEDAL_L_RIGHT`, and the same with `PEDAL_R_`: slot IDs `0xE0 + row × 4 + column`, `0xE0`–`0xE7`. The pedals keep those entries and skip the rest; the mk22 skips theirs. A slot can set a keycode, an LED colour, or both. Keycodes are plain QMK ones (`KC_*`, `MS_*`, modifier wrappers like `LGUI(KC_C)`): the custom keycodes the host knows are the mk22's, and their numbers mean something else here.
- **`_APP`** is on while the profile has a label or any entry (for either board), the mk22's rule, so the ring shows the app's colour even when its profile has nothing for the pedals. An empty profile (an app with none) turns it off. A pedal the profile doesn't set is `KC_TRNS`, so it does what the layer below does.
- **LEDs on `_APP`:** the pedals and indicators start from the base layer's ledmap. The indicators and the ring take the profile's colour (white without one), and each pedal with an LED in the profile takes that.
- **Swaps** wait until every pedal on both feet is up, so a pedal held across an app switch can't come back up as a different keycode and stick.
- **No replies:** the pedals never send an `ACK` or answer the host's custom keycode request. The host waits for one ack per push and resends if it doesn't come; if the pedals answered, an ack from them could hide a push the mk22 missed, and their keycode list would mix with the mk22's. An incomplete push is dropped quietly here: the mk22 asks for it again, and the resend reaches the pedals too. With only the pedals connected, the host retries each push 3 times and logs that it gave up (host #28), but the pedals still take the first one.
- **Split:** keycodes only matter on the master. The master syncs the profile's colour and the pedal LED colours to the slave over an RPC (`RPC_ID_USER_APP_SYNC`), on change and every second; the layer state is synced by QMK. Either foot can have USB.
- **Editing:** the App Profiles tab in qmk-hid-host's menu-bar app shows the pedals under the keyboard's board, and a pedal's popover offer mouse keys and held modifiers as well as the app's shortcuts. `profiles.json` takes the same slot names. qmk-hid-host's `dist/profiles.json` gives Fusion (and Onshape) the old `_FUSION` pedal layer: left foot –, hold ⌘, (the ball left to the layer below: hold `_MGMT`), scroll down; right foot scroll up, middle click, (the same), –. An installed `profiles.json` isn't changed; copy those slots over or set them in the editor.

## Raw HID

`hid_functionality.c`, on the master only. The packet types are the mk22's (`../arcboard_mk22/keymaps/christrotter/hid_functionality.h`).

| Direction | Packet | What |
|---|---|---|
| host → pedals | `_PROFILE` (`0x0A`) | app profiles, above |
| mk22 → pedals, relayed | `0xBA` | retired in 1.3.0 (was `KC_PD_LAYER`'s cycle): ignored |
| mk22 → pedals, relayed | `_LAYER_STATE` (`0x14`) | the keyboard's layer state, which the pedals follow (1.4.0) |
| host ↔ pedals | `_PEDAL_LAYERS` (`0x13`) | the layer block: info, the pedals' own keycode names, begin, chunks, commit, reset (1.5.0; `layers-on-pedals.md` "Packets"); answered only to the host |
| pedals → mk22, relayed | `_LAYER` / `0x10`, `0x11` | a layer key on a pedal, pressed / released: the operation and the layer, for the keyboard to do (1.4.0) |
| pedals → mk22, relayed | `_LAYER` / `_TOGGLE_KB_RECT` | `_MGMT`'s right foot left pedal: the mk22's `_RECT` layer as a one-shot |
| pedals → mk22, relayed | `_ONESHOT` / `_ONESHOT_LGUI` | `_MGMT`'s left foot right pedal: a one-shot ⌘ on the mk22 |
| pedals → mk22, relayed | `_DRAGSCROLL` | `_MGMT`'s left foot left pedal: the mk22 ignores it today (issue 5) |

Everything else the host relays (the mk22's WLED packets and so on) is ignored. The host no longer sends `_APPSENSE` (`0x01`) app IDs, which picked `_FUSION` before 1.1.0.

## Building and flashing

`./build.sh build` lints and builds both halves; `./build.sh flash left` (or `right`) builds and flashes one. `revert`, `history`, `keep [label]` and `restore [name]` step back through the archived builds; `./build.sh` with no argument lists them all.

- **Each half has its own firmware.** Handedness is `EE_HANDS`, kept in EEPROM, and `EE_CLR` erases it. Each half's build (`PEDAL_HAND=left|right`) writes it back at boot. Flash the left foot with the left firmware: the wrong one swaps the feet until it's reflashed.
- **Bootloader:** double-press the half's boot button within 200 ms, hold that half's left pedal while plugging it in (bootmagic), or `QK_BOOT` on `_MGMT` (right foot toe). `flash` waits for the `RPI-RP2` drive and copies the `.uf2` to it.
- **From the menu-bar app** (1.8.0 with qmk-hid-host's `pedals.rs`): Build & Flash › Pedals puts the foot on the cable in its bootloader over HID, copies that side's `.uf2`, checks it came back running it (each foot checksums its image, `firmware.c`), then asks for the cable on the other foot. A foot on firmware before 1.8.0 goes into its bootloader by hand.
- Every build is archived as a left/right pair in `~/git/keyboards/qmk_userspace/firmware-history/arcpedals_mk2/`, the last 20 kept, named by build time, version and commit. `revert` puts the previous pair in the root `.uf2`s, and `flash` then flashes it without building; `build` returns to the latest. `keep` copies the current pair into `known-good/`, never pruned; `restore` puts one back.
- A change to the app profile sync (`app_view_t`), any RPC ID or the serial settings means flashing both halves.

## Old notes

Everything below is from the original build (2023), kept as it was. The build steps in "Bootloader and flashing" are out of date: see "Building and flashing" above.

## Four weeks in usage notes
* Really need to fix the toe button, but I think the real issue is that at the end of the day, the spring/mx-switch mechanism is too much travel, full stop.
  * so, i will be making some microswitch pcbs for this
* Probably due to the high travel/wide spacing, i really only ever use the toe button.
  * the side buttons are too much foot travel to be comfortable
  * what i am imagining as the logical next step is that there would be two or three toe buttons, much smaller, and much lower travel; the pedal area would be 'effectively exactly the outline of your foot'; the side buttons would stay but also move to microswitches
* even though i only ever use the toe button, it's been massively helpful and i will never go back.
* the trackball for layer changing is very entertaining and a fun desk piece, but ultimately you have to reach pretty far; how to avoid that?
  * also, you barely ever change layers; this seems an antipattern somehow...
  * you barely ever change layers, so this is not really that big of a deal
* someone called me out for white showing dirt, and it sure does, but that's ok
  * they get pretty dirty and i don't really want to vacuum them!
* visiting children find the whole setup fascinating and entertaining; job done
* Discovered that the pedals will probably always be standalone, as there's no QMK concept of 'two sets of layers and layer states'.  (which is totally fine)
* Discovered that you can do gpio triggering from QMK...so what would that mean for our 'sync' conundrum?

## Two weeks in usage notes
* Toe button sticks a lot - ideally we move to something with less travel
  * mk3 do diy pcb, microswitch/led
* Side buttons are handy but not very ergonomic; mk3 should have more toe buttons in a splay?
* The trackball works great but I don't actually switch layers that often
* led ring is super fun but turns the red ball black when looking at it - a transparent ball w. frosted surface would be ideal...
  * bomtarnes resin-printed a trackball with these characteristics...
* My heels go numb after a while - a me-problem? ... probably just me...?

## Features
* Four buttons per foot
* Trackball-powered layer switcher with integrated RGB indicator
* RGB all day long
* Prototype jank in spades

## Details
* Four buttons per foot
  * Pivot your foot on the heel left or right
  * Press hard on ball of foot
  * Press lightly with your big toe
* Adjustable heel cup distance (extend and re-print one small part)
* Split-keyboard allows you to move each foot wherever is most comfortable
* Tool-less wiring cover makes the build/troubleshooting a little less tiresome
* Silly trackball allows for layer switching - swipe ball left/right/up/down to change layers
  * I found on mk1 that I didn't change layers very often
  * You only have so many places to put functional foot buttons
  * Using a desk-mounted switcher is entertaining and maximizes button functionality
  * Design includes upper and lower shims for micro-adjustments w. minimal re-prints (PMW sensor lens-to-ball distance is a very tight tolerance)
* Management layer for eeprom resets and quick bootloader-ing
* "ledmap" code makes for easier per-key LED-ing

![handwired/arcpedals_mk2](https://i.imgur.com/uLvFw8G.png)
![handwired/arcpedals_mk2](https://i.imgur.com/v1zb3KZ.png)
![handwired/arcpedals_mk2](https://i.imgur.com/DY65eGE.png)
![handwired/arcpedals_mk2](https://i.imgur.com/F6Qt3zf.png)
![handwired/arcpedals_mk2](https://i.imgur.com/KEk4hFD.png)

## Links and files
* ArcPedals-mk1: https://github.com/christrotter/qmk_firmware/blob/arcboard-series/keyboards/handwired/arcpedals_mk1/readme.md
* ArcBoard-mk17: https://github.com/christrotter/qmk_firmware/tree/arcboard-series/keyboards/handwired/arcboard_mk17
* STLs and Fusion 360 files here: https://github.com/christrotter/3d-models/tree/main/keyboards/arcpedals-mk2
* Build journal: https://docs.google.com/document/d/1714zAB5GvLr3M8TnRpMvAdutThKMioJDGraUgG2VCB4/edit?pli=1#heading=h.r2089kgowj5j

## History
**Things I tried that didn't work:**
* mk1 pedals :D

**Things I considered:**
* _microswitches for buttons_ - but they require a pcb really, and I haven't dipped my toes into that deep pool
* _using forms to design the shell_ - I chickened out
* _backlighting the mk2 lettering_ - would have required re-printing the shell pieces

**What needs work:**
* The end plate does too much - assembly is awkward - maybe will be ok with the next item fixed...
* The rp2040 holder, trrs pcb holder, and jst holder all need to be merged into one piece.
* The base principles of the button motion mechanics really require a polished finish and tighter tolerances.  Had to do sanding to 220 grit to make it usable.
* The design of the spring/button retention coupled with the loose tolerances causes the button to catch on surfaces if not pressed dead-center.
* Spring tension is critical on the ball-switch, cuz you are resting your foot pressure on it.
* The trackball cable is a mega-jank JST 7-pin w. loose wires.  I got some wire sleeving but couldn't figure out how to route it quickly/easily.  Next time want to do a USB cable.

**Things I'll be trying next:**
* the location of the buttons is not perfect - toe button needs to come back toward the heel a bit
* tight tolerances, polishing, plus grease/lube
* a 'bridge' button (lift the foot to press)
* two toe buttons

## Parts information
* Hardware Supported: RP2040 w. mxledbit 'container' PCBs, ST7789 TFTs, 3D-printed chassis
* Hardware Availability: 
  * Waveshare RP2040-Plus: https://www.aliexpress.com/item/1005003504708746.html
  * per-key PCB: https://github.com/swanmatch/MxLEDBitPCB/tree/master/container (via JLCPCB)
  * wiring PCB: https://www.amazon.ca/Solderable-Breadboard-Electronics-Gold-Plated-Multicolor/dp/B081MSKJJX
  * TRRS PCB: https://www.aliexpress.com/item/32968034072.html
  * PMW3360: https://www.tindie.com/products/jkicklighter/pmw3360-motion-sensor/
  * Hotswap sockets: https://www.aliexpress.com/item/4001051840976.html
  * LEDs: https://www.aliexpress.com/item/4000475685852.html
  * LED ring: https://www.amazon.ca/dp/B07G9YH3HF
  * Spring steel: https://www.amazon.ca/dp/B0B491L6LV
  * M3 hot-melt inserts: https://cnckitchen.store/products/gewindeeinsatz-threaded-insert-m3-standard-100-stk-pcs
  * JST connectors: I highly recommend buying a JST crimper, connectors, and using 26awg silicone wiring - i got all of this off aliexpress
  * Trackball: 55mm, from a Kensington Expert

## Printing notes
* You will need m3 inserts from here: https://cnckitchen.store/products/gewindeeinsatz-threaded-insert-m3-standard-100-stk-pcs
  * The insert holes in the model are designed for this part's dimensions: 3.9mm holes, 8-10mm deep.
  * I found these inserts far superior to the cheapies online, hold better, goes in much nicer.
  * I did not design the Fusion stuff to easily replace this dimension, sorry.  :(
* The end plate needs to be printed vertically, turns out horribly when flat.
* The button 'dowels' need sanding, plus the sockets where they insert need sanding, I went to 220 grit.
* 100hrs of printing per side, roughly.
* I used PETG - this is probably a requirement for parts like the wiring cover and buttons.

## Spring notes
* tl;dr: Under tension, wrap the spring steel around a dowel with desired spacing and length
* https://www.youtube.com/watch?v=Us28iaPOitU
* I used some old laser printer rods that alread had a hole drilled through
* The dowel size you use should be like 25% smaller than your final spring's desired ID (interior diameter), cuz it expands upon releasing tension
* Don't use your expensive flush cutters on thick spring steel; I used a dremel with cut-off wheel
* The toe/side switches have springs really just light enough to provide "button return" power
* Ball switch has springs strong enough to support my foot at rest; 1.5mm maybe?

![handwired/arcpedals_mk2](https://i.imgur.com/CRVOIf6.jpg)

## Bootloader and flashing
First, update the variables in build.sh to suit user/build cores/etc.
```shell
#!/bin/bash
KB_PATH=handwired/arcpedals_mk2 #<--- this
HOME_DIR=/Users/christrotter/git/printing/qmk_firmware #<--- this
KB_DIR=$HOME_DIR/keyboards/$KB_PATH
USER_DIR=$HOME_DIR/users/christrotter #<--- this

BUILD_CORES=12 #<--- this (figure out how many logical CPU cores you have, adjust number accordingly)
KEYMAP='christrotter' #<--- this
KEYBOARD='handwired/arcpedals_mk2' #<--- this
```
Make example for this keyboard (after setting up your build environment):

    ./build.sh build

Flashing example for this keyboard:

    ./build.sh left
    ./build.sh right

See the [build environment setup](https://docs.qmk.fm/#/getting_started_build_tools) and the [make instructions](https://docs.qmk.fm/#/getting_started_make_guide) for more information. Brand new to QMK? Start with our [Complete Newbs Guide](https://docs.qmk.fm/#/newbs).

Enter the bootloader in 3 ways:

* **Bootmagic reset**: Hold down the left-most ball-of-foot pedal and plug in the keyboard
* **Physical reset button**: Quickly (within 250ms) double-press the 'boot' button on the PCB
* **Keycode in layout**: There is a 'MGMT' layer that has `QK_BOOT` and `EE_CLR` buttons available.
