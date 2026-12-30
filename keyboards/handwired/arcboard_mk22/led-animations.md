# Led animations

Animated leds on the mk22 (and later the pedals and WLED): an led's colour already says what a key does, and an animation
adds a second channel, which works under bright light, for colour-blind eyes and for two keys that share a colour. It also
looks good. This doc keeps the design, the decisions as they're made, what's open and the releases. It spans this firmware,
qmk-hid-host (the host, the menu-bar app, `devices/`) and wled-pipeline.

Status: all releases done. R6 (pedals) on the board 2026-12-20 (keyboard 5.35.0, pedals 1.6.1, the host, the app; the user: working). R5 (demo mode) committed 2026-12-20 (firmware 5.34.0, the host, the app; the user: commit it). R4 on the board 2026-12-20 (firmware 5.33.0 on both halves, the host, the app; the user: "works"). R0 done 2026-12-20 (firmware 5.29.1, positions in `keyboard.json`, checked against the board by the overlay). R3 on the board 2026-12-20 (firmware 5.32.0 on both halves; the host, the app; the user: "works"). R2 on the board 2026-12-20 (firmware 5.31.0, the host, the app); the layer's construction stripes to look at again (the user: "interesting... we'll come back to that"), WLED's effects not yet judged. R1 done 2026-12-20: firmware 5.30.0 on both halves (template 1.2.0's presets), the host (`layers.json`, `layers.bin`, live edits), the app's key editor (Animate) and the board animating, all checked on the board by the user; the scans unchanged (median 3,090 a second before, 3,103 after). Left from it: a mild flicker the user saw in the dpad's rainbow, not looked into; presets are edited in `layers.json` only (the app tunes a key, not a preset).

## Where it starts from

- The rgb matrix's mode is Solid Color; `rgb_matrix_indicators_user` (`rgb_ledmaps.c`) paints every led itself each frame:
  the layer stack for keys, thumbs, dpad and the panel, `encoder_leds.c` for the ring and the wheels, the fins, the startup
  charge, the sync bar. Animation already exists in pieces: the meeting keys breathe (`meeting.c`), the encoders cross-fade
  to their turn colours, the boot fins wave, the automouse fin pulses on WLED.
- QMK's own animations are modes: one effect over the whole board at a time. That fits board-wide states (sleep runs that
  way, `SLEEP_RGB_MODE`), not a key or a layer each with its own. Their maths (`quantum/rgb_matrix/animations/*_anim.h`)
  is mostly one led's colour from its colour, its index or position, and the time, which the keymap's renderer can call
  per led.
- Until R0 every led sat at `x: 4, y: 0` in `keyboard.json`, so nothing positional (bands, waves, stagger by place) could
  work.
- `g_rgb_timer` is synced to the other half by QMK's split rgb sync, so an animation timed off it is in step on both halves
  (the boot wave relies on this).

## Decisions

