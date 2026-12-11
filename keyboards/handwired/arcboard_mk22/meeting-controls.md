# Meeting controls

**Status:** in progress (2026-12-10). Phase 1 (firmware 5.4.0) and phase 2 (host) are built; neither has been checked on the board or with a real call yet. Spans this firmware and `~/git/qmk-hid-host`.

## What it does

Two keys, one for mute and one for the camera, that work the same in Zoom, Microsoft Teams, Slack huddles and Google Meet, whichever app is focused. Each key's LED shows the live meeting's state:

| LED | mic key | camera key |
|---|---|---|
| red | muted | camera off |
| green | mic live | camera on |
| dim white (`MEETING_IDLE_*`) | no meeting, or the host isn't answering | same |

In a meeting the red and green breathe gently (30% dimmer and back every 2 s, `MEETING_PULSE_*`, firmware 5.7.0); idle white is steady. The WLED bezel sides don't breathe.

The WLED strip around the monitor shows the same: the bezel's left side for the mic, its right side for the camera, in the same three colours (see "WLED" below).

The keys are `MTG_MIC` and `MTG_CAM`, on `_QWERTY`'s right top row, next to `KC_MACSHOT`. The LEDs follow the keycodes, not the positions, so moving the keys in the keymap moves their LEDs too.

Webex and other platforms are out of scope. Zoom and Teams are desktop apps (Teams only on the user's other Mac; Zoom on both); Slack is the desktop app; Meet runs in Chrome.

## How it works

```
key press ──_MEETING 0x01/0x02──▶ qmk-hid-host ──"mic"/"cam"──▶ qmk-meeting (Swift helper)
                                                                     │ finds the live meeting, presses its button
LED ◀── ui sync (slave) ◀── firmware ◀──_MEETING 0x00 state── host ◀─┘ reads mic/camera state, every second
                                                                 │
                                         WLED bezel sides ◀─HTTP─┘ same moment, its own thread
```

- **Firmware** (`meeting.c`): sends a toggle packet when a key is pressed (on the master, the only half that sees key presses), keeps the host's last reported state, and colours the keys' LEDs. The state goes to the slave in the ui sync, because either half can be the master and the keys are on the right half. With no state packet for `MEETING_STATE_TIMEOUT_MS`, the state is forgotten, so a dead host doesn't leave a stale green.
- **qmk-hid-host** (`src/providers/meeting.rs`): starts the helper, sends it the keyboard's toggles, and passes the helper's state on to the keyboard, on a change and again every `RESEND_MS`.
- **qmk-meeting** (`macos/meeting/`): a small Swift program the menu-bar app's bundle ships beside the tray app. It does the Accessibility and Apple Events work, which is much easier in Swift, and because the tray app launches the host, which launches the helper, macOS counts the tray app as responsible: the helper gets the Accessibility and Chrome Automation permissions the tray app already holds.

## WLED

The host posts the state to WLED itself, from `providers/meeting.rs`, the moment the helper reports it: the strip doesn't wait for the keyboard, and the call doesn't queue behind the keyboard's own WLED calls (layer, mouse, drag-scroll), which go through a separate thread. Since the helper reports a toggle's expected state on the press, the strip changes on the press too, as the leds do. Lag is the one HTTP post to WLED over Wi-Fi (estimated tens of ms, not measured), with `"tt": 0` so WLED doesn't fade.

A meeting starting or ending is the exception, as it's not something you're waiting on: on the start the sides fade from the idle white into the meeting's colours with white sparkles (WLED's Solid Glitter), hold the twinkle about a second, then settle to solid; on the end they twinkle in the meeting's colours, then fade out to the idle white. About 2-3 s each, timed by `MEETING_*_MS` in `providers/meeting.rs`. A toggle during either drops the rest of it and shows at once.

Each side lights only its middle 90% (`MEETING_FILL` in wled-pipeline), so a dark gap separates it from the top and bottom.

| Segment | Shows | Colour |
|---|---|---|
| bezel-left (4) | mic | red muted, green live, dim white no meeting |
| bezel-right (0) | camera | red off, green on, dim white no meeting |

