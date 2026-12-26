# App profiles: the chameleon layer

**Only for firmware before 6.0.0** (2026-12-26). From there on every layer is kept, sent and looked up as [`layer-files.md`](layer-files.md) says.

**Status:** in progress (2026-12-08). The plan for the first version is under "First iteration"; phase 0's formats were agreed on 2026-12-08 ("Formats (phase 0)"). Phase 1 (firmware, 2.8.0) and phase 2 (host) passed their checks on 2026-12-08. Phase 3 (firmware 3.0.0, plus the host asking for custom keycodes) passed its checks the same day, which meets the first success criterion. Phase 4 (the editor, grown into the App Profiles window) passed its checks on 2026-12-08. Phase 5 (two new apps from scratch) is what's left of the first iteration. Spans this firmware and `~/git/qmk-hid-host` (Rust host + the menu-bar app in `macos/`).

One keymap layer, `_APP`, that takes on the controls of whichever app or browser tab is focused. The profiles live in a file on the Mac, are edited from the menu-bar app, and are pushed to the keyboard over raw HID. Adding or changing a profile never means flashing.

This replaces the per-app layers (`_VSCODE`, `_FUSION`, `_CHROME`, `_KICAD`). QMK caps layers at 32, and there are far more apps than that worth customizing.

## Decisions so far

- **No flashing to change a profile.** Profiles compiled into the firmware were ruled out for this reason; see `wont-do.md`, "App profiles compiled into the firmware".
- **The keyboard stays the keyboard.** Moving the whole keymap to the host was ruled out: typing would depend on a user-space app, and it breaks at login, FileVault, boot and on other machines. See `wont-do.md`, "Whole keymap on the host".
- **The host decides what keys mean; the keyboard carries it out.** Typing, home-row mods, held layers and the mouse stay in QMK. The host only supplies the `_APP` layer's contents.
- **No changes to QMK core.** Everything goes through hooks that are already overridable (below).
- **The experience is consistent by default, and overridable per app.** If zoom is "drag-scroll up/down", it's that in every app, and each app profile supplies how that app zooms. Some apps don't fit, so a profile can deliberately override a trigger for its app (e.g. drag-scroll stays plain scroll, and zoom moves elsewhere). Overrides are explicit and shown as such, never accidental (see Actions).
- **Editing anything app-specific never needs a flash** (on the normal path): profiles, keys, LEDs, labels, action implementations and per-app trigger overrides all come from the host. A flash is only for changing the firmware itself (see "What still needs a flash").
- **Clicks never change.** Left, middle and right click are plain mouse buttons in every app, and no profile can touch them.
- **The menu-bar app may use Accessibility permission** (to read app menus for shortcut discovery). **No online shortcut lookup.** (2026-12-08)
- **Tier 2 becomes a global tools layer.** `_RECT` grows into a layer for OS-wide tools (Rectangle first), split into more layers only if it fills up.

## Layer tiers

There are three tiers. The first two are the keyboard's foundation; apps are built on top of them.

| Tier | Layers | Defined in | Needs the host? |
|---|---|---|---|
| 1. Core keyboard | `_QWERTY`, `_MOUSE`, `_SYMBOLS`, `_NAV`, `_MGMT` | firmware | no, always available |
| 2. Global tools | `_RECT` today (Rectangle window management), growing into a global tools layer | firmware | no, always available |
| 3. Apps | `_APP` (the chameleon layer) | host (`profiles.json`) | yes; empty without it |

"On top" here means built on, not higher priority. In QMK's layer stack, `_APP` sits **just above the base and below everything else**. So whenever you reach for a tier 1 or 2 layer (hold nav or symbols, tap rect, move the trackball), that layer wins over the app's overrides, in every app. An app can't hide or break the foundation.

The four app layers sit in that same spot today, for the same reason (issue 23, and the comment on `enum userspace_layers` in `arcboard_mk22.h`).

```mermaid
flowchart TB
    subgraph stack["QMK layer stack after the change: higher wins"]
        direction TB
        mgmt["6 · _MGMT · tier 1<br/>OSL from _NAV"]
        rect["5 · _RECT → global tools · tier 2<br/>OSL on a thumb"]
        nav["4 · _NAV · tier 1<br/>MO on two thumbs"]
        sym["3 · _SYMBOLS · tier 1<br/>MO on a thumb"]
        mouse["2 · _MOUSE · tier 1<br/>automouse / AM_Toggle"]
        app["1 · _APP · tier 3<br/>always on; host fills it"]
        qwerty["0 · _QWERTY · tier 1<br/>base"]
        mgmt --- rect --- nav --- sym --- mouse --- app --- qwerty
    end
    classDef tier1 fill:#dbeafe,stroke:#1d4ed8,color:#000
    classDef tier2 fill:#dcfce7,stroke:#15803d,color:#000
    classDef tier3 fill:#fef3c7,stroke:#b45309,color:#000,stroke-dasharray: 5 5
    class mgmt,nav,sym,mouse,qwerty tier1
    class rect tier2
    class app tier3
```

**Tier 2 as a global tools layer.** `_RECT` only uses the right half today; the whole left half is transparent. So it has room for other OS-wide tools before it needs splitting, and layers aren't scarce any more (7 of 32 after the merge). "Global" means the tool does the same thing whatever app is focused, so it stays a plain keycode and works without the host. Something that's the same *intent* but done differently per app (mute in Zoom vs Meet) is an action instead.

Replacing four app layers with one renumbers the layers above it. `_MOUSE` goes from 5 to 2, so `AUTO_MOUSE_DEFAULT_LAYER` in the keymap `config.h` changes with it; the `_Static_assert` in `pointing.c` catches a mismatch.

## Actions: the same experience in every app

Some things you do in every app, but each app does them differently:
- **zoom:** plain scroll in some apps, ⌘+scroll in others, ⌘= / ⌘− in others
- **pan** (grab the page and move it): middle-drag, space+drag, or just scrolling both ways
- **back / forward, previous / next tab, mute**

The aim is that you decide **once** how each of these feels on the keyboard ("zoom is drag-scroll up/down"), and it feels that way everywhere. Each app profile only says how *that app* carries it out.

There are three layers to it:

| | What it is | Default comes from | An app can override? | Example |
|---|---|---|---|---|
| **Slot** | a control or gesture the foundation marks as app-dependent | tier 1 / 2 keymap (firmware) | no: the slots themselves are fixed | right ball in drag-scroll, vertical |
| **Action** | what that slot means | your defaults (host) | yes, for apps that don't fit | that slot = zoom; in some odd app, = plain scroll |
| **Implementation** | what's sent to the app | the app's profile → your defaults → firmware | yes, that's the point | Fusion: plain scroll · Figma: ⌘ + scroll · Chrome: ⌘= / ⌘− |

The rule: **the experience is the same everywhere unless an app profile says otherwise, and when it does, that's visible.** A tier 1 or 2 layer feels right in every app because its slots adapt, while everything else on it stays fixed.

What's never a slot, so never changes: plain keycodes in tier 1 and 2, meaning clicks, letters, modifiers and global tools.

### Overrides for apps that don't fit

Generalizing only goes so far: some apps are unintuitive, or just work differently. A profile can, for its app only:
- **give an action a different implementation:** the normal case (Figma zooms with ⌘+scroll)
- **point a slot at a different action:** drag-scroll vertical = plain scroll in an app where zoom makes no sense, with zoom moved to an encoder there
- **point a slot at a one-off implementation** with no named action: "in KiCad, this slot sends ⌘⇧M"
- **turn a slot off** for that app

Keeping overrides visible, so the keyboard never seems to change its mind:
- **In the editor,** each app's page shows every slot as *inherited* (your default) or *overridden* (this app), with a one-click "back to default".
- **On the board,** an overridden slot with an LED (keys, dpad, encoders) shows the profile's colour. A gesture has no LED, so the display could briefly show the change the first time it's used after an app switch (e.g. `ZOOM → SCROLL`). That's optional.