| Date | Decision | Who |
|---|---|---|
| 2026-12-20 | Animations are set in three places, the more specific winning: board, layer, key. App profiles can set them as a layer does (profile level and per slot) | the user |
| 2026-12-20 | Board level is a top-level field in `layers.json` / the board template, so it syncs and versions with the board (not a firmware setting) | the user |
| 2026-12-20 | Presets: the board level defines named presets and tunes them; a layer or key picks a preset and can tune it further | the user |
| 2026-12-20 | A layer's animation applies to the layer's transparent leds (those whose colour falls through to a lower layer), its fin and WLED's layer segment, by three checkboxes, at least one on (WLED's could get tiring) | the user |
| 2026-12-20 | Construction: on a layer, spatial waves of yellow and black; on a key, yellow and black alternating (to start) | the user |
| 2026-12-20 | Breathing is in step across leds by default; stagger is a checkbox | the user |
| 2026-12-20 | Encoders: a clean cross-fade between the still animation and turning; a VU meter sweeping in the turn's direction is the kind of thing wanted | the user |
| 2026-12-20 | The fins can animate, as a layer's target | the user |
| 2026-12-20 | The VU meter is driven by how fast the encoder turns (rising with each step, decaying when it stops), on the keyboard alone, no host packet (open question 4) | the user |
| 2026-12-20 | An encoder's still colour can take an animation, as a key's led does | the user |
| 2026-12-20 | Demo mode cycles every preset across the board (keys, dpad, encoders, fin, WLED); a key press ends it; sleep stays as it is for now (open questions 2 and 3) | the user |
| 2026-12-20 | Demo mode is a state set from the app's config, separate from sleep. Sleep is in effect a board-wide, cross-device (keyboard and WLED) animation | the user |
| 2026-12-20 | The pedals animate in step with the keyboard: the keyboard's clock rides its layer state to them (R6) | the user |
| 2026-12-20 | The pedals' indicator posts take a layer's or profile's own animation by its Fin target, the pedal leds that fall through by Keys; no Pedals target (R6) | the user |
| 2026-12-20 | Demo mode reaches the pedals, ending with the keyboard's (R6) | the user |
| 2026-12-20 | QMK's single-mode system isn't the engine; its effect maths is reused per led in the keymap's renderer | proposed, not rejected |
| 2026-12-20 | Positions come from qmk-hid-host's device definition (`devices/arcboard_mk22.json`, the board as the app draws it), written into `keyboard.json` by `tools/led-positions.py` there, so the app's drawing and QMK's positions have one source | R0 |
| 2026-12-20 | A key's tuning is kept on its cell: a preset's name, or the name with the fields it changes (`{"preset": "breathe", "period": 4000}`), not a new named preset | the user |
| 2026-12-20 | A key shows the animation set on the layer its colour comes from: a layer that gives a key its own colour and no animation shows it still; a key transparent on the top layer keeps the lower layer's colour and its animation. Leds that fall through get a layer's own animation in R2 | the user |
| 2026-12-20 | Positions are scaled evenly (circles stay round) to fill QMK's 64 rows and centred on 112, 32; the leds span x 23-201 (one unit is about 3 mm; 262 distinct places, the wheels' close pairs sharing) | R0 |

## The model (as far as decided)

- **Presets** (board level, `layers.json` top level, e.g. `animations`): a name, an effect (breathe, pulse, blink, rainbow,
  construction, wave, ...), its tuning (speed, depth, a second colour, stagger). The template ships a set; the board can
  change them.
- **Layer / app profile**: `{preset, tuning?, targets: [leds, fin, wled]}`, at least one target.
- **Key, encoder, profile slot**: `{preset, tuning?}`, over the layer's.
- **Demo mode**: a state the app sets; a board-level animation on the keyboard and WLED. **Sleep** stays its own state.
- Everything goes through the paths a led colour already takes: `layers.json` cells, `layers.bin`, live edits, the app
  profile push, the pedals' block, the encoders' still / ⟲ / ⟳. Each gets an animation field and an `_IDENT` bump; older
  firmware shows the colour.

## Open questions

Asked 2026-12-20 (the second round), not yet answered; none blocks R1's key animations:

1. WLED can't match the keyboard frame for frame: is the nearest WLED effect per preset (Breathe, Colorloop, Solid
   Pattern stripes) close enough? (R2)
2. ~~Does sleep become a preset?~~ Not for now: it stays as it is (the user, 2026-12-20).
3. ~~Demo mode: what does it show, and how does it end?~~ A cycle through every preset; a key press ends it (the user,
   2026-12-20; R5).
4. ~~The VU meter: driven by how fast the encoder turns, or by a real value?~~ Turn speed (the user, 2026-12-20; R4).
5. Release order (below): is it right?

To settle in the design, not questions for the user yet: what wins over an animation where something already draws over
a led (the meeting keys, the startup charge, the sync bar on the fins, the oneshot and automouse fades; the existing
overlays winning is the default); and whether to offer an "only for N seconds after entering the layer" option against
distraction (an idea).

Things to watch whatever the answers: the scan floor (1,000 master scans/s; every animated led changes every frame, so
`./pipeline.sh scans` measures each release), the app's board preview (it'll need to animate, in both looks; `render`
compares pixels, so it draws at a fixed time).

## Releases

