# Menu-bar app redesign

**Status:** in progress. Step 1 (shared theme base) and iteration 1 of the board view are done and committed (2026-12-11). Iteration 2 (below) is built, not yet checked by the user. Palette sync is built but not yet tried on the keyboard. Spans `~/git/qmk-hid-host` (the menu-bar app in `macos/`, and the host for the palette file) and this firmware (the `_PALETTE` packet).

## Goal

The menu-bar app's windows (App Profiles, Logs, Configuration, Backup History, the sync conflict alerts) looked disjointed and "OEM". The user wants:

- one coherent look across every window, with light and dark versions of an 8-bit theme
- an option to take the colours from the keyboard's own palette (the sparkle palette, `UI_PALETTE`)
- larger app icons, and add / search / remove centred at the top of App Profiles
- **where it's heading:** the App Profiles editor as a simplified 8-bit drawing of the physical devices (keyboard and pedals). Clicking a button, encoder or pedal opens a dialog where you set what it does.

All of this without breaking what already works: every shortcut, undo, recording, the keycode menus.

## How we got here

On 2026-12-11 the user was offered four directions, mocked up in light and dark at https://claude.ai/artifact/UJtvgqRsQtPZ3Gt5VDfNdC (private to the user):

1. **Pixel accents:** native controls, with pixel headings, borders and icons.
2. **Full NES-era skin:** every surface custom-drawn.
3. **Match the keyboard:** VT323 (the font on the keyboard's display), Game Boy greens in light, amber phosphor in dark, and the layer colours as the only full colours.
4. **Board view:** option 3's look, with the controls drawn as the devices.

The user picked **option 4** as the direction. The plan was to build the shared base first in the current look, check it, then iterate on the board.

## What's built

### Step 1: shared base (qmk-hid-host `acaf115`, firmware docs `335d686e7f`)

- **`macos/Theme.swift`:** every window's colours, fonts and sizes come from here; no window sets its own.
- **Appearance menu:** System / Light / Dark, kept in the app's defaults.
- **App Profiles toolbar:** a unified toolbar with `+`, search and `−` centred (`centeredItemIdentifiers`, macOS 13+) and Edit as JSON… at the right.
  - It is the same `NSSearchField`, so ↓ and Return into the list still work.
  - ⌘F calls `searchItem.beginSearchInteraction()`, which also expands the field if the toolbar has collapsed it.
- **List:** rows went from 38 to 56 pt, and icons from 24 to 40 pt.

### Iteration 1: board view and 8-bit looks (qmk-hid-host `cd14ce9`, firmware 5.6.0 `af75cf42a4`)

- **Look menu:**
  - **System:** the step 1 look.
  - **8-bit:** Game Boy greens in light, amber phosphor in dark.
  - **8-bit, Keyboard Palette:** the keyboard's three sparkle-palette colours on near-white or near-black. The menu shows the palette's name.
- **Font:** VT323 (SIL OFL) is bundled in `macos/Resources/` with its licence. `install.sh` copies it into the app, and `Theme.start` registers it.
  - Only names, headings, the board and the IN USE pill use it.
  - Text fields, menus, messages and the JSON and log views keep the system fonts.
- **Board view (`macos/BoardView.swift`):**
  - It draws the left dpad (5), the six encoders (one control each for both directions) and both pedals (4 pads each), in two rows.
  - Each control's fill is its LED colour if it has one, the "overridden" colour if the profile sets it, or the panel colour if not. A small mark shows a control that has both an LED colour and an action.
  - Pointing at a control shows what it does. Each control is an accessibility button.
  - A **Board | List** switch above it is remembered (`profileEditorMode`), and Board is the default.
- **The control's dialog:** clicking a control opens an `NSPopover` holding **that slot's own** Does / LED / Record controls, taken out of the list's `NSGridView` and put back when the popover closes (`ProfileForm.openSlot` / `returnBorrowed`). Because the board and the list share one set of controls, every menu, Search or type a keycode… and Record path is the same code. Each row also has a Search… button (2026-12-12), which opens the same search.
- **Palette sync:**
  - Firmware 5.6.0's `_PALETTE` (`0x0F`): `palette_host_task` sends it on a change, when the host's heartbeat starts, and every 10 heartbeats (no timer reads).
  - The host saves it as `keyboard-palette.json` next to the config, only when it changes, and doesn't relay it.
  - The app checks that file every 2 s.

### Iteration 2: layout, Settings, themed popups (qmk-hid-host, 2026-12-11)

The user's picks from the options mocked up at https://claude.ai/artifact/99Fbtsrb5i6CYnFPper7oq (dropdown style C, settings placement P2):

- **Editor layout:** the editor pane's document view is flipped and at least as tall as the scroll view (`FlippedView` in `ProfilesWindow.swift`). The unflipped clip view had sunk a short profile to the bottom. The For: line is a small footer at the bottom of the pane (the stack's bottom gravity), as it's set once and seldom changed.
- **Settings window (`macos/Settings.swift`, Settings… and ⌘,):** Look is System / 8-bit; "Match keyboard colour palette" is its own setting under 8-bit, showing the palette's colours and name; Appearance. It replaced the Look and Appearance submenus. The old third look (`look` = `keyboard` in the defaults) is migrated to 8-bit with matching on. App-wide settings added later go here.
- **Themed popups (`macos/PixelMenu.swift`):** `ThemedPopUpButton` is an `NSPopUpButton` that in 8-bit draws itself (square 2 pt border, hard shadow, colour swatch, pixel arrow) and opens its menu as a `PixelMenu`: borderless panels drawn in the palette, one per submenu level. Its items stay the ordinary `NSMenu`, so every menu builder, the QMK sections' lazy delegates and Type a keycode… are unchanged, and the System look is the native popup.
  - The panels never become key; keys reach them through a local monitor: ↑ ↓, → ← into and out of a submenu, Return / Space, Esc, type-to-select. A ⌘ shortcut closes the menu and goes on to the window. A click elsewhere closes it and is swallowed, as with the system's.
  - While one is open, a board control's transient popover is switched to application-defined (`menuWillOpen` / `menuDidClose` notifications), or a click in the menu would close the popover.
  - A popup whose menu is replaced while open (shortcuts found late) closes its menu.

