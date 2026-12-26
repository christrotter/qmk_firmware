# Layers on the keyboard: one layer file, home base and away

**Only for firmware before 6.0.0** (2026-12-26). From there on every layer is kept, sent and looked up as [`layer-files.md`](layer-files.md) says.

**Status:** built, 2026-12-15/16. Phase 1 built 2026-12-15: `gen-layers.py` writes `layer-names.json`, and `build.sh` archives it and `layers.json` with each build. Its names match the app's for every colour (44), keycode (84) and define (66), every led name in `layers.json` resolves, and the firmware is byte-identical (`firmware-compare.sh`). Phase 2 built 2026-12-15 as firmware 5.18.0 (`layers_seed.c`, `layers.bin` format 2, `LAYERS_RESET`), and 5.18.1 put `LAYERS_RESET` on `_MGMT` (left half, top row, third key). Checked on the board 2026-12-15: flashing 5.18.0 wrote all three files (writer `firmware`, matching the repo) on both halves; flashing 5.18.1 rewrote only the changed factory file and reseeded the untouched `layers.json`; `LAYERS_RESET` deleted `layers.json` and `layers.bin` and reseeded `layers.json`. Today's host doesn't notice `layers.bin` going: it builds it again only when the overlay or the layout id changes, so the overlay stays off until a reconnect. Phase 3 makes that moot, since `layers.json` syncs and a reset then pulls. Phase 3 built in qmk-hid-host and checked on the board 2026-12-16: on this Mac (home base, the repo found in its default place) the host pulled the factory and names files, moved the overlay's 5 cells into the repo's `layers.json` (uncommitted, in `gen-layers.py`'s layout), pushed it, deleted the overlay from both sides, and sent a full format 2 `layers.bin` (1018 cells, applied; the layers looked the same). A `LAYERS_RESET` was held, not pulled into the repo (5 cells on `_QWERTY`, writer `firmware`), and answering "keep this Mac's" put the repo's layers back within ~4 s. Two things found while building it: the host can't number the keyboard-level keycodes (`DRG_TOG`), nor `LT(0, KC_YAY)` (C keeps the low byte), so such a cell is left out of `layers.bin` unreported while it's the factory's, the compiled layers having it, and reported once edited; and a held `layers.json` needed a third answer, keep this Mac's (`sync-decision.json` with no names), for a `LAYERS_RESET` at home base. Phase 4 built in the menu-bar app and checked at home base 2026-12-16: the base layers from the repo's `layers.json`, an edit saved into it (a one-line diff) and on the keyboard, the band after a `LAYERS_RESET` (Later, a refused save bringing it back, Keep the Repo's), and the switch in Settings (off: the keyboard's layers, Build & Flash dimmed). Checked away by the user 2026-12-16 on the work machine: switched to away, the keyboard's layers pulled in, a change saved to the keyboard and used; back at home base the band showed it and Bring Them In took it into the repo. Left out: Build & Flash is dimmed, not hidden (hiding it would renumber the tabs' ⌘ keys); away, the list's layer swatches are missing, since `layer-names.json` doesn't carry `LAYER_<name>_COLOUR`; Bring Them In doesn't mark the cells it brought. Phase 5 (docs) done 2026-12-16: `configuring-the-keyboard.md` rewritten for the layer file, `layers-overlay.md` says what stayed, both repos' `CLAUDE.md` and `improvements.md`. Every phase is done. Once built, this replaces the factory-plus-overlay split in [`layers-overlay.md`](layers-overlay.md) and keeps its formats (`layers.bin`, `_LAYERS`). It also covers step 4f of [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md): working away from home base. Spans this firmware and `~/git/qmk-hid-host`.

## Why

On a Mac without the firmware repo (the work machine), the menu-bar app shows no base layers at all. It reads the factory layers and the colour and define names from the repo, and the keyboard has no copy of either.

Underneath that is a bigger problem: there are two sources of truth. The factory layers are compiled into the firmware, and the user's changes sit in an overlay on top of them. Every edge case comes from keeping those two apart:

- The repo's `layers.json` edited but not flashed (`layers-overlay.md`, "Limits").
- Making the current layers the new factory defaults, which needs a flash in between.
- Asking whether the firmware or the JSON is right.

## Goals (the user's, 2026-12-15)