### The host resolves; the firmware only knows slots

Actions are a **host** idea. On each app switch the host resolves every slot, in this order:
1. the app's own slot override, or else your default action for the slot,
2. then the app's implementation of that action, or else your default implementation.

It then pushes the result: one implementation per slot. The firmware never sees action names. It only knows its slots, the implementation types it can carry out, and a built-in fallback for each slot for when there's no host.

That's what keeps edits flash-free. A new action ("orbit"), a new app, a different default or a per-app override all just change what the host pushes.

```mermaid
flowchart LR
    subgraph host["Host: on every app switch"]
        direction TB
        slot["each slot"] --> ov{"app overrides<br/>this slot?"}
        ov -->|"yes: one-off or off"| res["resolved implementation"]
        ov -->|"yes: another action"| act["action"]
        ov -->|no| defact["your default action<br/>for the slot"] --> act
        act --> ai{"app has its own<br/>implementation?"}
        ai -->|yes| res
        ai -->|no| defimpl["your default<br/>implementation"] --> res
    end
    subgraph kb["Keyboard: master half"]
        direction TB
        table["slot table in RAM"]
        fallback["built-in fallback<br/>per slot, in flash"]
        run{"carry out"}
        table --> run
        fallback -.->|"no host, or slot not pushed"| run
        run --> keys["keys: tap a shortcut"]
        run --> scroll["scroll: held modifiers,<br/>axis, direction, speed"]
        run --> drag["drag: hold buttons / keys<br/>while the ball moves"]
        run -.-> hostact["host action (later)"]
    end
    res -->|"raw HID push:<br/>only slots that differ<br/>from the fallback"| table
```

**`_APP` fits the same model:** each of its positions is a slot whose fallback is `KC_TRNS`. So the profile push is a single table covering both kinds:
- the foundation's slots: action keys, gestures, encoders marked as slots,
- `_APP`'s free-form extras.

**Push size (estimated):** only slots that differ from the built-in fallback are sent. At about 3 entries per packet, a typical app of under 20 entries is about 7 packets, and a big one of 40 entries is about 14. At one packet per millisecond, that's roughly 15 ms, which is not noticeable on an app switch.

**What the firmware can carry out.** The host chooses and tunes these per app, without flashing:

| Implementation | Settings | Used for |
|---|---|---|
| **keys** | a keycode with modifiers; for continuous gestures, also how much movement makes one tap | ⌘= / ⌘−, ⌘[ / ⌘], next tab |
| **scroll** | held modifiers, axis, invert, speed | zoom by (⌘+)scroll, pan by scrolling |
| **drag** | mouse buttons and/or keys held while the gesture lasts; the ball moves the pointer | pan by middle-drag or space+drag |
| **host action** (later) | forwarded to the host | anything a keystroke can't do |

Speed is per app, because apps zoom by very different amounts per scroll step. The same physical motion should feel the same everywhere.