- **R0, positions** (2026-12-20): real x/y for all 266 leds. Below.
- **R1, the engine and key animations**: the per-led renderer in `set_rgb_from_layer_stack` with the first effects
  (breathe, pulse, blink, rainbow, key construction), presets from the template, stagger by position; the `animations`
  section and per-cell animations in `layers.json`, `layers.bin`'s new entry, live edits, `_IDENT`; the key editor's
  Animate checkbox, preset and tuning; the board view animating. Measured with `scans` before it's done.
- **R2, layers**: layer-level animation with its three targets, the fin, spatial construction waves, WLED's layer segment
  (host and wled-pipeline).
- **R3, app profiles**: profile-level and slot animations (the profile push, `app-profiles.md`).
- **R4, encoders**: cross-fades between still and turning, the VU meter.
- **R5, demo mode**: the app's config, a host packet, the keyboard and WLED.
- **R6, pedals**: their block's leds.

## R1: the engine and key animations

### In layers.json (and the template)

- `animations`, top level, after `keycodes`: the presets by name, one a line, fields sorted (as `keycodes`), each
  `{"effect", "period"?, "depth"?, "colour"?, "colour2"?, "stagger"?}`. Synced and merged a preset at a time (cells
  `animations.NAME`, as `keycodes.NAME`). The template ships a set; a board changes or adds to it.
  - `effect`: `breathe` (a raised cosine), `pulse` (a quick rise, a slow fall), `blink` (on and off), `construction`
    (blink in `colour` and `colour2`, yellow and black by default), `rainbow` (the hue turning).
  - `period`: ms for one cycle, 200-20000 (defaults: breathe 3000, pulse 1500, blink 1000, construction 1500 (750 ms each colour, the user, 2026-12-20), rainbow 4000). Every preset and cell can set its own.
  - `depth`: 0-100, how far it goes towards `colour2` (or dark without one); 60 by default, construction 100.
  - `colour`, `colour2`: a colour as a led takes one (a name or `[h, s]`). `colour` replaces the key's own (construction's
    yellow); `colour2` is where it goes to, black without one. Rainbow ignores both.
  - `stagger`: false by default, so every led using it is in step; true offsets each led's phase by its place from left
    to right (`keyboard.json`'s x), one sweep across the board per period.
- `ledAnims` and `dpadAnims` in a layer, optional (none without them), shaped as `leds` and `dpad`: each cell `___t___`
  (no animation), a preset's name, or `{"preset": NAME, ...fields}` with the fields it tunes (`effect` can't change).
  Formatted, merged and synced as the led parts are; the cell is the whole value.
- A cell only matters where its layer gives the led its colour (the decision above).

### On the keyboard (firmware 5.30.0, `_IDENT` layers 9)