1. **QMK stays the base.** The layers go through QMK's own lookups (`keymap_key_to_keycode` and the led maps), as the overlay does today. VIA's dynamic keymap isn't used: it fits in neither the 1 KB settings store nor the leds.
2. **No hand-written layouts in `keymap.c`.** This has been true since step 4a: the layouts come from `layers.json` through `gen-layers.py` into the generated `layers.c`. No one edits `keymap.c` or `layers.c` to change a key.
3. **A JSON layer file is the configuration.** It can be edited by hand without the host app, or through the app. The factory file is the default, used when the keyboard has no layer file of its own: never flashed before, or wiped.
4. **Home base or away is a setting in the host app.** A home base app keeps the repo up to date with every change. An away app only reads from the keyboard and pushes changes to it.

## Design

### The files

| File | What it is | Written by | Where |
|---|---|---|---|
| `layers.json` | The layer set: every key, led, dpad and encoder on every layer, by name. This is the source of truth. | The host app (home base or away), or by hand | The keyboard: `/host/layers.json` on both halves. Home base: the repo's `keymaps/christrotter/layers.json`. Away: a cache next to the host's config. |
| `layers-factory.json` | The `layers.json` this firmware was built from | The firmware, from its own image | `/host/` on the keyboard |
| `layer-names.json` | The names the layer file uses: each colour name as `[h, s]`, the keymap's `#define`s, the layer list | The firmware, from its own image | `/host/` on the keyboard |
| `layers.bin` | The layer file compiled to numbers for this firmware, every cell (today's format) | The host | `/host/` on the keyboard, never synced |

- **`layers.json`** keeps today's shape (`gen-layers.py`'s docstring), so the repo file, the keyboard's file and the cache are all the same format.
- **`layers-factory.json` and `layer-names.json`** always match the flashed build, because the firmware writes them from its image. This means a Mac without the repo knows exactly what the keyboard was built with, not what the repo says now. The host only pulls them and never pushes them.
- **The build** (`gen-layers.py`, run by `build.sh`) writes `layer-names.json` from the headers. It reads them the way the app's `LedColours` and `KeymapNames` do now. Both files are compiled into the image as text (about 15 KB) and archived beside each build.

### How the keyboard picks its layers

The keyboard runs `layers.bin` whenever it can. Its compiled layers (`layers.c`, made from the factory file) are the fallback:

- in the first ~5 s after power-up, before the filesystem mounts;
- during safe start;
- when there's no `layers.bin`, or it's damaged, built for other firmware, or refused by the lockout check.

**Why the compiled layers stay.** They aren't empty, because a keyboard with empty compiled layers would be dead for 5 seconds at every plug-in, and whenever its file couldn't be used. They're generated, never hand-written, and always equal to the factory file.

**Loading every cell needs no firmware change.** `layers_overlay.c` already has room for every cell of 8 layers (`LAYERS_OVERLAY_MAX_LAYERS`), so a `layers.bin` that sets every cell loads as one that sets a few does. This is inferred from the code: check it on the board in phase 3.

**Seeding.** At mount, the firmware does two things:

- **It refreshes the image files.** It writes `layers-factory.json` and `layer-names.json` from its image when they differ from what's on the chip.
- **It seeds `layers.json` from the factory file**, in either of these cases:
  - there's no `layers.json` (a new or wiped board);
  - the `layers.json` there is still the previous factory file, untouched. The firmware keeps the crc of the factory file it last seeded. If the board's file still has that crc, nobody has edited it.

  On a reseed it also deletes `layers.bin`, because the compiled layers are now the same thing.

This is how a hand edit reaches a board with no host app: edit the repo's `layers.json`, build, flash. If the board's file was edited since it was seeded, the firmware doesn't overwrite it, since it can't merge JSON. It writes the new factory file, and the chip keeps the old one as `layers-factory.json~1`. The host merges them on its next connect (below). A `_MGMT` key, `LAYERS_RESET`, deletes `layers.json` and `layers.bin`, and the next mount reseeds from the factory file.

### A new factory file: merged, the current file winning

When the keyboard's `layers-factory.json` changes (a flash of a build whose `layers.json` differs), any host, home base or away, merges the change into the keyboard's `layers.json`. It's a three-way merge per cell, like the sync's:

- **base:** the previous factory file, from this Mac's sync base, or `layers-factory.json~1` on the chip;
- **current:** the keyboard's `layers.json`;
- **new:** the new factory file.

| The cell | Result |
|---|---|
| Unchanged in the current file (it equals the old factory cell) | the new factory cell |
| Changed in the current file, unchanged in the factory | the current file's cell |
| Changed in both | the current file's cell. The app lists these ("3 factory changes not taken, because you'd changed those cells"), each with Use Factory. |
| On a layer the new firmware doesn't have | left out and reported, as today |