**Without the host,** each slot uses its built-in fallback (e.g. zoom = ⌘= / ⌘−, back = ⌘[), so the foundation still does something sensible. A `defaults` block in the host's file changes these globally; an app profile changes them for one app. Neither needs a flash.

**Keys that are really actions today.** `keymap.h` has app-specific versions of the same intent hard-coded into global keys. Each pair would become one action:

| Intent | Today |
|---|---|
| back / forward | `KC_CHRMBACK` / `KC_CHRMFWD` (Chrome's ⌘[ ⌘]) |
| previous / next tab | `KC_TAB_L` / `KC_TAB_R`, and the right top encoder |
| zoom | `ZOOM_IN` / `ZOOM_OUT` (⌘+ / ⌘−), plus `GDOCZMIN` / `GDOCZMOU` for Google Docs |
| mute / video | `ZOOM_MUTE`, `ZOOM_VID` vs `MEET_MUTE`, `MEET_VID` |

**How continuous gestures work** (zoom, pan): the firmware tracks the gesture from start to end.
- **At the start,** it fixes which implementation to use, so a profile push mid-gesture can't change it halfway. It then presses any held modifiers, keys or buttons.
- **While the ball moves,** it turns the motion into scroll, taps or pointer movement.
- **At the end,** it releases everything it pressed. A ⌘ left held down would be the worst failure here, so release has to be certain: on the gesture ending, on a layer change, and on the master losing USB.

This runs on the master in the pointing task, which is already throttled to every 10 ms: ~0 scans (estimated).

**One firmware change needed:** the keyboard code merges both trackballs (`pointing_device_task_combined_kb`) before the keymap sees the report. Zoom on the right ball's drag-scroll, with the left ball still scrolling, means the keymap needs the right ball's scroll on its own. That's a small hook in `arcboard_mk22.c`, which is in this folder, so no QMK change.

### What still needs a flash

The normal path (adding or editing apps, overrides, actions, defaults, colours, labels) never does. A flash is only for changing the firmware itself:
- **the foundation:** which layers exist, plain keys on tier 1 and 2, and which controls are slots
- **a new kind of implementation**, beyond keys, scroll, drag and host action
- **a new kind of gesture slot**, e.g. a new ball mode
- **built-in fallbacks** (only matters when there's no host; the host's defaults replace them otherwise)
- **the push protocol or the split sync** (both halves)

To keep that list short, the first firmware version should mark generously: make every control that might ever need to be app-dependent a slot. A slot that nobody overrides behaves exactly like its fallback, so an unused slot costs nothing.

## Architecture

### The whole system

Dashed boxes are new.

```mermaid
flowchart LR
    subgraph mac["Mac"]
        direction TB
        menubar["Menu-bar app · Swift, macos/<br/>runs the host, logs, config editor"]
        editor["Profile editor window"]
        host["qmk-hid-host · Rust<br/>AppSense, Chrome tab, Time, Relay"]
        cfg[("qmk-hid-host.json")]
        prof[("profiles.json")]
        layout[("layout export<br/>from build.sh")]
        menubar -->|starts / restarts| host
        menubar -->|edits| cfg
        menubar --- editor
        editor -->|writes| prof
        layout -->|key names, positions| editor
        cfg --> host
        prof -->|reloads on change| host
    end
    subgraph kb["Arcboard mk22"]
        direction TB
        master["Master half<br/>whichever has USB"]
        slave["Slave half"]
        master <-->|"split serial, 1.2 Mbaud<br/>QMK's sync + piezo, UI,<br/>clock, kb_config RPCs"| slave
    end
    pedals["Foot pedals<br/>separate QMK board"]
    wled["WLED strip<br/>segments from wled-pipeline"]
    host <-->|"raw HID, 32-byte packets"| master
    host <-->|raw HID relay| pedals
    host -->|HTTP JSON| wled
    classDef new stroke-dasharray: 5 5
    class editor,prof,layout new
```

What goes over raw HID today (`hid_functionality.h`), and what this adds:

| Direction | Today | New |
|---|---|---|
| host → keyboard | app ID (`_APPSENSE`), heartbeat, clock, oneshot/rect commands | profile begin / entries / commit, bypass |
| keyboard → host | WLED layer colour, WLED mouse state, WLED sleep, screensaver, pedal layer cycle (relayed) | profile ack (generation), identify (key position, editor only) |

### Where each part runs

| | Master half | Slave half | Host |
|---|---|---|---|
| profile table (keycodes) | ✓ | – | source of truth |
| profile LEDs for its own half | ✓ | ✓ via RPC | |
| label, colour, bypass state | ✓ | ✓ via UI sync | |
| bypass key, typing-key check | ✓ | – | can also set bypass |
| app and tab detection, matching | – | – | ✓ |
| WLED | sends colour | – | calls WLED |

Either half can be master, so the slave path has to work from both sides.

### An app switch

```mermaid
sequenceDiagram
    participant mac as macOS
    participant host as qmk-hid-host
    participant m as Master half
    participant s as Slave half
    participant w as WLED
    mac->>host: app activated, or Chrome tab domain changed
    host->>host: match profile: domain, then app, then none
    host->>m: PROFILE_BEGIN(generation, label, colour)
    host->>m: PROFILE_ENTRIES × n (about 3 per packet)
    host->>m: PROFILE_COMMIT(generation, count)
    Note over m: waits until every key is up,<br/>then swaps tables and clears bypass
    m->>host: ACK(generation)
    m->>s: UI sync: label, colour, bypass
    m->>s: LED override chunks (generation)
    m->>host: WLED layer colour (existing _WLED packet)
    host->>w: set layer segment colour
    Note over host,m: no ACK, or the wrong generation:<br/>the host resends
```

### A key press

`layer_switch_get_layer()` asks `keymap_key_to_keycode()` about each active layer from the top down, and stops at the first one that isn't `KC_TRNS`. Overriding that one function is what lets `_APP` fill in, or fall through, without changing QMK.

```mermaid
flowchart TD
    press["key or encoder event<br/>slave keys reach the master over split"] --> tap["tap-hold, home-row mods"]
    tap --> walk["for each active layer, top down"]
    walk --> k2k{"keymap_key_to_keycode(layer, pos)<br/>overridden in the keymap"}
    k2k -->|"tier 1 / 2 layer"| flash["keymaps[], encoder_map[]<br/>in flash"]
    k2k -->|_APP| table["profile table in RAM"]
    table --> byp{"bypass on, and the base key<br/>is a typing key?"}
    byp -->|yes| trns["KC_TRNS"]
    byp -->|no| entry["profile keycode, or KC_TRNS"]
    flash --> found{"KC_TRNS?"}
    entry --> found
    trns --> found
    found -->|yes| walk
    found -->|no| rec["process_record_user, then USB report"]
```

### Bypass states

```mermaid
stateDiagram-v2
    [*] --> Active
    Active --> Bypassed: tap bypass key<br/>or host sees a text field
    Bypassed --> Active: tap bypass key<br/>or text field loses focus
    Active --> HeldBypass: hold bypass key
    HeldBypass --> Active: release
    Bypassed --> Active: app switch
```

## How it works

- `keymap_key_to_keycode()` is weak in core (`quantum/keymap_common.c`), so the keymap overrides it. For `layer == _APP` it returns the pushed keycode for that position, or `KC_TRNS`. For every other layer it does what core does. Encoders go through the same function (`KEYLOC_ENCODER_CW/CCW` rows), so encoder overrides need nothing extra.
- Empty slots are `KC_TRNS`, so anything the profile doesn't touch falls through to the base layer. With no profile (unknown app, or no host), `_APP` is empty and the board behaves exactly like the base layer.
- `_APP` sits where the app layers are now, just above the base, so every tier 1 and 2 layer still wins (see Layer tiers).
- The LEDs work the same way. `layer_stack_color()` in `rgb_ledmaps.c` reads a RAM table for `_APP` instead of `ledmaps[]`/`dpadmaps[]`, keeping the `___t___` fall-through.

## What a profile can change

Any position can be overridden. These are the ones the profiles are designed around (base functions from `keymap.c`/`encoders.c` as of 2026-12-08):

| Control | Base function | Notes |
|---|---|---|
| left dpad **left** | `KC_FINDER` (Spotlight) | the app layers already override this and colour its LED |
| left dpad **up** | `WHISP_REC` (Superwhisper) | |
| left dpad right / down | Esc / oneshot shift | possible, but these are used constantly |
| left dpad **press** | nothing | proposed home of the bypass key (below) |
| right dpad up/right/down/left | arrows | |
| left top encoder (lower) | `SFT_ALT_TAB` / `ALT_TAB` | encoders are CCW/CW pairs |
| left top encoder (upper) | media prev / next | |
| left ring encoder | volume | |
| right top encoder (lower) | Chrome tab right / left | |
| right top encoder (upper) | page down / up | |
| right ring encoder | `ALT_TAB` / `SFT_ALT_TAB` | |
| paddles (3 per half), thumbs | various | |

Each override can set:
- **keycode:** any QMK keycode, including modified ones (`LGUI(LSFT(KC_P))`), media keys and the keymap's custom keycodes (`ALT_TAB`, …). Profiles store custom keycodes by name, because their numbers move whenever `custom_keycodes` changes.
- **LED colour:** for the key, dpad direction or encoder.

Each profile can also give **implementations for actions** (see Actions), e.g. how this app zooms or pans.

Each profile also sets:
- **label:** shown in the display's layer cell.
- **colour:** the layer fin and the WLED layer segment, as the app layers' colours do now.

A QMK keycode can't hold a sequence (a macro, a snippet, an AppleScript). A later extension: an override can be a **host action** instead of a keycode. The keyboard forwards that key's press to the host, and the host runs the action. Typing never depends on it, because only those keys are forwarded.

## The bypass

The problem: a profile that remaps typing keys gets in the way when you need to type into a text box in that app.

**Rule that does most of the work:** bypass only hides overrides on **typing keys**, meaning positions whose base keycode is a letter, number, punctuation, space, enter or backspace. The firmware works this out from the base layer, so it needs no configuration. Dpad, encoder, paddle and thumb overrides stay live while bypassed. Usually that's what you want (scrubbing a timeline with an encoder while typing a name), and it means a profile that only touches controls never needs a bypass.

**Manual toggle** (a new custom keycode, e.g. `APP_BYPASS`; proposed on the left dpad press, which is free on the base layer):
- **tap:** toggle bypass on or off
- **hold:** bypass while held (QMK's `LT(0, …)` tap/hold trick, like `MAGIPLAY`)
- **switching app** turns bypass off again, so it never carries over by accident
- **shown on the board:** the overridden typing keys go back to their base colours (this happens on its own, since the overrides are hidden), the layer fin turns white, and the label shows the bypass (e.g. `FIGMA` dimmed, or `TYPE`). Optionally a haptic tick.

**Automatic, later:** the host watches which UI element has focus using the macOS Accessibility API, and sends "bypass on" when it's a text field or text area. Not verified:
- it needs Accessibility permission,
- Chrome only exposes web page text fields to the Accessibility API while it thinks an assistive tool is running, which may slow it down. Worth a test before relying on it.

The manual toggle stays as the override.

**Bypass state** lives on the master: `keymap_key_to_keycode()` checks it, and a key or the host can set it. It's synced to the slave in the UI sync struct for its LEDs and label.

## The profile file

On the Mac, next to the host's config (`~/Documents/qmk-hid-host/profiles.json` for the installed host). Names, not numbers:

```jsonc
{
  "Figma": {
    "match":   { "bundleId": "com.figma.Desktop" },   // or { "domain": "figma.com" } for a browser tab
    "label":   "FIGMA",
    "colour":  "MAGENTA",
    "keys": {
      "L_DPAD_LEFT":  { "keycode": "LGUI(LSFT(KC_P))", "led": "MAGENTA" },
      "L_DPAD_UP":    { "keycode": "LGUI(KC_D)",       "led": "CYAN" }
    },
    "encoders": {
      "R_TOP_UPPER":  { "ccw": "LGUI(KC_LBRC)", "cw": "LGUI(KC_RBRC)", "led": "MAGENTA" }   // an app-only shortcut; zoom lives in the foundation
    },
    "actions": {
      "zoom": { "scroll": { "mods": ["LGUI"], "speed": 0.5 } },
      "pan":  { "drag":   { "keys": ["KC_SPACE"], "buttons": ["left"] } }
    }
  },
  "defaults": {                                       // under every app profile; firmware defaults under this
    "actions": {
      "zoom": { "keys": { "in": "LGUI(KC_EQUAL)", "out": "LGUI(KC_MINUS)" } },
      "back": { "keys": "LGUI(KC_LBRC)" }
    }
  }
}
```

The app examples are illustrations; I haven't checked each app's real zoom and pan bindings.

- **Matching:** a domain profile beats the browser's app profile, which beats no profile. Bundle IDs rather than display names, since names can change between versions.
- **Position names** (`L_DPAD_LEFT`, `R_TOP_UPPER`) map to `keyboard.json` layout indexes and encoder numbers. `./build.sh` can export that table, plus the base keymap and custom keycode names, to a file the host and editor read. That only happens when the firmware changes, so it isn't an extra step. The keyboard reports a build ID so the editor can warn when the export is stale.

## Keyboard side (one-time firmware work)

- `_APP` layer replaces the four app layers (frees three layers).
- Slot table in RAM: one entry per slot (`_APP`'s 74 positions and 12 encoder directions, plus the foundation's slots), each an implementation type and its settings (~8 bytes), plus LED colours. About 1 KB, small next to the ~80 KB of free RAM. A built-in fallback table in flash sits underneath it.
- `keymap_key_to_keycode()` and LED lookup overrides, with the typing-key bypass check.
- Raw HID receive, in place of the `_APPSENSE` switch:
  - `PROFILE_BEGIN(generation, label, colour)`
  - `PROFILE_ENTRIES`: about 3 entries (~8 bytes each) per 32-byte packet
  - `PROFILE_COMMIT(generation, count)`
  - `BYPASS(on/off)`

  Entries go into a second buffer. Commit swaps it in **only once every key is up**, so a key held across a swap can't come back up as a different keycode and get stuck. Sleep requests already wait the same way. The bypass toggle waits too, apart from the bypass key itself.
- The keyboard acks the generation it's showing, so the host can resend after a reconnect or a dropped packet.
- Display: the layer cell shows the profile label when `_APP` is the top layer.
- WLED: `send_wled_layer` sends the profile colour.
- Optional extras:
  - **identify:** while the editor is open, pressing a key on the board reports its position instead of typing it, so the editor can select it.
  - **highlight:** clicking a key in the editor flashes its LED on the board.

### Split
- Keycodes only matter on the master (`process_record_*` runs there).
- The slave needs its half's LED overrides, the label, the profile colour and the bypass state. The label, colour and bypass go in the existing UI sync struct. The slave's LED overrides go in a new RPC sent in chunks on change, with the generation number in the periodic resend, so a slave that missed a chunk catches up.
- Every new RPC ID means flashing both halves once.

### Performance (estimated, not measured)
- Key lookup happens once per key press: ~0 scans.
- LED lookup reads RAM instead of flash, at the same cost as today's ledmap read: ~0 scans.
- A profile push is a few packets per app switch, plus a few RPC chunks: well under one frame. It adds no per-scan work.

## Host side (qmk-hid-host)

- Load `profiles.json` and reload it when it changes. Today the config is read once at startup.
- On app or tab change (AppSense and `chrome_tab.rs` already detect both): find the profile and push it. With no match, push an empty profile.
- Push the focused app's profile again on start and on reconnect. That's the existing "send the focused app on start/reconnect" idea (qmk-hid-host issue 16).
- Optional: automatic bypass from the focused element (above).

## Editing (menu-bar app, `macos/`)

### The flow

1. You're working, and you hit an app that could use custom behaviour.
2. In the menu-bar app, choose **Target app to customize** (crosshairs icon).
3. The cursor becomes crosshairs labelled **App?**. The window under the cursor is highlighted, and you click it. Escape cancels.
4. If it's a browser, the cursor becomes crosshairs labelled **Tab?**, and you click the tab. A "whole browser" choice is offered as well, for things like back/forward that should apply to every site.
5. A small window shows **Looking up shortcuts…** while the app's shortcuts are gathered (see "Shortcut discovery").
6. The editor lists the slots. Each has a dropdown of the shortcuts found, with likely matches already chosen (see "The editor").
7. You set what you want and press **OK**.
8. The editor writes `profiles.json` and closes, and the target app comes back to the front. The host sees the app is focused, pushes the profile, and the new behaviour works straight away. Nothing restarts and nothing is flashed.

The menu also keeps **Customize Figma…** for the app you were last using, as a one-click shortcut past steps 3–4. Opening a menu-bar menu doesn't change which app is focused, so that app is already known.

### How the picking works (macOS details; not yet tried)

- **The crosshair cursor.** An app can only change the cursor over its own windows. So picking mode puts up a clear, borderless window over every screen. It shows the cursor and label, and catches the click. Screenshot tools' window pickers work the same way.
- **Which app was clicked.** The window list gives each window's bounds and owning process. The process gives the app's bundle ID. Window *titles* would need Screen Recording permission, but bounds and owner don't.
- **Which tab was clicked.**
  - **Option 1, simpler:** after the browser is picked, drop the overlay and let the click go through to the tab. The tab becomes active, and the active tab's domain is read the way `chrome_tab.rs` already does (Automation permission, already granted).
  - **Option 2:** keep the overlay and find the tab under the cursor through the Accessibility API. Chrome exposes its tab strip there, but that's not verified.

  Option 1 is enough.
- **Safari, Arc etc.** need their own way to read the active tab, as Chrome does today.

### Shortcut discovery

There's no single source of "an app's published shortcuts", so the lookup combines these, in this order:

| Source | Covers | Notes |
|---|---|---|
| **The app's menu bar**, read through the Accessibility API | every menu item that has a shortcut, in native and Electron apps | reflects the shortcuts as the app has them now, including ones you've changed. Needs Accessibility permission. Covers most of what apps publish. |
| **A curated library** shipped with the host, plus your own additions | what menus don't show: zoom/pan behaviour (⌘+scroll vs plain scroll vs middle-drag), web apps, shortcuts only listed in docs | grows as you customize apps; the editor offers "save to library" |
| **Record a shortcut** | anything else | press it on the Mac |
| **Shortcuts page** (a URL you give) | web apps and the long tail | not parsed: saved in the profile and opened beside the editor, so you can read it while recording. Comes back next time you edit the app. |

For a web app (Figma in a browser, Onshape, Google Docs), the menu bar is the browser's, so the library, recording and the shortcuts page carry it.

Ruled out (2026-12-08):
- **online lookup** (e.g. asking an AI model for an app's shortcuts): not wanted
- **fetching and parsing a shortcuts page automatically:** every site lays its list out differently, writes shortcuts differently (`Cmd+Shift+P`, `⌘⇧P`, Windows-only `Ctrl+…`), and some only build the page in the browser. Hand-written parsing rules would be fragile, for a handful of slots per app.

A possible later step: paste a copied part of the page into the editor, and it picks out the shortcuts. Only if recording them gets tedious.

### The editor

- **Slots first, keyboard picture second.** The list shows the foundation's slots (zoom, pan, back/forward, tabs, …) and the app keys (left dpad, encoders). `_APP`'s other positions are under "more keys", on the keyboard picture.
- **Each dropdown fits its slot:**
  - **key slots** list single shortcuts
  - **encoder slots** list *pairs* (Zoom In / Zoom Out, Next / Previous Tab); discovery pairs menu items with opposite names
  - **gesture slots** list ways of carrying it out (plain scroll, ⌘+scroll, ⌥+scroll, ⌘= / ⌘−), each with a **Try it** button. A menu won't say how an app zooms with the mouse, so trying it is the quickest way to find out.
- **Pre-filled from your defaults.** Each foundation slot starts from its default action, and the dropdown already selects the menu item whose name matches it (a "Zoom In" menu item for zoom). Usually you only confirm, or fix the odd one.
- **Every slot shows inherited or overridden.** Picking something else for a slot overrides it for this app only. "Use this slot for something else" points it at a different action. "Default" clears the override.
- **LED colour** per key, plus the label and colour for the whole profile.

Discovery and the editor live in the menu-bar app (Swift), where macOS's Accessibility and AppKit APIs are easiest to reach. The Rust host only reads `profiles.json`.

## When things go wrong

| Situation | What happens |
|---|---|
| host not running (login, FileVault, other Mac) | `_APP` empty: base keymap |
| host quits mid-session | last profile stays until the next push; whether to clear it when the heartbeat goes red is an open question |
| packet lost mid-push | no commit, so the old profile stays; the host resends when the ack generation doesn't match |
| profile changed while a key is held | waits until every key is up |
| unknown position or keycode name in the file | the host skips that entry and logs it; the editor never writes one |

## First iteration

**Done when:**
1. The four app layers are profiles (VS Code, Fusion with Onshape, Chrome, KiCad), behaving as they do today, and the layers are gone from the firmware.
2. Two new apps have been added from scratch through the editor, with no flash, and work as soon as you press OK.

### In and out

| In the first iteration | Later |
|---|---|
| `_APP` layer, slot table, push protocol with ack and resend | foundation slots and actions (zoom, pan, back/forward, tabs, mute) |
| slot type **keycode** only | scroll, drag and host-action types; gesture slots |
| app slots: left dpad (all 5 directions), 6 encoders × 2 directions | paddles, thumbs, other positions, and the keyboard picture |
| LED colour per slot, profile label and colour, WLED colour | identify mode, LED highlight from the editor |
| match by bundle ID or app name, and by Chrome domain | Safari, Arc |
| crosshair picker, Chrome tab, menu-bar discovery, record, shortcuts URL | curated library, paste-and-parse |
| live reload, refocus the app on OK | the `ZOOM → SCROLL` display hint |
| | bypass: not needed while profiles only touch the dpad and encoders, which aren't typing keys |

The formats are built for the later items, so adding them doesn't change what's already stored or sent:
- slot entries carry a type byte, though only "keycode" is used at first
- slot IDs leave room for the foundation's slots
- `profiles.json` reserves `actions` and `defaults`

### Phases

Each phase ends with a board check before the next one starts.

**Phase 0: formats (no code).** Agree three things:
- the first iteration's subset of `profiles.json`
- slot IDs and position names
- the raw HID packets: begin / entries / commit / ack

Recorded under "Formats (phase 0)" below. The host, the editor and the firmware all depend on them.

Fallback: v2.7.0, the firmware from before this work, is saved as known-good (`pre-app-profiles`). If a phase 1 or 3 build misbehaves, `./build.sh restore` then `./build.sh flash` puts it back on each half without building.

**Phase 1: firmware, `_APP` alongside the old layers.**
- Add `_APP`, the slot table, the `keymap_key_to_keycode()` and LED overrides, and the push packets.
- Swaps wait until every key is up.
- The label goes on the display, and the profile colour on the layer fin and WLED.
- Slave sync: label and colour in the UI sync, plus the LED override RPC.
- Keep the four old layers and `_APPSENSE` working, so the current host still works throughout.
- A small `claude-tools/` script pushes a test profile over raw HID, so this phase can be tested before the host changes.

Built 2026-12-08 as 2.8.0 (`app_profile.c`; readme "app profiles"), and its board checks all passed the same day. As built:
- `_APP` is layer 5, between `_KICAD` and `_MOUSE`, so the layers above move up one until phase 3.
- Key slots take keycodes anywhere, but only the dpads' leds take colours so far. An entry's led for another key, or for an encoder (whose leds light the whole encoder), is ignored. Other keys' leds need a matrix-to-led table, which `keyboard.json` doesn't have. (Since then: the encoders' in 5.9.0, the keys' and thumbs' in 5.10.0, found through the `LAYOUT` and `LEDMAP` macros.)
- `_APP` is on while the profile has a label or any entry.
- Each push replaces the whole profile, so a slot it leaves out goes back to the layers below. A profile with no label shows `APP` with a white fin (`LAYER_APP_COLOUR`).

Flash both halves (new RPC and sync fields). On the board, check:
- the pushed key works and its LED shows on the right half (try both halves as master)
- a swap while holding a key doesn't leave it stuck
- an empty profile falls back to the base layer
- `SCANS` is unchanged

**Phase 2: host pushes profiles.**
- qmk-hid-host loads `profiles.json`, matches the focused app or Chrome domain, and pushes the profile on each switch, on connect and when the ack doesn't arrive.
- A profile's `match` takes a list, e.g. Fusion matches the Fusion app and `cad.onshape.com`.
- Hand-write the four profiles from today's layers: the left dpad left key and LED colour, plus the layer colour.
- The host stops sending app IDs.
- The host's packet path gets a real queue first: today it drops packets sent back to back (see Formats: Host changes).

Built 2026-12-08 in qmk-hid-host, and its checks all passed on the keyboard the same day. As built:
- `src/profiles/`: loads `profiles.json` (reloaded on the next switch after it changes), resolves the focus, encodes the packets; unit tests check the bytes against the ones the firmware accepted in phase 1.
- `src/profiles/pusher.rs`: its own thread; pushes on each app or tab change and whenever a keyboard connects, waits 250 ms for the ack, resends up to 3 times with a new generation, and skips a push when that profile is already on the keyboard.
- Both broadcast channels hold 64 packets instead of 1 (host issue 2). The relay no longer forwards profile acks.
- AppSense no longer sends app IDs or uses `chromeTabMappings`; a profile's `match` covers domains.
- Keycode names come from a table generated from qmk_firmware (`tools/gen-keycodes.py`).
- `dist/profiles.json` holds the four profiles; `install.sh` copies it next to the config if there isn't one.

Check: each app switches its profile, Onshape gets Fusion's, and a USB re-plug or host restart brings the profile back.

**Phase 3: firmware, remove the old layers.** This is success criterion 1.
- Delete `_VSCODE`/`_FUSION`/`_CHROME`/`_KICAD` and their ledmaps, dpadmaps and encoder maps, plus the `_APPSENSE` handling.
- The layers renumber, so `AUTO_MOUSE_DEFAULT_LAYER` becomes 2.
- The keyboard lists its custom keycodes by name over raw HID (see Formats: Keycodes), so the host can use them without a stale table.

Built 2026-12-08 as 3.0.0; its checks all passed the same day, including a custom keycode (`UI_MODE`) used by name from a profile. As built:
- `_APP` is layer 1; `_MOUSE` is 2 and the rest follow. The app ID packets (`0x01`) are no longer handled, so the firmware needs the phase 2 host.
- The config screen's `APPSENSE on …` line shows the profile's label (or `-`).
- `CUSTOM_KEYCODE_LIST` in `keymap.h` replaces the enum's body; `app_profile.c` answers `KEYCODE` requests from it. The host asks on every connect (before its first push), and reloads the profiles when the list changed.
- `KC_MULTILNE` and `KC_KICAD_INSPECT` went with the layers that used them; the VS Code and KiCad profiles spell them out.

Check: everything from phase 2 behaves the same, and the automouse still works.

**Phase 4: editor in the menu-bar app.**
- `./build.sh` exports the layout and custom keycode names.
- The host reloads `profiles.json` when it changes.
- The editor:
  - "Target app to customize": crosshair, App? / Tab?
  - menu-bar discovery through Accessibility
  - slot list (left dpad, encoders) with dropdowns and record
  - shortcuts URL
  - OK writes the file and brings the app back to the front

Built 2026-12-08 in qmk-hid-host's menu-bar app, and checked the same day. As built:
- "Customize an App…" in the menu (crosshair icon) starts the picker: a dimmed overlay with a crosshair and `App?` on every screen; the window clicked gives the app through the window list. Esc cancels. For Chrome it then shows `Tab?` and lets the click through, and reads the active tab's site over AppleScript.
- The editor lists the left dpad's five directions and the six encoders (both directions), each with a menu: keep the base function, the app's menu-bar shortcuts (Accessibility; looked up in the background), the keyboard's custom keycodes, or one recorded from the keyboard. Keys also get an LED colour. Plus profile name, display label, layer colour, the shortcuts page (saved as `shortcutsUrl`, opened beside the editor, not parsed), and for a site, "only this site" or "all of Chrome".
- Save keeps everything else in the file, including fields the editor doesn't know; it rewrites the file sorted and pretty-printed, with a `.bak`. Then it brings the app back, and the host reloads and pushes on that switch.
- Later (2026-12-11, host only): any QMK keycode. `tools/gen-keycodes.py` also reads `quantum_keycodes.h`, `modifiers.h` and `docs/keycodes.md`, so the host takes every keycode name and keycode function (`MO(3)`, `LT(2, KC_SPC)`, `MT(MOD_LCTL, KC_A)`, …) and the editor offers them in a "QMK keycodes" submenu plus a typed field. Layer arguments are numbers, which move if the keymap's layer enum does.
- Later (2026-12-11, host, plus firmware 5.6.0 for the palette): the editor shows the slots as a **board**, a pixel-art drawing of the left dpad, the six encoders and the pedals, or as the list above, switched and remembered. Clicking a board control opens a popover with that slot's own Does / LED / Record controls, borrowed from the list, so both run the same code. The window can take an 8-bit look (Look in the menu), optionally in the keyboard's sparkle palette, which the keyboard sends as `_PALETTE`. Design and next steps in `improvements.md` (menu-bar app look).
- No `./build.sh` export: the editor's slot list is fixed (as the host's is), and custom keycodes come from the keyboard, which the host saves as `keyboard-keycodes.json` for the editor.
- The app is ad-hoc signed, so Accessibility probably has to be granted again after each reinstall (host issue 21).
- After the first check (2026-12-08), the editor became the right pane of an **App Profiles** window ("App Profiles…" in the menu; "Customize an App…" opens it on the picked app):
  - the list has Apps then Sites; within each, running apps first and the rest dimmed and marked "not running" at the bottom; the profile the keyboard is using now has an accent stripe and an IN USE pill
  - search, `+` (crosshair), `−` (delete), right-click Duplicate and Show in Finder, Edit as JSON…
  - Save, Discard Changes, and Revert to Previous, which puts back the version saved before the current one (up to 20 kept per profile in `profiles-history.json`)
  - no dialogs while working (second round, after the user found the pop-ups slow on a 4k screen): unsaved edits stay with their profile while you look at others, marked with a dot; delete, revert and discard happen at once and can be undone (⌘Z or the Undo button in the message bar under the editor); messages go in that bar. Only quitting with unsaved edits asks (Save All / Discard / Cancel)
  - shortcuts: ⌘N new, ⌘S save, ⌘. discard, ⌘⌥R revert, ⌘D duplicate, ⌘⌫ delete (from the list), ⌘Z undo, ⌘F search, ↓ from search into the list
  - an app's menu shortcuts are cached (`shortcuts-cache.json`) so an app that isn't running can still be edited, with a Launch button to refresh them
  - "Change…" re-points a profile at another app or site with the crosshair

**Phase 5: two new apps from scratch.** This is success criterion 2. Pick:
- **one native app**, to test menu discovery: e.g. iTerm2, which the keymap already has space and pane shortcuts for
- **one site in Chrome**, to test the Tab? path: e.g. Google Docs (`GDOCZMIN`/`GDOCZMOU` exist) or Meet (`MEET_*` exist)

Neither needs a flash, and each should work as soon as you press OK.

Firmware is flashed in phases 1 and 3 only. Phases 2, 4 and 5 are all host-side.

## Formats (phase 0)

Agreed 2026-12-08. The firmware, the host and the editor all build to this section; where it disagrees with the sketches earlier in this doc, this section wins.

### Positions and slot IDs

A slot ID is one byte, worked out from the matrix so the firmware can index its table directly, with no lookup:

| Slot IDs | What | How |
|---|---|---|
| `0x00`–`0x83` | key positions | `row × 6 + col` (matrix is 22 × 6; unused positions are ignored) |
| `0x90`–`0x9B` | encoder directions | `0x90 + encoder × 2 + direction`, direction 0 = counter-clockwise, 1 = clockwise, the same order as `ENCODER_CCW_CW` |
| `0xA0`–`0xDF` | reserved | foundation slots (zoom, pan, back, …), later |
| `0xE0`–`0xEF` | foot pedals | `0xE0 + row × 4 + col` on the pedals (`arcpedals_mk2`); this firmware ignores them (2026-12-11) |
| `0xF0`–`0xF5` | encoder leds | `0xF0 + encoder`: the encoder's own colour, its leds while it isn't turning (firmware 5.9.0). The keycode means nothing; the host sends `KC_TRNS`. The turn colours ride on the direction slots' leds |
| `0xF6`–`0xF9` | wing panel | `0xF6 + half × 2 + part`: the left half's logo (`L_PANEL_LOGO`), its surround (`L_PANEL_SURROUND`), then the right's (`R_PANEL_*`); only a colour, the keycode means nothing and the host sends `KC_TRNS` (firmware 5.29.0) |
| `0xFA`–`0xFB` | led animations | the profile's animation table and its own animation (5.32.0, below) |
| `0xFC` | trackball | the profile's trackball settings (5.37.0, below) |
| `0xFD` | haptics | the profile's own haptics (5.39.0, below) |
| `0xFE` | reserved | |
| `0xFF` | none | padding |

The firmware takes any key position, so later phases can widen what the editor offers without a flash. The first iteration's editor offers only the left dpad and the encoders.

**The foot pedals** (added 2026-12-11, pedal firmware 1.1.0) read the same push. The host sends every packet to every device, so the pedals keep the entries in their range and the colour, and the mk22 counts theirs as ignored in its ack. The pedals never send an `ACK` or answer `KEYCODE`, so every reply the host sees is this keyboard's, and a push the mk22 missed is still resent. Pedal slots take plain QMK keycodes only, since the custom keycodes the mk22 lists have other numbers on the pedals. Names: `PEDAL_L_LEFT`, `PEDAL_L_TOE`, `PEDAL_L_BALL`, `PEDAL_L_RIGHT` (`0xE0`–`0xE3`) and the same with `PEDAL_R_` (`0xE4`–`0xE7`). How the pedals use them: `../arcpedals_mk2/readme.md`, "App profiles".

Profiles use names, not IDs. The first iteration's names (matrix and encoder numbers from `keyboard.json` and `encoders.c`):

| Name | Slot | Matrix / encoder | Base function |
|---|---|---|---|
| `L_DPAD_UP` | 61 | [10, 1] | `WHISP_REC` |
| `L_DPAD_RIGHT` | 63 | [10, 3] | Esc |
| `L_DPAD_DOWN` | 62 | [10, 2] | oneshot shift |
| `L_DPAD_LEFT` | 60 | [10, 0] | `KC_FINDER` |
| `L_DPAD_PRESS` | 64 | [10, 4] | nothing |
| `R_DPAD_UP` / `RIGHT` / `DOWN` / `LEFT` / `PRESS` | 127 / 129 / 128 / 126 / 130 | [21, 1/3/2/0/4] | arrows, nothing |
| `L_TOP_LOWER` | `0x90` / `0x91` | encoder 0 | `SFT_ALT_TAB` / `ALT_TAB` |
| `L_TOP_UPPER` | `0x92` / `0x93` | encoder 1 | media prev / next |
| `L_RING` | `0x94` / `0x95` | encoder 2 | volume |
| `R_TOP_LOWER` | `0x96` / `0x97` | encoder 3 | Chrome tab right / left |
| `R_TOP_UPPER` | `0x98` / `0x99` | encoder 4 | page down / up |
| `R_RING` | `0x9A` / `0x9B` | encoder 5 | `ALT_TAB` / `SFT_ALT_TAB` |

Every other key (qmk-hid-host 2026-12-12, step 4d of `menu-bar-app-redesign.md`; no firmware change) is named by its place in the keymap's `LAYOUT`, in reading order: `L_R1_C1`..`L_R4_C6` and `R_R1_C1`..`R_R4_C6` (rows top to bottom, columns left to right across the board, so the right half's `C1` is its inner column, Y on QWERTY), `L_THUMB_1`..`5` and `R_THUMB_1`..`5` (1 is Backspace / Space, then round the trackball), `L_PADDLE_1`..`3` and `R_PADDLE_1`..`3` (`LAYOUT`'s order). Each is its matrix position's slot (`key_slot` in the host's `src/profiles/mod.rs`, tested against `keyboard.json`). A key's `led` is shown on the keys and thumbs from firmware 5.10.0 (on the dpads since 2.8.0), sent like a dpad's, with `KC_TRNS` when the key has no keycode; the paddles and the dpads' presses have no led, so the editor offers no colour there. Older firmware ignores a key's led and keeps the key's own colour.

The host carries this table until phase 4's export replaces it.

### Colours

On the wire a colour is hue and saturation, one byte each, as in the ledmaps. Brightness comes from the board's existing brightness settings. `255, 255` means "no override", the same as `___t___`. In the file, colours are QMK's names (`PURPLE`, `ORANGE`, …, from `quantum/color.h`) or `[h, s]` (what the menu-bar app's Custom… colour writes, from a hue and saturation wheel or a hex code; it never writes hue 255, so never `255, 255`).

### Keycodes

On the wire a keycode is QMK's 16-bit value, big-endian. In the file it's QMK's name, with the modifier wrappers (`LGUI(LSFT(KC_P))`), and the host converts it using QMK's keycode tables (`data/constants/keycodes/`).

The keymap's custom keycodes (`ALT_TAB`, `KC_FINDER`, …) are numbered from `SAFE_RANGE` in enum order, so their numbers move whenever the enum changes. None of the four current app layers use one, so phases 1–3 don't need them. From phase 3 (firmware 3.0.0) the keyboard lists its custom keycodes by name over raw HID (`KEYCODE`, below), and the host asks on every connect, so its table always matches the firmware actually on the board, even after a revert or restore. With older firmware, a profile using a custom keycode is rejected by the host with a warning.

### The profile file

`profiles.json`, next to the host's config file (`~/Documents/qmk-hid-host/profiles.json` for the installed host; `dist/profiles.json` in the host repo is the default for new installs). Plain JSON: the comments below are for this doc only. The first iteration's subset:

```jsonc
{
  "version": 1,
  "profiles": {
    "VS Code": {
      "match":  [{ "bundleId": "com.microsoft.VSCode" }],
      "label":  "VSCODE",                  // display layer cell; up to 7 characters fit
      "colour": "PURPLE",                  // layer fin and WLED
      "slots": {
        "L_DPAD_LEFT": { "keycode": "LGUI(LALT(KC_LSFT))", "led": "PURPLE" }
      }
    },
    "Fusion": {
      "match":  [{ "bundleId": "com.autodesk.fusion360" }, { "domain": "cad.onshape.com" }],
      "label":  "FUSION",
      "colour": "ORANGE",
      "slots": {
        "L_DPAD_LEFT": { "led": "ORANGE" } // colour only: the key keeps its base function
      }
    },
    "Some app": {
      "match":  [{ "bundleId": "…" }],
      "slots": {
        "R_TOP_UPPER": { "ccw": "LGUI(KC_LBRC)", "cw": "LGUI(KC_RBRC)" },  // encoders take ccw and/or cw
        "L_RING": { "led": "GREEN", "ccwLed": "WHITE", "cwLed": "RED" }     // and colours: its own, and one per turn
      }
    }
  }
  // reserved for later, ignored by the first iteration: "defaults", and per profile "actions"
}
```

- **`match`:** a list. Each item is one of `bundleId`, `name` (the app's display name, for apps without a stable bundle ID) or `domain` (the active Chrome tab's host, exact match). A `domain` match beats an app match, so Onshape gets Fusion's profile inside Chrome.
- **`label`** and **`colour`** are optional. Without a label, the layer cell shows the profile's name, cut to fit.
- **`slots`:** a missing `keycode` means "keep the base function", which is how an LED-only override (Fusion today) is written. A missing `led` means no LED change.
- **Encoder colours** (firmware 5.9.0): an encoder's `led` is its own colour, which its leds show while it isn't turning (slot `0xF0 + encoder`). `ccwLed` and `cwLed` are the colours of its top or bottom leds for a moment after a step that way (`encoder_leds.c`; readme "RGB"), sent as the direction slot's led, with `KC_TRNS` when that direction has no keycode. They're named by direction, like the keycodes, since which way is up depends on how each half's encoder is mounted (the keyboard's `config.h`); the firmware lights the side the turn heads towards. Unset ones keep the keymap `config.h`'s colours. Like the dpad's, they apply while the profile is on. The editor sets them in an encoder's popover on the board. A ring's slot can also have a `label` (`"R_RING": { "label": "volume" }`), the menu-bar app's name for it on its board; the host doesn't send it, and a slot with only a label sends nothing (qmk-hid-host 2026-12-12). Older firmware ignores them (the encoder led slots count as ignored in the ack).
- Bundle IDs checked on this Mac 2026-12-08: VS Code `com.microsoft.VSCode`, Chrome `com.google.Chrome`, KiCad `org.kicad.kicad`, Fusion `com.autodesk.fusion360`.
- An unknown name, keycode or colour skips that slot with a warning in the host log. The rest of the profile still loads.

### Raw HID packets

Every packet keeps the existing 32-byte framing: `[0..1]` source ID (big-endian; the host's is `0xBACE`), `[2]` type, `[3]` subtype, `[4..31]` payload. Profiles use a new type, **`0x0A` (`_PROFILE`)**. Multi-byte numbers are big-endian.

**`BEGIN`** (host → keyboard, subtype `0x01`): starts a new profile and discards any half-received one.

| Bytes | Field |
|---|---|
| 4–5 | generation: the host adds one on every push |
| 6 | protocol version, `1` |
| 7 | entry count, 0–255 |
| 8–9 | profile colour h, s (`255, 255` = none) |
| 10 | flags, 0 (reserved, e.g. bypass) |
| 11 | reserved, 0 |
| 12–19 | label, 8 bytes ASCII, NUL-padded |

**`ENTRIES`** (host → keyboard, subtype `0x02`), as many as needed:

| Bytes | Field |
|---|---|
| 4–5 | generation |
| 6 | index of the first entry in this packet |
| 7 | entries in this packet, 1–3 |
| 8–15, 16–23, 24–31 | up to 3 entries |

**Entry, 8 bytes:**

| Byte | Field |
|---|---|
| 0 | slot ID |
| 1 | type: `1` = keycode (the only one in the first iteration); other values are reserved for scroll, drag and host action |
| 2–3 | keycode (`KC_TRNS` for LED only) |
| 4–5 | reserved for other types, 0 |
| 6–7 | LED h, s (`255, 255` = none); on an encoder direction, that turn's colour (firmware 5.9.0) |

**`COMMIT`** (host → keyboard, subtype `0x03`): `[4..5]` generation, `[6]` entry count again. If every entry from 0 to count − 1 has arrived for this generation, the keyboard stages the profile and swaps it in **once every key is up**.

**`ACK`** (keyboard → host, subtype `0x04`), sent in reply to every `COMMIT`:

| Bytes | Field |
|---|---|
| 4–5 | generation |
| 6 | status: `0` applied, `1` staged (waiting for keys up), `2` incomplete (resend), `3` unsupported protocol version |
| 7 | the keyboard's protocol version |
| 8 | entries ignored (unknown slot or type) |

**`KEYCODE`** (subtype `0x06`, added in phase 3): the host asks for the keyboard's custom keycodes one at a time. They are the keymap's (`CUSTOM_KEYCODE_LIST`, from `SAFE_RANGE`) and then the keyboard's own (`DRG_TOG`).

| Bytes | Request (host → keyboard) | Reply (keyboard → host) |
|---|---|---|
| 4–5 | request ID (the host's generation counter) | the same |
| 6 | index, from 0 | the same |
| 7 | | how many custom keycodes there are |
| 8–9 | | the keycode (0 past the end) |
| 10–31 | | its name, ASCII, NUL-padded (empty past the end) |

The host asks for index 0, 1, … until it reaches the count. A keyboard that doesn't answer index 0 within 250 ms is taken to have none.

Subtype `0x05` (bypass) is reserved.

**Led animations** (firmware 5.32.0, `led-animations.md` R3): three more entry types. A profile has its own table of up
to 8 animations, resolved by the host from the board's presets (`layers.json`'s `animations`):

| Type | Slot | Bytes 2-7 |
|---|---|---|
| 2 animation | `0xFA` | the table entry (0-7), effect, depth, flags (1 stagger, 2 colour, 4 colour2), period (ms, big-endian) |
| 3 animation colours | `0xFA` | the table entry, colour h, s, colour2 h, s, 0 |
| 4 animate | a key or dpad slot, an encoder's led slot `0xF0 + encoder` (5.33.0), or `0xFB` for the profile's own | the table entry, then on `0xFB` its targets (1 the leds that fall through it, 2 the fin, 4 WLED), else 0; then 0s |
| 5 encoder turn (5.33.0) | an encoder's led slot `0xF0 + encoder` | its style (1 sides, 2 meter), then 0s |
| 6 trackball (5.37.0) | `0xFC` | the part (0 the right ball, 1 the left, 2 the automouse), the field, its value (big-endian), 0, 0: `layers.bin`'s kind 13 (`layers-overlay.md`), only the fields the profile sets |
| 7 haptic (5.39.0) | a key slot, an encoder direction slot (`0x90 + encoder × 2 + direction`), or `0xFD` | on a key: its effect, its when (0 press, 1 both, 2 release); on an encoder direction: that turn's effect; on `0xFD`: the field (0 ring, 1 upper, 2 lower, 3 keys, 4 when) and its value, as a layer's (`trackball-and-haptics.md` T3); `0xFF` for one left to the layers below; then 0s. Only what the profile sets |

In the file a slot's `anim` and the profile's `animation` are cells as `layers.json`'s (a preset's name, or `{"preset",
...tuning}`, the profile's with `targets`). A slot's animation runs on its led whatever colour it shows (the profile's,
or a lower layer's when it sets none, unless that layer animates it itself). An encoder slot's `anim` animates its
still colour and its `turn` (`sides` or `meter`) is how a turn shows (5.33.0, R4). Older firmware counts the entries
as ignored. A slot's `haptic` is a cell as `layers.json`'s `haptics` (an effect, `OFF`, or `{"effect"?, "when"?}`; an
encoder's turn only an effect) and the profile's `haptic` is a layer's (`{keys, ring, upper, lower, when}`); the
keyboard reads them at `_APP`'s place in its haptics walk (5.39.0).

**Rules:**
- **Empty profile:** count 0 and no label. `_APP` turns off, and the board behaves exactly like the base layer. That's what the host sends for an app with no profile.
- **Resend:** the host treats status 0 or 1 as delivered. With no ack within 250 ms, or status 2, it sends the whole profile again with a new generation, up to 3 times, then logs and waits for the next app switch. It also resends on connect, since a keyboard that reset has lost its profile.
- **Host gone:** the profile stays until the next push, as the app layer does today.
- **Size:** BEGIN + COMMIT + one packet per 3 entries. Today's four profiles are 3 packets each. A full first-iteration profile (5 dpad directions + 12 encoder directions) is 8 packets.

### Host changes this needs (found 2026-12-08)

The host's current packet path can't carry a multi-packet push. All of these are phase 2 work in qmk-hid-host, with no firmware change:
- **One-slot channel:** `host_to_device_sender` is a `broadcast::channel` with capacity 1 (`main.rs`). A second packet sent before the writer picks up the first overwrites it, so a burst loses packets. The heartbeat, clock and relay all share that channel too. The profile needs a queue that keeps every packet, in order.
- **Write rate:** the writer sleeps 10 ms before each packet, so at most 100 packets/s. An 8-packet profile takes about 80 ms (estimated), which is fine for an app switch. Draining the queue each loop would cut that.
- **Relay:** every packet from the keyboard is relayed back to all devices. ACKs should be handled by the host and not relayed.
- **Read dispatch:** the reader dispatches on `data[2]` (5, 7, 8); add `0x0A` for ACKs.

### Today's four layers as profiles

What phase 2 writes by hand, from `keymap.c`, `encoders.c` and `keymap.h`. None of the four uses an encoder or a custom keycode.

| Profile | Match | Label | Colour | `L_DPAD_LEFT` |
|---|---|---|---|---|
| VS Code | `com.microsoft.VSCode` | `VSCODE` | `PURPLE` | `LGUI(LALT(KC_LSFT))` (`KC_MULTILNE`), LED `PURPLE` |
| Fusion | `com.autodesk.fusion360`, `cad.onshape.com` | `FUSION` | `ORANGE` | LED `ORANGE` only |
| Chrome | `com.google.Chrome` | `CHROME` | `CYAN` | `LGUI(KC_TILD)`, LED `CYAN` |
| KiCad | `org.kicad.kicad` | `KICAD` | `PINK` | `LGUI(LSFT(KC_M))` (`KC_KICAD_INSPECT`), LED `PINK` |

Each app layer's `LEDMAP` also colours the left thumb Esc key (`L_03` on the thumb row) in the app's colour. That tint is dropped (2026-12-08): the profiles don't carry it, and phase 3 removes it with the layers.

## Open questions

- Bypass key placement (left dpad press?), and is hold-to-bypass wanted as well as tap?
- ~~Should the profile clear when the host's heartbeat is lost?~~ It stays until the next push, as the app layer does today (2026-12-08).
- Automatic text-field bypass: wanted? (Accessibility permission is now accepted for the menu-bar app; the host would need it too.)
- **Phase 5's two apps:** deferred until phase 4 is done (2026-12-08).
- Host actions (scripts, snippets) in the first version, or later?
- What the display shows for an app with no profile: the base layer name, or the app's name?
- **Default for drag-scroll:** with per-app overrides, a clash in one app can be fixed in that app. But what should the default be: drag-scroll vertical = zoom, with the left ball as the scroller? And where does pan go: a held key plus the right ball, or a drag-scroll mode of its own?
- **Which controls are slots:** everything that might ever be app-dependent (see "What still needs a flash"). A first list: the left dpad, all encoders, both ball gestures, back/forward, tabs, mute/video. Anything else?
- **Which actions first:** zoom, pan, back/forward, previous/next tab, mute/video?
- Any position that should never be overridable (`QK_BOOT`, `EE_CLR` and the `UI_*` keys are on `_MGMT`, above `_APP`, so they're already safe)?

## How we got here (2026-12-07 to 2026-12-08)

Options considered for getting past 32 layers:

1. **Host pushes the profile** (this design). Live edits, no flashing.
2. **Profiles generated into a firmware table, host sends an ID.** Simpler and works without the host, but every change means flashing both halves. Ruled out (`wont-do.md`).
3. **Both** (table as the base, host overrides on top). Dropped with 2.
4. **Host does the remapping** for some keys (neutral keycodes, or forwarded positions). Kept as the "host actions" extension above.
5. **Whole keymap on the host**: the keyboard only sends key positions. Ruled out (`wont-do.md`). The host would have to reimplement QMK's tap-hold, oneshots, layers and key repeat, inject keystrokes with Accessibility permission or a virtual keyboard driver, and the keyboard would need a fallback for whenever the host isn't running.

Also ruled out without trying:
- **VIA/dynamic keymap writes:** these write to emulated EEPROM in flash on every app switch, wearing it, and VIA takes over raw HID.
- **Key overrides or combos from RAM:** they only cover "modifier + key".
