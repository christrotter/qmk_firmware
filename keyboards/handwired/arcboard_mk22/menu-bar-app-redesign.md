# Menu-bar app redesign

**Status:** in progress. Step 1 (shared theme base) and iteration 1 of the board view are done and committed (2026-12-11). Palette sync is built but not yet tried on the keyboard. Spans `~/git/qmk-hid-host` (the menu-bar app in `macos/`, and the host for the palette file) and this firmware (the `_PALETTE` packet).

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
- **The control's dialog:** clicking a control opens an `NSPopover` holding **that slot's own** Does / LED / Record controls, taken out of the list's `NSGridView` and put back when the popover closes (`ProfileForm.openSlot` / `returnBorrowed`). Because the board and the list share one set of controls, every menu, Type a keycode… and Record path is the same code.
- **Palette sync:**
  - Firmware 5.6.0's `_PALETTE` (`0x0F`): `palette_host_task` sends it on a change, when the host's heartbeat starts, and every 10 heartbeats (no timer reads).
  - The host saves it as `keyboard-palette.json` next to the config, only when it changes, and doesn't relay it.
  - The app checks that file every 2 s.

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
- **What can't be restyled:** the window's red/yellow/green buttons, `NSMenu`s (the dropdown lists and right-click menus) and `NSAlert`s stay native in every look. `NSPopUpButton`s and text fields are native but sit on the themed background.

## Checking a change

- the App Profiles shortcuts: ⌘N, ⌘S, ⌘., ⌘⌥R, ⌘D, ⌘⌫ (list focused), ⌘Z and the Undo bar, ⌘F, ↓ from search
- Record and Type a keycode…, from both the list and a board control's dialog
- switching profiles and Board / List while a dialog is open; the controls must come back intact
- each Look in Light, Dark and System, and switching between them with the window open
- Logs, Configuration and Backup History still readable in each look

## Open items and next steps

- **Try palette sync:** flash 5.6.0 on the USB half, pick 8-bit, Keyboard Palette, then press `UI_PALETTE` on `_MGMT`. The window should recolour within about 2 s.
- **Keyboard navigation on the board** (Tab and the arrow keys between controls, Return opens one). The List view covers this for now.
- **⌘S and the other window shortcuts don't work while a control's dialog has focus.** `ProfilesWindow`'s key monitor only takes events from its own window.
- **Identify:** pressing a key on the keyboard selects and opens it on the board. This needs firmware (planned in `app-profiles.md`).
- **More of the devices:** the board only draws the slots profiles can set today (`editorSlots`). Drawing more of each half (other keys, thumbs) would make it read as the real board. Wider slot support is a separate, larger change across all three layers.
- **Possible:** the layer colour as the editor header's fill (from option 3's mockup), and pixel versions of the toolbar icons.

## Files

- **qmk-hid-host `macos/`:**
  - `Theme.swift` (look, palettes, fonts, sizes, the palette file)
  - `BoardView.swift`
  - `ProfileForm.swift` (Board / List, the dialog)
  - `ProfilesWindow.swift` (toolbar, list styling)
  - `Windows.swift` (`followTheme`)
  - `App.swift` (the Look and Appearance menus)
  - `Resources/` (VT323 and its licence)
- **qmk-hid-host `src/`:**
  - `keyboard.rs` (`save_keyboard_palette`, `PALETTE_TYPE`), with tests in `keyboard/tests.rs`
  - `providers/relay.rs` (doesn't forward `_PALETTE`)
- **Firmware:**
  - `keymaps/christrotter/hid_functionality.c` (`palette_host_task`, `put_palette`)
  - `ui.c` (`ui_palette`)
  - `release.md` (5.6.0)