- Colours and brightness are constants in the host's `keyboard.rs` (`WLED_MEETING_*`), matching the firmware's `MEETING_*_COLOUR`; idle is a quarter of red and green's brightness, as on the keys. Changing a firmware colour means changing the host's too.
- Only the latest state is posted: a burst of changes costs one call.
- The keyboard's sleep sparkle covers these segments too, as it covers the keys' leds. A change while asleep is held and posted after the wake.
- The host posts idle when its providers start and again when they stop (keyboard unplugged), so a stale colour doesn't stay up. With the host gone, the strip keeps its last colour (the keys go to idle after `MEETING_STATE_TIMEOUT_MS`).
- wled-pipeline's presets leave these segments' `on`, `bri`, `col` and `fx` alone, and its boot preset starts them idle. A WLED reboot mid-call shows idle until the state next changes (host #26).

## Per app

How each app's meeting is found, read and toggled **without focusing it**. The control names are from memory and from what the apps showed in the past; none was checked against a live call yet. That's what phase 3 is for: `qmk-meeting dump <app>` prints every button and menu item the helper can see, so the matchers can be fixed from a real call.

| App | Found by | Read and toggle | If that fails |
|---|---|---|---|
| **Zoom** (`us.zoom.xos`) | its menu bar has a "Mute Audio" / "Unmute Audio" item (only in a meeting) | the menu items' titles (Mute = live, Unmute = muted; Stop Video = on, Start Video = off), toggled with `AXPress` on the item | focus Zoom, send ⌘⇧A / ⌘⇧V, refocus the previous app |
| **Teams** (`com.microsoft.teams2`) | a window with a button whose description starts "Mute" / "Unmute" and mentions mic | the button's description, toggled with `AXPress` | focus the call window, ⌘⇧M / ⌘⇧O, refocus |
| **Slack** (`com.tinyspeck.slackmacgap`) | same, in Slack's huddle bar or huddle window. Slack is Electron, so the helper sets `AXManualAccessibility` on it first, or its web content stays hidden | the button's description, toggled with `AXPress` | focus Slack, ⌘⇧Space for mute; camera has no fallback |
| **Meet** (Chrome) | a tab on `meet.google.com/xxx-xxxx-xxx`, in any window | JavaScript in that tab through Chrome's Apple Events: the mic and camera buttons carry `data-is-muted`; toggled with a click | none: Chrome's ⌘D / ⌘E need the tab focused, so it reports the error instead |

Meet needs Chrome's **View > Developer > Allow JavaScript from Apple Events** turned on (once per Mac). Without it, Meet shows as not found, and the helper logs why.

**More than one meeting:** the most recently found one wins, unless the focused app has one, which then wins. In practice there's one.

**Polling:** every `POLL_MS` (1 s) the helper looks only at apps that are running. A found control is cached, so steady state is one attribute read per app; a full tree search runs only when there's no cached control, at most every `SEARCH_MS` (3 s) per app. After a toggle it reads again within 150 ms, so the LED catches up quickly.

## Formats

### Raw HID `_MEETING` (`0x0E`)

Packet layout as always: `[2-byte source id][type][type id][payload]`.

| Direction | type id | payload | meaning |
|---|---|---|---|
| keyboard → host | `0x01` | none | toggle the mic |
| keyboard → host | `0x02` | none | toggle the camera |
| host → keyboard | `0x00` | `[mic][cam][app]` | the live meeting's state, sent on a change and every `RESEND_MS` (2 s) while there's a meeting; sent once with zeros when it ends |

`mic` and `cam`: 0 = unknown or no meeting, 1 = muted / camera off, 2 = live / camera on. `app`: 0 none, 1 Zoom, 2 Teams, 3 Slack, 4 Meet (for logs and a future display hint). The host's source id is `C1 0E`. The relay doesn't forward `_MEETING` to other devices.

### Host ↔ helper

Lines over the helper's stdin and stdout:

- host → helper: `mic` or `cam`
- helper → host: `state <app> <mic> <cam>` with the numbers above (e.g. `state 1 2 1`: Zoom, mic live, camera off), on a change and after each toggle; `log <text>` for the host's log. On a toggle the helper sends the expected state at once and holds it until the app shows it too, for at most 2 s (`holdPredicted`), so the LED changes on the press although Zoom's menu and Slack's buttons can take over a second to update; if the app still shows the old state after that (the press didn't take), its own state wins. Each key has its own hold. With several presses of one key in flight, only the 2 s from the last press ends its hold, since the app's stale reading can match the latest prediction (two presses return to the start) and would otherwise let its update for an earlier press flicker through (host #27)

## Phases

1. **Firmware** (5.4.0, both halves): keycodes, the packets, state timeout, LEDs, slave sync. Testable alone with a fake state packet (`claude-tools/` has none yet; the host's phase 2 is the real test).
2. **Host:** the provider, the helper with all four apps, install. Meet and Slack can be checked on this Mac; Zoom and Teams only on the other.
3. **Tune on real calls:** run qmk-hid-host's `./meeting-doctor.sh zoom|teams|slack|meet` in each app's call (it runs the helper's dump with the app's permissions, which a dump from Terminal doesn't have), fix the matchers, then check each app's toggle and LEDs, unfocused. Meet and Zoom done.
4. **WLED** (2026-12-11, qmk-hid-host and wled-pipeline): the bezel sides mirror the keys. Not yet checked on the strip.

## Open questions

- Whether `AXPress` on a background app's menu item (Zoom) and web button (Teams, Slack) works without bringing it forward. If not, the focus-switch fallback flashes the app for ~200 ms.
- ~~Ad-hoc signing makes macOS forget the Accessibility grant on every install.~~ Confirmed (TCC checked the old build's cdhash, `-67050`, while Settings showed the switch on; switching it off and on didn't help, only removing the entry did). Fixed in qmk-hid-host 50df9b9: it signs with an Apple Development certificate (imported from a `.p12` on other Macs), and a build with a different cdhash kept the grant.