The current file wins wherever both changed, and only cells nobody touched pick up the new defaults. The result is pushed to the keyboard like any layer save. Away, it's pushed and the Mac's cache updated. At home base, it's written into the repo file, which is the factory file's source anyway, so there it's usually a no-op.

The merge runs without asking. It never changes a cell anyone edited, and the list says what it left alone. Until a host has merged, a board with an edited file goes on with its own layers: the new defaults wait for the host, and `LAYERS_RESET` takes them all at the cost of the edits.

### Home base and away

The host app's Settings tab has a switch: **Home base: I make firmware changes on this Mac**, with the firmware repo folder under it. The first time the app can't find the repo, the Keyboard tab asks inline: "Will you make firmware changes on this computer?"

- **Yes:** the app asks for the repo folder and turns the switch on.
- **No:** the switch stays off, and the app uses the keyboard's files.

If the repo is found, the switch starts on and nothing is asked, unless another Mac is already the home base (below).

**One home base.** Two home bases are an antipattern: each would write the keyboard's changes into its own repo, and the two repos drift apart (split brain). So the repo says who its home base is: `layers.json` has a top-level `homeBase`, `{"name": "ChrisPro", "id": "<this Mac's id>"}`. The id is random and kept in the host's `sync/state.json`; the name is its 8-character writer name. `gen-layers.py` ignores the field. Because it's in `layers.json`, the keyboard carries it too, so a second Mac sees it even when its clone of the repo is behind.

- **Turning the switch on** when `homeBase` names another Mac shows, under the switch: "ChrisPro is this keyboard's home base. Two home bases each write changes into their own repo, and the repos drift apart." There are two choices:
  - **Make This Mac the Home Base** writes `homeBase` and pushes it;
  - **Keep This Mac Away** turns the switch back off.
- **The Mac that was the home base** sees the new `homeBase` on its next sync. It turns its switch off and says so in the Keyboard tab: "ChrisWork became the home base on 2026-12-20; this Mac is away now. Its repo isn't changed any more." The repo is left as it was.
- **With no `homeBase` yet**, as in today's file, the first Mac to turn the switch on writes it.

| | Home base | Away |
|---|---|---|
| This Mac's copy of `layers.json` | the repo's `keymaps/christrotter/layers.json` | a cache next to the config |
| Factory file and names | the keyboard's `layers-factory.json` and `layer-names.json`; the repo's when no keyboard has been seen | the keyboard's (cached) |
| Saving layers | writes the repo file; the sync pushes it to the keyboard | pushes to the keyboard. Refused without the keyboard: the layers show from the cache, read-only, with "Connect the keyboard to change its layers." |
| A change the keyboard brings home | asked about, then written into the repo file, uncommitted | taken as is |
| Build & Flash | yes | hidden |

The sync is today's three-way rule ([`keyboard-files.md`](keyboard-files.md), `merge.rs`). It compares this Mac's copy, the keyboard's copy, and the base, which is both as they were at this Mac's last sync. Applied to `layers.json`, merged per cell as the overlay is now:

- **Only the keyboard's copy changed:** it's the newer one, and home base never overwrites it. At home base the app asks first, in a band across the Keyboard tab:

  > ChrisWork changed 7 cells on _NAV and _MOUSE while you were away. Bring them into layers.json?

  - **Bring Them In** writes them into the repo file, with a snapshot first, and marks the changed cells.
  - **Later** leaves both copies as they are. Layer saves wait until it's answered, so this Mac can't push its older copy over the newer one.
  - **Keep the Repo's** puts this Mac's copy back on the keyboard instead, as after a `LAYERS_RESET` at home base (added in phase 3).

  The writer comes from the file's META (`keyboard-files.md`).
- **Only this Mac's copy changed:** it's pushed.
- **Both changed:** they're merged per cell. A cell changed differently on each side is a conflict, which the app asks about as it does now.

The repo is only written, never committed. Committing stays by hand (step 4e, commit and push from the app, comes later). `build.sh`'s uncommitted-changes check already warns before a build.

### What changes in the app

- **The board** shows `layers.json`. A dot marks a cell that differs from the factory file. **Use Factory** and **Reset Layer** go back to the factory file's cell. They work on any Mac, since that file comes from the keyboard.
- **Colour and define names** come from `layer-names.json`, or from the repo when no keyboard has been seen at home base.
- **The custom keycodes** still come from the keyboard (`_PROFILE` `0x06`).
- **`layers-overlay.json` goes away** (migration below), and so do Save Layers' overlay rules ("only cells that differ are kept").

### What stays compiled

The layer list (its names, order and count, the enum in `arcboard_mk22.h`) and the custom keycodes stay in the firmware. Adding or removing a layer is a firmware change and a flash, at home base. A cell on a layer the firmware doesn't have is left out of `layers.bin` and reported, as today. Making the layer list data too is a possible later step, not part of this plan.