### Iteration 2, round 2 (2026-12-11, after the user's first look)

- **Pane alignment, the real cause:** the right side is a vertical `NSStackView`, which centres its views; nothing stretched the editor's scroll view, so it sat centred (or right, depending on the profile) in the pane. Each section is now pinned to the pane's edges, and the form and list grids hug, so spare width and height go to the right and the bottom instead of between their rows and columns.
- **Everything in the editor in 8-bit:** `macos/PixelControls.swift` has `ThemedButton` (Record, Open, Change…, Launch, Revert, Discard, Save as the primary, Undo, the toolbar's `+`, `−` and Edit as JSON…, the Type a keycode dialog's), `ThemedSegmentedControl` (Board / List, Settings) and `ThemedBackground` (popover content on the window's colour; the popover's arrow stays the system's). Labels, messages and text fields take the pixel font (`Theme.label`, `Theme.field`).
- **Toolbar:** search, `+`, `−` in that order. macOS 26 puts toolbar items on a glass capsule that can't be turned off: a tinted `.prominent` style and a plain container view around the button both still showed it (2026-12-12, the user saw it; the harness confirmed). So in 8-bit the window has no toolbar: the content runs up under the transparent title bar (`.fullSizeContentView`) and starts with a bar of its own (`pixelBar` in `ProfilesWindow.swift`): the title in the pixel font, a second search field, `+`, `−` and Edit as JSON… as `ThemedButton`s. The System look keeps the native toolbar; switching copies the search text across. The search fields themselves stay native.
- **List swatch:** 24 pt (was 12).
- **Save progress:** a backup row in the section across the bottom of the App Profiles tab, with the messages and Revert / Discard / Save (`BackupBar` in `macos/Sync.swift`; moved there from under the editor 2026-12-12). After a save it follows the host's backup of the file to the keyboard: waiting (the host backs up 1.5 s after a change), then a bar of blocks like the fins from `sync-status.json`'s new `progress` (the whole pass, so `profiles.json` and `profiles-history.json` are one bar), then done; or why not (no answer in 8 s, offline, conflict). Otherwise it shows the last backup. The bar is always there, empty with no save to follow, and has at most 16 blocks, sharing its width evenly (2026-12-12, the user's asks). Its Sync Now button was removed the same day (the user didn't think it added anything); the host still takes `sync-request.json` if one is written.
- **Checked offscreen:** the window was rendered to PNGs in each look with a harness built from `macos/*.swift` (not kept in the repo), as screen capture isn't permitted from the agent.

## Next: one window with tabs (decided 2026-12-12)

Building and flashing from the app, and editing base layers next to apps, need the app's screens side by side, not in separate windows. So the menu-bar app becomes **one window with tabs across the top**. The wider plan it serves is in `improvements.md` (Ideas, Host and WLED: "one editor for every key, led and encoder" and "menu-bar app as one window"). In short:

- **The git repo is the source of truth.** The app edits files in a local repo and saves as it goes. "Commit and push" versions the changes. The keyboard is a cache, and losing it doesn't matter.
- **Base layers** (`_QWERTY`, `_MOUSE`, `_NAV`, ...) stay compiled into the firmware, so they work without the app. The app edits them only on the Mac with the repo ("home base", one for now), generating the keymap, ledmaps and encoder map, then builds and flashes.
- **Apps** (`_APP`) are pushed live. On another Mac the app edits apps only. The keyboard carries those edits home as a pending changeset, which isn't dropped until home base has committed it, and the app shows "unsaved changes, connect to home base" until then.

### The tabs

| Tab | Holds | From |
|---|---|---|
| Keyboard | the board with a layer picker: base layers ("needs flash") and apps ("live") | App Profiles |
| Build & Flash | build, flash, history, revert, keep; home base only | the firmware's `build.sh` |
| Sync | pending changes from other Macs, git status, commit and push, conflicts | the Sync menu lines, conflict alerts, Backup History |
| Host | running or not, uptime, keyboards, WLED; start / stop / restart | `pipeline.sh status`, as a page |
| Logs | as now | Logs window |
| Settings | the app's look, and the host's config (shared and this Mac's) | Settings, Configuration |

The menu-bar menu stays, for status at a glance and as a way into a tab. Conflict alerts become a badge on their tab.

### Order

1. **The window:** one window, tabs across the top, holding today's screens unchanged (App Profiles, Backup History, Logs, Configuration, Settings). Useful alone, low risk, and everything after it lands there.
2. Host and Logs as real tabs.
3. Build & Flash. **Built 2026-12-13 (qmk-hid-host `macos/FlashPage.swift`, `Flash.swift`) and working with the keyboard, both halves, the other one over the split link (the user, 2026-12-13).** Design and status: [`build-and-flash.md`](build-and-flash.md). Things known to need care: `build.sh`'s paths are the user's (a repo-path setting), an app started by launchd doesn't have the shell's `PATH` (Homebrew's `qmk` and ARM compiler), and the keyboard being flashed is the one being typed on (walk through each half and the bootloader; a HID command to enter it is later firmware work).
4. Base layers on the board, then Sync and git.

### Step 1 decisions

**Status:** built and deployed 2026-12-12 (qmk-hid-host `macos/MainWindow.swift`, the `TabPage` protocol; each old window class is now a page). Checked offscreen in each look, and by the user on screen 2026-12-12.

- **Tabs:** in the System look a native toolbar holding only the tab control, centred; in 8-bit a bar of the window's own (the toolbar-glass problem above), as App Profiles already does.
- **App Profiles' search, `+`, `−` and Edit as JSON…** move from the window's toolbar into a bar at the top of their tab, in both looks, since the toolbar now holds the tabs.
- **Unsaved edits** stay in their tab when another is shown or the window is closed, as App Profiles' already do. Only quitting asks. Configuration used to ask on close; now it waits for quit like the rest.
- ⌘1 to ⌘5 switch tabs. Each tab's shortcuts only work while it's showing.
- Edit as JSON… stays a window of its own for now.

### Step 2: the Host tab

**Status:** built and deployed 2026-12-12 (qmk-hid-host `macos/HostPage.swift`). Checked offscreen in each look, and by the user on screen 2026-12-12.

- **What it shows:** `pipeline.sh status` as a page: the host process the app runs (running with its pid and uptime, stopping, stopped, or exited and waiting to start again), the installed and previous builds (install.sh's `.deployed` stamps next to the host), the keyboards this run, the last profile the keyboard acked, WLED's state (awake or asleep, the layer colour as a swatch, the mouse segment), the keyboard backup's lines, and this run's errors and warnings with the last error.
- **Buttons:** Start / Restart Host, Stop Host (also stops the retries after a crash), Show Logs.
- **Where it reads from:** the app's own state and the run's log lines it already keeps, so nothing new from the host. WLED is the exception: the page asks `apiEndpoint` itself (one request at a time, 2 s timeout), every 2 s while the tab is showing.
- **The menu-bar icon** (the user, 2026-12-12): a left click opens the window, the first time on App Profiles with the profile of the app in front (IN USE) selected, after that on the last tab. A right (or control-) click shows a short menu: Open QMK HID Host; Host, a submenu with its state (which opens the Host tab), then Start or Restart and Stop; Resolve Sync Conflict… only while one is waiting; Quit. The old menu's status lines, backup lines and the items for each window are gone: the window has them. Customize an App… went with them; `+` in App Profiles does the same.
- **Tab order** is now App Profiles (Keyboard), Build & Flash, Backup History, Host, Logs, Configuration, Settings (⌘1 to ⌘7), heading for the plan's order as Sync arrives. Logs needed nothing more: step 1 made it a tab.

### Step 4: one board for every layer (started 2026-12-12, before step 3, which it doesn't need)

Base layers are edited at home base and reach the keyboard by building and flashing (`build.sh` by hand until step 3); apps go live as now. In order:

- **4a. Base layers as data. Done 2026-12-12.** The firmware's layers moved from hand-written arrays into `keymaps/christrotter/layers.json` (keys, key leds, dpad leds and encoders per layer, as C keycode expressions and colour names). `gen-layers.py` generates `layers.c`, which `keymap.c` includes, and `build.sh` runs it before each build. `encoders.c` is gone (it only held the encoder map). The generated firmware is byte-identical to the hand-written one (`firmware-compare.sh`), so nothing to flash. The format is in `gen-layers.py`'s docstring.
- **4b. The whole board, read-only. Built 2026-12-12, not yet checked by the user.** App Profiles is the Keyboard tab, with a layer picker at the left of its top bar (APP: the profiles as before; the others: the board, in place of the list and editor). The repo is a Settings row (~/git/qmk_firmware until set). The colour names are followed through the `#define`s in QMK's `color.h`, `arcboard_mk22.h`, `rgb_ledmaps.h` and `keymap.h`. Geometry is a table in qmk-hid-host's `macos/LayerBoardView.swift` (`BoardGeometry`, render pixels), in the app so the board doesn't need the repo (4d). Revised the same day after the user's first look: the APP editor's board is the whole board too (the left dpad and six encoders clickable, as before; the pedals' drawing unchanged), the fins gone, the screens enlarged and drawn as `ui.c` draws them (the layer's name, or the profile's label, in VT323 54 along the top), the thumb keys one size, the rings' labels in a box over the ring. Then, after the user's answers: the right half drawn as master (it always is: the slave's trackball tracks slower), the left half's paddles reversed (its LAYOUT runs outer to inner), each ring labelled "ring encoder" or the name a profile gives it (a `label` on the ring's slot, set in its popover), the Board / List switch removed (board only), and the display label and profile name on one row. Confirmed by the user: the thumb order, the right paddles' order, the top encoders' and paddles' places. Still to check: the dpad's leds (DPADMAP's counter-clockwise from 12 as up, left, down, right). Originally: The app finds the firmware repo (a home-base setting), reads `layers.json`, and draws every key, encoder and dpad with its keycode and led colour, with a layer picker. `_APP` shows the selected app's profile. Needs a drawing of the whole board: `keyboard.json`'s `x` / `y` are placeholders, so the board is drawn from the `LAYOUT` rows (two halves of 6 by 4, the thumb row, the encoders and the dpads), like the keymap reads. The board is drawn true to life: the reference is a top-down Fusion render of the right half, labelled (fins, top encoders, dpad, paddles, thumb key 1, ring encoder), in qmk-hid-host's `docs/board/mk22-right-top-view.png` (not here: `qmk lint` refuses images in a keyboard folder); the left half is its mirror.
- **4c. Editing base layers. Built 2026-12-12 (qmk-hid-host `macos/LayerEditor.swift`), checked offscreen against a copy of the keymap, and working for the user 2026-12-12.** **Changed 2026-12-12 (firmware 5.11.0): Save Layers now writes the layers overlay (`layers-overlay.json`), which the host puts on the keyboard without flashing; `layers.json` stays the factory defaults, the board marks changed keys with a dot, the popover has Use Factory and the bar Reset Layer, and the "changed since the last build" message is gone. Writing to `layers.json` from the app is dropped until Build & Flash can do it with a flash in between. Design: [`layers-overlay.md`](layers-overlay.md).** As first built: The user's picks: Save writes the files only; the app doesn't bump `VERSION` or `release.md`; leds take the firmware's colour names; the board says what's changed since the last build. On a base layer a click (or Return on the focused part) opens a popover: the keycode (an encoder's two turns) by the keycode search (QMK's keycodes, the layer keys for each layer, the keymap's own names), Record or Transparent, and the led from the firmware's names (`___t___`, `___o___`, `___b___`, the keyboard's `RED`... and the keymap's `TOG_NAV`...). A cell is checked before it's taken: every name in it has to be QMK's, a layer or the keymap's, brackets balanced (all 516 cells in today's `layers.json` pass). Warnings show in the popover for `QK_BOOT`, `EE_CLR`, the way to `_MGMT` and layer keys, and Save refuses once if no key would be `QK_BOOT` or reach `_MGMT`. Edits stay per layer (the picker marks them •), undoably, until Save Layers (⌘S), which writes `layers.json`, then runs `gen-layers.py --format` and `gen-layers.py` (`/usr/bin/python3`): an unchanged save is byte-identical, a one-key change a one-line diff in each file; if either fails the old `layers.json` is put back, and it refuses if `layers.json` changed on disk. After a save the bar says it isn't on the keyboard until build.sh builds and flashes it, with `VERSION` and `release.md` first, and "changed since the last build" while `layers.json` is newer than the root `.uf2`. Originally: The same popover as an app's slot (keycode menus, Record, the keycode search, Type a keycode…, led colour) on any base-layer key; Save writes `layers.json` (canonical, via `gen-layers.py --format`) and regenerates `layers.c`. The board marks base layers "needs flash" until built and flashed. Guards: the keys that reach `_MGMT`, `QK_BOOT` and `EE_CLR`, and the layer keys, warn before they're changed.
- **4d. Apps on any key. Built 2026-12-12, not yet checked by the user.** Every key, both dpads, the encoders and the pedals are slots: the APP board's every part opens its popover. Names in `app-profiles.md` ("Positions and slot IDs"). A key's popover offers a colour from firmware 5.10.0, which shows a profile's led on the keys and thumbs as well as the dpads (not the paddles, which have none), and warns when the bottom layer has a layer key or a reset there. A row's full action menu (every shortcut) is only built once its popover opens, so the ~100 rows stay quick. Originally: The profile push already takes every position (`0x00`-`0x83`); the editor's slots widen from the left dpad, encoders and pedals to the whole board.
- **4e. Commit and push** from the app at home base.
- **4f. Away from home base:** app edits carried home by the keyboard as a pending changeset, and the "connect to home base" reminder.

### Step 5: the board true to life, the pedals first class, swappable devices (planned 2026-12-16)

The user's ask, from photos of the right half and the right mk2 pedal. The plan, the mockups and the decisions are in qmk-hid-host's `ui-change-proposal.md`. Style A's mockups are in `docs/board/mockups/`.

- **The look:** the real geometry on a pixel grid. The body (shell, palm rest, wing) is cut off at the panel's edges. The fins are lit in the layer colour and the screens are blacked out. The caps are dark with an LED bar (style A, decided 2026-12-17). The encoders glow, and the dpad is one cap on the trackball.
- **The panels:** two of them, the keyboard on top and the pedals underneath, each with a title bar.
- **The pedals:** the mk2 drawn from the photo. Base layers will edit them too, once their firmware runs layers from a file sent over raw HID (phase 2b).
- **Swappable devices:** a definition file per device (mk22, mk2 pedals; later mk23, mk4), picked in Settings.
- **Phase 0, done 2026-12-17:** `pipeline.sh render`, the offscreen before and after check.
- **Phase 1, done 2026-12-17 (qmk-hid-host `LayerBoardView.swift`):** the keyboard true to life, not yet checked by the user on screen. In order: black screens and a title bar, the shell, the layer fin, dark caps with LED bars, the lit encoders, the dpad cap on its trackball, 1.5U thumbs, and in 8-bit the pixel grid.

## How the theme works (read before changing it)

- **System look:** every token is the system's own catalog colour or font, exactly as before the 8-bit looks. That keeps vibrancy, and selected rows' label colours flipping to white.
- **8-bit looks:** tokens are dynamic `NSColor`s that pick the palette's light or dark colour when drawn, so Appearance changes need nothing more.
- **What doesn't follow by itself:** fonts and the look itself. Every view that sets them re-applies them on `Theme.didChange`:
  - `ProfilesWindow.applyTheme`
  - `ProfileForm.applyTheme`
  - `ProfileCell.applyTheme` (on each reload)
  - `followTheme(...)` in `Windows.swift` for the plain windows
  - `LogWindow.recolour` for existing log lines
- **Colours copied into a CALayer** (the IN USE pill, the stripe, the swatch) are set again in `viewDidChangeEffectiveAppearance` too.
- **8-bit list:** the list switches from `.sourceList` to `.plain`, and headers stop being group rows. `ProfileRowView` draws a square selection in the palette's colour and reports an emphasized background so the text stays readable.
- **What can't be restyled:** the window's red/yellow/green buttons, right-click menus, the menu-bar menu and `NSAlert`s stay native in every look. The editor's popups are `ThemedPopUpButton`s (iteration 2); text fields, buttons and segmented controls are native on the themed background.

## Checking a change

- the App Profiles shortcuts: ⌘N, ⌘S, ⌘., ⌘⌥R, ⌘D, ⌘⌫ (list focused), ⌘Z and the Undo bar, ⌘F, ↓ from search
- Record, and the keycode search (Search…, Search or type a keycode…, and a QMK function from the menu): `a` lists `KC_A` first, ↑ / ↓ and Return pick, a typed `MO(3)` is taken as typed
- switching profiles while a dialog is open; the controls must come back intact
- each Look in Light, Dark and System, and switching between them with the window open
- Logs, Configuration and Backup History still readable in each look

## Open items and next steps

- **Try palette sync:** flash 5.6.0 on the USB half, pick 8-bit and Match keyboard colour palette in Settings, then press `UI_PALETTE` on `_MGMT`. The window should recolour within about 2 s.
- **Keyboard navigation on the board:** built 2026-12-12 (qmk-hid-host `macos/BoardFocus.swift`), not yet checked on screen: Tab reaches the APP board, Tab and ⇧Tab step through its slots in `editorSlots`' order and leave it at either end (on to the pedals), the arrow keys move to the nearest slot within about 50° of the arrow, Return or Space opens its popover, and a click puts the focus there too; the focused slot is outlined in the accent colour while the window is key. Checked offscreen by sending keys to the board.
- **⌘S and the other window shortcuts while a control's dialog has focus:** fixed 2026-12-12 (qmk-hid-host): the window's key monitor (`MainWindow.isOurs`) takes events from its popovers too, which are child windows of it (a popover over a popover, the keycode search, a child of that). Saving closes the popover, as the editor is rebuilt. Not yet checked on screen.
- **Identify:** pressing a key on the keyboard selects and opens it on the board. This needs firmware (planned in `app-profiles.md`).
- **More of the devices:** the board only draws the slots profiles can set today (`editorSlots`). Drawing more of each half (other keys, thumbs) would make it read as the real board. Wider slot support is a separate, larger change across all three layers.
- **Possible:** the layer colour as the editor header's fill (from option 3's mockup), and pixel versions of the toolbar icons.

## Files

- **qmk-hid-host `macos/`:**
  - `Theme.swift` (look, palettes, fonts, sizes, the palette file)
  - `BoardView.swift`
  - `ProfileForm.swift` (the board, the dialog)
  - `LayerBoardView.swift` (the whole keyboard), `Layers.swift` (layers.json and its colours)
  - `ProfilesWindow.swift` (toolbar, list styling)
  - `Windows.swift` (`followTheme`)
  - `App.swift` (Settings… in the menu)
  - `Settings.swift` (the Settings window)
  - `PixelMenu.swift` (the themed popups and their menus)
  - `Resources/` (VT323 and its licence)
- **qmk-hid-host `src/`:**
  - `keyboard.rs` (`save_keyboard_palette`, `PALETTE_TYPE`), with tests in `keyboard/tests.rs`
  - `providers/relay.rs` (doesn't forward `_PALETTE`)
- **Firmware:**
  - `keymaps/christrotter/hid_functionality.c` (`palette_host_task`, `put_palette`)
  - `ui.c` (`ui_palette`)
  - `release.md` (5.6.0)