- `led_anims.c`: one entry per distinct animation (a preset with a cell's tuning folded in, resolved), at most 32, and per
  layer a byte per key and dpad led naming its entry (255 none). Compiled into `layers.c` from the template
  (`anim_table`, `key_animmaps` by `LEDMAP`, `dpad_animmaps` by `DPADMAP`), like the colours.
- `layers.bin` (any format): entry kind 9, an animated cell (`index` as kind 2's for keys with `sub` 0, the dpad's with
  `sub` 1; the value the table entry, 255 none), and kind 10, a table entry's field (`index` the entry, `sub`: 0 effect,
  1 period, 2 depth, 3 colour, 4 colour2, 5 flags: 1 stagger, 2 colour set, 4 colour2 set; `layer` 0). A file with any
  kind 10 replaces the compiled table and the compiled cells (the host then sends every animated cell, a few dozen
  entries); one without leaves both. They go as live edits like any cell (a first animation is its table's six fields per entry and its leds, under the 64-cell limit); taking one away waits for `layers.bin`, since a live edit only sets cells.
- Each frame, `layer_stack_color` also says which layer the colour came from; that layer's cell picks the animation,
  which is worked out from `g_rgb_timer` (in step on both halves) and the led's x. The meeting keys, the startup charge
  and sleep still draw over it. `scans` measures it before R1 is done.

## R6: pedals

- `layers.json`: each layer's optional `pedalAnims` (a row per foot, left, toe, ball, right, as `pedalLeds`; cells as
  `ledAnims`'), the last of a layer's parts. The pedals' leds animate from the layer their colour comes from, as a key's.
  A layer's own `animation` reaches the pedals too: its `leds` target the pedal leds that fall through it, its `fin`
  target the indicator posts (the pedals' fin). Not compiled into the pedals' firmware: the pedals animate from the
  host's layer block only.
- The layer block, format 2 (`_IDENT` pedal layers 3, pedals 1.6.0; the pedals' `layers-on-pedals.md`): after the
  header, the block's own animation table (a count, at most 8, then each entry's effect, depth, period (2), colour,
  colour2 and flags, 9 bytes), then per layer a flag byte (1 pedal cells, 2 animations) with the cells as format 1 when
  1, then when 2 each pedal led's table entry (8, 255 none) and the layer's own (entry, targets). The datablock grows
  to 512 bytes (wiping the old block once; the host sends it again). The host builds format 1 for older pedals.
- App profiles: a `PEDAL_*` slot's `anim` (entry type 4 on its slot, `0xE0`-`0xE7`) and the profile's own `animation`,
  from the same push and table the keyboard reads (`_IDENT` profiles 5 on the pedals). The master sends the other foot
  its animations over a new rpc.
- In step: the keyboard's `_LAYER_STATE` (`_IDENT` layer state 2, keyboard 5.35.0) adds byte 9 (1: the clock follows, 2:
  demo on), bytes 10-13 its `g_rgb_timer`, and in a demo 14-22 the preset running (as a table entry). The pedals keep
  the largest keyboard-minus-own difference of the last 8 (the one that came quickest through the host's relay) as
  their offset and animate on their `g_rgb_timer` plus it; the other foot gets it over the rpc. The keyboard sends its
  layer state at once when a demo starts, steps on or ends, so the pedals follow it within the relay's delay.
- Demo: every pedal led and indicator runs the keyboard's current preset, construction as stripes. A pedal press
  doesn't end it (the keyboard doesn't see the pedals); the keyboard's next key press does.
- The app: the key editor's Animate on a pedal (base layer or profile slot); the board animates the pedals as it does
  the keys, and their indicators with the layer's or profile's own when its Fin target is on.

## R5: demo mode

- Started from the app: Settings' Keyboard section has Demo: Start Demo and Stop. The app writes `demo-request.json`
  next to the config (`{"action": "start" | "stop"}`), and the host's demo provider (`providers/demo.rs`) takes it and
  sends `_DEMO` (`0x16`, `BA CE 16 <1 | 0>`), only to a device whose `_IDENT` byte 17 is 1 (the keyboard, 5.34.0).
- The keyboard (`led_anims.c`'s `led_anim_demo_*`): every key, dpad and encoder led and the layer fin run the board's
  presets one after another (the table in use: the layer file's when it has animations, else the compiled one), 6 s
  each (`LED_ANIM_DEMO_MS`), from the moment it started in `g_rgb_timer`, so both halves pick the same one; a led keeps
  its colour unless the preset has its own, construction runs as moving stripes. `_WLED` carries each preset as a layer
  animation, so WLED's layer segment follows. The ui sync carries the demo's state and start to the slave half.
- A key press (the matrix, not the trackball or the encoders) ends it, and the key still does what it does; the keyboard
  sleeping ends it too (the screen timeout or `UI_SLEEP`: the sleep look takes over). WLED goes back to the layer's.
- Not in it: the panel, sleep (stays as it is). The pedals follow it from R6.
- From 6.12.0 there's a second one to test the leds with, a rainbow wave over every led of both halves, the panel and all
  fins too (`_DEMO` 2, `led_anim_wave_draw`). The first one runs all five effects by
  their defaults, then what else the layers have; white leds run it in the layer's colour. Starting either wakes the keyboard and counts as input for the screen timeout.

## R4: encoders

- `layers.json`: each layer's optional `encoderAnims` (one row of six, the encoders' order, cells as `ledAnims`') and
  `encoderTurns` (one row of six: `___t___`, `sides`, `meter`), after `dpadAnims`. `layers.bin` entry kind 9 sub 2
  (index the encoder) and kind 12 (`[layer, 12, encoder, 0, 0, style]`); `_IDENT` layers 11, firmware 5.33.0. Compiled
  in as `encoder_animmaps[]` (`gen-layers.py`).
- App profiles: an encoder slot's `anim` (entry type 4 on its led slot `0xF0 + encoder`) and `turn` (entry type 5 on the
  same slot, the style in byte 2); `_IDENT` profiles 6. Its part rides the 5.32.0 animation rpc.
- The keyboard (`encoder_leds.c`): the still colour comes down the stack as before; its animation and the turn style
  are each the highest active layer's that sets one (`_APP`'s from the profile), whichever layer the colour came from;
  `sides` without a style. The animation runs per led (`led_anim_rgb`, staggered by the led's x), and the turn colours
  still fade over it.
- **sides**: the old fade on the side the turn heads to. **meter**: a bar in the turn colour that grows with each step
  (`ENCODER_METER_STEPS`, 6, from empty to full), from the far end towards the side the turn heads to (the ring from
  one end of its arc, a wheel's far pair then its near pair, the lit led's edge blended), holds `ENCODER_METER_HOLD_MS`
  (150) after the last step, then empties over `ENCODER_METER_DECAY_MS` (700) from full; a step the other way starts it
  again that way. So turning fast fills it, slowly barely lifts it.
- The app: the key editor's Animate on an encoder (base layer or profile slot) with a Turn row (Sides / Meter /
  Transparent); the board animates the still colour (not the meter: the board doesn't turn).

## R3: app profiles

- `profiles.json`: a slot's `anim` (keys and dpad directions; encoders are R4, the pedals R6) and the profile's
  `animation` with its targets, cells as `layers.json`'s, against the board's presets (the sync worker hands them to
  the pusher, `led_anims::publish`, which reloads the profiles when they change).
- The push (`app-profiles.md`, entry types 2-4): the profile's own table of up to 8, each slot's entry, the profile's
  own on slot `0xFB`. `_IDENT` profiles 5, firmware 5.32.0.
- The keyboard: `_APP` animates as a layer does (its leds, the keys that fall through it, the fin, WLED). A slot's
  animation runs on its led whatever colour it shows, unless the colour comes from a layer that animates it itself
  (a profile often animates a key without recolouring it). The master sends the slave half its part over
  `RPC_ID_USER_APP_KEY_SYNC` (QMK's 32 transaction ids are all used; told apart by size), only while the profile has
  animations and once after a change.
- The app: the profile editor's Animate row with Keys / Fin / WLED; a key or dpad slot's Animate in the key editor;
  the board animates them.

## R2: layers

- `layers.json`'s layer `animation`, optional (none without it), after `colour`: a preset's name, or `{"preset": NAME,
  ...tuning, "targets": [...]}`, its tuning as a key cell's; `targets` one or more of `leds`, `fin`, `wled`, `["leds",
  "fin"]` without it (WLED, which could get tiring, is ticked by hand). Not on a host layer yet (`_APP` is R3). Merged
  and synced as the layer's label and colour are (cell `layer.animation`).
- **leds**: a led whose colour falls through the layer (to a lower one) and has no animation of its own there takes the
  highest active layer above it with an animation on its leds (`rgb_ledmaps.c`'s `fall_through_anim`). A key's own wins
  (key over layer). Construction runs there as diagonal stripes, 24 units a pair (about four keys), moving one pair
  along per period (`led_anim_rgb`'s wave); the other effects as on a key, stagger included. The bottom layer has
  nothing falling through it, so its animation only shows on the fin and WLED.
- **fin**: the layer fin runs it (one colour per fin, so construction alternates there).
- **wled**: `_WLED` adds the animation (`data[7]` effect, `[8..9]` period, `[10]` depth, `[11]` flags, `[12..14]`
  colour2, its colour in `[4..6]`), and the host runs WLED's nearest on the layer segment (`keyboard.rs`'s
  `wled_layer_payload`, proposed for open question 1): breathe Breathe (2), pulse Heartbeat (100), blink Blink (1),
  construction Running (15, moving bands of its two colours), rainbow Colorloop (8), or Rainbow (9) when staggered; its
  second colour colour2, or its colour dimmed by the depth; WLED's speed guessed from the period
  (`256 - period / 40`). Without one the segment is set back to Solid.
- `layers.bin` entry kind 11 (its table entry and targets), `_IDENT` layers 10, firmware 5.31.0. The app: the base layer's
  page has the layer's Animate row (the key editor's controls) and Keys / Fin / WLED; the board animates the keys that
  fall through the shown layer and its fin.

## R0: positions

`tools/led-positions.py` in qmk-hid-host works out every led's place and writes `keyboard.json`'s
`rgb_matrix.layout` x and y (nothing else; it checks the rest is unchanged). `--check` says whether `keyboard.json` is
current; every run draws `qmk-hid-host/target/led-positions/preview.png` (and `.svg`): the board in QMK's 224 × 64, each
led numbered by its global index, coloured by segment.

Where each comes from (in the device definition's render pixels, the right half, about 6 to the mm; the left half its
mirror, the halves `gap` apart, as the app draws them):

| Leds | Chain (per half) | Source | Checked |
|---|---|---|---|
| keys, thumbs | 0-28 | each part's centre; its `led` (LEDMAP's argument order) reordered by `LEDMAP`'s body (`rgb_ledmaps.h`) | the order matches `LEDMAP`'s comment (each column y, h, n, top row); not on the board |
| ring | 29-44 | the ring led pcb (`~/git/kicad/mk22-ring-led-pcb`): 16 leds on a 49.6 mm arc, 7.7° apart, 115.5° in all, which is the device's visible arc (112°); placed at the middle of the device's ring band | **assumed**: chain 0 (U1) at the arc's upper end on both halves (from `*_ENCODER_TOP_A`, taking the ring's "top" as its upper end) |
| top encoders | 45-48 (enc1, the lower wheel), 53-56 (enc2, the upper) | the top encoder pcb's 2×2 square (10 × 2.5 mm): side A (chain 0 + 3) above the wheel (`*_ENCODER_TOP_A`), B below | which of a side's two leds is which across the wheel is a guess; 2.5 mm is under one QMK unit (~3 mm) |
| dpad | 49-52 | each direction's part (`led` is `DPADMAP`'s chain order) | follows the device definition, which places the left dpad's left direction on the right of the mirrored dpad (see below) |
| fins | 57-72 | four leds along each fin (`case.fins`, back to front), fin by `rgb_ledmaps.c`'s `indicator_fin` | **assumed**: the leds run outward along a fin (away from the other half) on both halves |
| panel | 73-132 | the wing's two bars (`case.panel`): the logo's runs (offsets 17-26 and 33-42) on the logo bar, the other 40 along the surround | **placeholder**: the panel pcb isn't in `~/git/kicad`; the surround top to bottom in chain order, the logo's first run down and its second up |

### Checking the positions

`tools/led-positions.py --overlay` draws the app's own board (the render tool's `leds` mode, the System look, dark) with
every led where the generator puts it, labelled by segment and its place in that segment's chain: K keys, T thumbs, R
ring, E1 / E2 the lower and upper wheels, D dpad, F fins, P the panel by offset (`qmk-hid-host/target/led-positions/
overlay.png`). The user corrects it from what the board shows; no flash needed (the user, 2026-12-20: a build is too
heavy a way to check a guess).

What the code and its history already settle: the keys' and thumbs' chain (`LEDMAP`, which the startup charge's rows
rely on), the dpad's (`DPADMAP`), the wheels' and the ring's top side (`*_ENCODER_TOP_A`, unchanged since the turn
colours came in on 2026-12-11, so in daily use since), which fin each indicator led lights (`indicator_fin`, the layer fin
in front), and which panel leds are the logo (`RGB_PANEL_LOGO_*`). What nothing has needed, since each is lit as one
colour, and so is only guessed: the order along a fin, the order inside the logo and the surround, and which of a wheel's
two leds on a side is which (under a QMK unit apart, so it doesn't matter).

A check build was made first (sleep as Gradient Left Right); it was never flashed, and was trashed 2026-12-20.

### Notes from R0

- The device definition gives the left dpad's left direction (`L_DPAD_LEFT`, led 1) the same place as the right half's,
  so the mirroring puts it on the right of the left dpad, and its led there (checked below: it is).
- The overlay is a static render, not a mode in the app; it's what Claude and the user both look at.
- The user's first look at the overlay (2026-12-20): close. The fins are right (their order took work at the time, which
  `indicator_fin` keeps); the panel's guess stays until it's seen lit. The left half is the right mirrored, but its pcbs
  are the same pcbs, not mirrored ones, so the generator places the left's ring chain the other way round (its U1 at the
  outer end) and doesn't swap the wheels' columns. The thumbs and the left dpad were checked by colour: on QWERTY the
  keyboard shows them as the app draws them (the user, 2026-12-20), so `LEDMAP`, `DPADMAP` and the device definition
  agree, and the left dpad's left direction really is on its right side.

## Log

- 2026-12-20: the idea and the first round of questions (the user); answers on layers' targets, board level in
  `layers.json`, presets, construction, stagger, encoders, profiles, fins, demo mode; R0 written: the generator, the
  positions, this doc. The user: round one was answered in full (question 1's wording was clear: the leds that fall
  through); open questions trimmed to the second round. Built 5.29.1 and the position check build; the check build flashed was the plain 5.29.1 instead (the newest in the archive), and the user asked for a render to correct instead of a build: the overlay.
- 2026-12-20: the overlay reviewed (above); the left's ring and wheels placed as the same pcbs, `keyboard.json` rewritten;
  thumbs and the left dpad checked by colour. R0 done; the check build trashed. Test builds that carry their instructions
  went into `improvements.md`'s ideas. The user: "let's get going" on R1, with the release order as it stands.
- 2026-12-20: R1 built and flashed (5.30.0 on both halves); `_QWERTY` given a breathe, a construction, a pulse and the
  right dpad's rainbow wave to try. The user: they look good, construction too fast (750 ms each colour now, and every
  speed and length configurable: `period` per preset and per cell); rainbow mostly even, with a mild flicker, maybe the
  leds being close together. Then the app: the key editor's Animate section (preset, cycle, depth, stagger, the tuning
  kept on the cell) and the board animating each led as the firmware does (not in step with the keyboard's clock); the
  user: "it works". R1 done.
- 2026-12-20: R2 built (5.31.0: a layer's own animation on its fall-through keys, fin and WLED) and flashed. The user:
  the stripes look "interesting", to come back to later; commit and keep moving.
- 2026-12-20: R3 built (5.32.0: app profiles animate, their slots and themselves) and flashed on both halves. The user:
  works; commit and keep moving.
- 2026-12-20: R4's questions: the meter by turn speed, and still animations on the encoders (the user). R4 built
  (5.33.0), the host and the app deployed, flashed on both halves. The user: works; commit and keep moving.
- 2026-12-20: R5's questions (the user): demo cycles every preset, a key press ends it, sleep stays as it is. R5 built
  (5.34.0), the host and the app deployed; to flash and try.
- 2026-12-20: R5 committed (the user: commit it). R6's questions (the user): the pedals in step with the keyboard, the
  indicators as the fin, and demo mode on the pedals too. R6 built (keyboard 5.35.0, pedals 1.6.0, the host 124 tests,
  the app), the host and app deployed; to flash and try.
- 2026-12-20: R6 flashed (keyboard 5.35.0, pedals 1.6.0). The user: pedal key and layer animations work, breathing in
  step, the demo starts; but every pedal showed red with an app profile on (1.6.0 read the profile's no-colour value
  into the led's colour; fixed in 1.6.1), and the Demo button became one button that follows the keyboard's demo
  (`demo-status.json`). Flashed 1.6.1; the user: working. R6 done.
- 2026-12-30: the user: the demo doesn't work on a board that isn't in use, and a rainbow wave from left to right over
  all leds, for testing them. 6.12.0 built (a demo wakes the board; the wave), with Arc Host's choice of the two. Flashed on the
  spare; the user: both demos work. Waking from sleep isn't tried yet.