App profiles (`_APP`, `profiles.json`) don't change.

### The foot pedals (added 2026-12-17)

The pedals' layers became this file's too: each layer can carry `pedalKeys` and `pedalLeds`, a row per foot (left, toe, ball, right), synced, merged and formatted like the rest, left out of the keyboard's `layers.bin`. The host sends them to the pedals as a block of their own, and the pedals follow the keyboard's layer state. Design and status: [`../arcpedals_mk2/layers-on-pedals.md`](../arcpedals_mk2/layers-on-pedals.md).

### Migration

The first host with this sees an existing `layers-overlay.json`. It writes `layers.json` as the factory file with the overlay applied, which keeps the same effective layers:

- at home base into the repo file, which becomes the next build's factory file;
- away into the cache.

It then pushes `layers.json`, builds `layers.bin` from every cell, and deletes the overlay from both sides. The overlay is kept in the sync snapshots, so it can be restored. This does what the "make the current layers the new factory defaults" idea in `improvements.md` wanted, without the flash in between that the overlay needed, because the keyboard's `layers.bin` no longer depends on the compiled layers.

**Order:** firmware first (phase 2), so the keyboard writes the factory and names files before any host relies on them. A host meeting older firmware (its `_IDENT` layers byte under 3) keeps today's overlay behaviour.

## Phases

Each phase is checked on the keyboard before the next.

1. **Build (firmware repo, no firmware change):**
   - `gen-layers.py` writes `layer-names.json` from the headers, and `build.sh` archives it and `layers.json` beside each build.
   - Check: the names match what the app reads from the repo today, for every colour and define in `layers.json`.
2. **Firmware (minor version, `_IDENT` layers byte 3):**
   - The two files are compiled into the image.
   - At mount, the firmware writes them when they differ, and seeds `layers.json` (or reseeds an untouched one).
   - Adds the `LAYERS_RESET` key on `_MGMT`.
   - Writing a host file from the firmware is new: it goes through `storage_files.c`'s commit (versions, power-cut safety) and replication to the other half, with a writer name of `firmware`.
   - Check: a wiped board gets all three files; a reflash with a changed factory file reseeds an untouched `layers.json` and leaves an edited one; `LAYERS_RESET`; both halves get the files.
3. **Host (qmk-hid-host `src/sync/`, `src/layers.rs`):**
   - `layers.json` syncs, merged per cell. Its local side is the repo file at home base and the cache away; the host reads the home base switch and the repo path from the app's settings, written next to the config.
   - The factory and names files are pull-only.
   - `layers::compile` builds `layers.bin` from every cell, resolving colour names through `layer-names.json`.
   - The migration.
   - The factory merge, and the `homeBase` field: written by the app, a hand-over detected on sync.
   - Tests: the factory merge table above.
   - Tests: the per-cell merge, the pull-only rule, a migration that keeps the effective layers.
   - Check: a full `layers.bin` loads (status applied, every cell in use), lookups are unchanged, and the scan rate is unchanged (`performance.md`).
4. **App:**
   - The home base switch and the first-run question.
   - The board from the keyboard's files when away.
   - Use Factory and Reset Layer from the factory file.
   - The "changed while you were away" band at home base.
   - The home base warning and hand-over.
   - The list of factory changes not taken.
   - Build & Flash hidden away.
   - Check on the work machine: the base layers show and an edit reaches the keyboard. Then at home base: the band, Bring Them In writes the repo file, Later holds saves.
5. **Docs:**
   - [`configuring-the-keyboard.md`](configuring-the-keyboard.md): the three layers become factory file, layer file, app profiles, plus recovery with `LAYERS_RESET`.
   - `layers-overlay.md`: what it keeps and what this replaced.
   - Both repos' `CLAUDE.md`, `improvements.md` and the firmware's `release.md`.

## Decisions (the user, 2026-12-15)

- **An away Mac can't save without the keyboard.**
- **One home base.** Two are an antipattern, which the app says plainly when a second one is switched on. The repo records its home base (`homeBase` in `layers.json`), and a hand-over turns the old one away.
- **A new factory file is merged** into the keyboard's `layers.json`, with the current file winning as much as possible.
- **The sync size is fine.** A layer save in the app re-sends the whole `layers.json`, about 12 KB, roughly 2 s at the measured 6.5-8 KB/s; the overlay sent only the changes. A layer change on the keyboard (holding `MO(_NAV)`) syncs nothing: the layers file only changes when it's edited.
