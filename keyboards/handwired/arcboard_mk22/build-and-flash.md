# Build & Flash

The menu-bar app's Build & Flash tab (step 3 of [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md)) builds the firmware from this repo and flashes both halves. Since the layers overlay ([`layers-overlay.md`](layers-overlay.md)), layer changes don't need a flash. A flash is for new firmware: a feature, a fix, a QMK update. It should be rare, and painless when it happens.

**Status:** proposed 2026-12-12, revised the same day with the user's rules. Step 1 (the firmware release, 5.12.0, and the build checks) built 2026-12-12: builds clean, its checks pass, and the settings layout check was tried against altered schemas (each change that would read settings wrong fails; a reset a flash can carry over warns; a field appended passes). On both halves 2026-12-13, flashed by hand (image `d2c2aacc`, git `5fcf5d`). Step 2 (the host, qmk-hid-host `src/firmware.rs`) built 2026-12-13: `firmware-status.json`, settings backups on every connect, `firmware-request.json`; packet parsing tested; working with the keyboard 2026-12-13: both halves read (5.12.0, same image, `match: same`), the schema (21 fields, 53 bytes) and the right half's settings backed up, the overlay still `applied`. Step 3 (the app's tab, qmk-hid-host `macos/FlashPage.swift` and `Flash.swift`) built 2026-12-13: the build list, Build, Keep and Move to Trash, the preflight, the walkthrough over both halves, the FIRMWARE MISMATCH band across every tab and a badge on the menu-bar icon; the preflight, the settings plan and the walkthrough checked offscreen against a fake host and a fake `uf2conv.py`, the tab rendered offscreen; deployed 2026-12-13 (host `d1cb816`); the walkthrough run with the keyboard the same day, both halves, and working for the user ("great user experience"). macOS asked once to allow access to removable volumes (the copy to the drive); that can't be granted at install (only by MDM), but it's kept across deploys with the stable signing identity, and the prompt now says why. Added after that run, at the user's ask: a big red DO NOT UNPLUG THE CABLE band at the top of the tab from the copy until the half is back on the new image, and while its settings are written, its big words blinking white and black; and (5.12.1) the keyboard's flashing screen as the same kind of band, DO NOT / UNPLUG / THE CABLE, blinking on the other half while this one's in its bootloader. The removable-volumes prompt is qmk-hid-host issue 31: it comes when the keyboard can't click, so the preflight warns until a drive has been read once on that Mac, with the way out (unplug and replug before anything's written, click Allow, flash again). The app's Build button failed on its first try (`qmk: command not found`: uv puts `qmk` in `~/.local/bin`, which a login zsh doesn't add); fixed the same day. Known gaps: the preflight reports the overlay's state but doesn't compile it against the new build; there is no migration-rule table (a field the layout moves is carried, a changed one is reset with a warning); Delete is Move to Trash. Step 4 not started.

## Rules (the user's, 2026-12-12)

- **Safeguards everywhere,** as in the rest of the build (`gen-layers.py --check`, `_Static_assert`s, `-Werror`): a mistake should fail the build or the preflight, not show up on the keyboard.
- **Settings are kept by default.** When a flash would change how they're stored, the flash backs them up, converts them, flashes, writes them back and checks them, all as one operation. Never a silent reset.
- **A flash is a run of checks,** like a pre-commit hook: each one passes, warns or fails. A failure blocks the flash. A warning has to be acknowledged.
- **"Will this flash need `EE_CLR`?"** is one of those checks.
- **Every flash walks through both halves.** A half can be skipped, but the half left on the old firmware then shows a `FW MISMATCH` banner on its display that's annoying enough not to live with.

## The cases

| Case | What's true | What happens |
|---|---|---|
| **Casual update**: a feature or fix, same QMK | Both halves run our firmware and answer over HID | Checks, then the USB half over HID ("enter bootloader"), "move the cable", the other half the same way. No keys to hold. |
| **QMK update**, or any change to the split link | Once one half is flashed, the halves can't talk, and `QK_BOOT` on the other half is out of reach | The same steps. The other half, plugged in on its own, boots as master on its old firmware and answers over HID. Nothing needs `QK_BOOT` or the halves talking. The checks say beforehand that the halves won't talk between the two flashes. |
| **Accidentally flashed** a stock, older or other build | The half may not answer over HID, or may not have the commands | While the tab is open, any tinyuf2 drive that mounts gets "Flash \<firmware\> to this half?". Get it into tinyuf2 by hand (below). Its settings are put back from the latest backup if they were reset. The overlay and files are on the SPI flash, which a flash doesn't touch. |
| **A broken build**: it crashes, has no USB or locks you out | Nothing answers | The same: tinyuf2 by hand, then flash the last good build. tinyuf2 itself is never written, so this always works. |
| **A flash cut off part way** | The half boots a half-written image, or stays in tinyuf2 | The same: tinyuf2 by hand, then flash again. |
| **One half skipped** | Halves on different images | `FW MISMATCH` on the keyboard and in the app until they match (below). |

Getting into tinyuf2 by hand, needing no firmware help, best first:

1. **Double-tap the reset button** (onboard or remote). tinyuf2 catches it. Settings are untouched.
2. **Bootmagic:** hold the USB half's first thumb key while plugging in. From the bootstrap release on, this no longer clears the settings (`bootmagic_reset_eeprom` overridden to do nothing), following "settings are kept by default". `EE_CLR` on `_MGMT` still clears them on purpose.
3. `QK_BOOT` on `_MGMT`, when the keyboard works.

## The checks

Each prints one line: pass, warn (acknowledge to go on) or fail (blocks). The tab shows them as a list, like a pre-commit run. The build checks are in `build.sh`, so a build from the terminal gets them too.

### Build (`build.sh build`)

| Check | Fails when |
|---|---|
| Layers | `layers.json` doesn't parse, `layers.c` is stale (`gen-layers.py --check`), or the factory layers have no `QK_BOOT` and no way to `_MGMT` |
| Lint | `qmk lint` fails. Today `build.sh` runs it and ignores the result |
| Compile | any warning (`-Werror`, as now) or a `_Static_assert` |
| Size | program flash over 90% of `__flash0_size__` (about 40% today), or free RAM under a floor |
| Version | the image differs from the newest archived build and `VERSION` is the same; or `release.md` has no entry for `VERSION` |
| Settings layout | the user datablock (`user_eeprom_t`) or the kb word changed layout against the last archived build without its version being bumped (`EECONFIG_USER_DATA_VERSION`). Without the bump, a flash from the terminal would read the old bytes as the new layout |
| Settings schema | a field missing from the schema table (below): `_Static_assert`s that the listed fields add up to each block's size |

A passing build is archived with a sidecar, `<name>.json`: version, git hash and dirty flag, the image's length and crc-32, the settings schema, the layout id and the split fingerprint (below).

### Preflight (the tab, with the keyboard connected)

| Check | Says |
|---|---|
| Image | the `.uf2` is STM32F4 (family `0x57755a57`), starts at `0x08010000`, is contiguous and fits; fails otherwise |
| Keyboard | which half is connected, its firmware (matched to the archive by crc) and the other half's, or "no answer". Warns when the running firmware isn't in the archive, as there'd be no going back to it |
| Same firmware | warns when the image is what both halves already run |
| Settings (`EE_CLR` needed?) | **Kept:** the new build stores them the same way. **Carried over:** QMK or a datablock will reset them at boot (`EECONFIG_MAGIC_NUMBER` or a datablock version changed); lists each field as copied, converted (by a migration rule) or reset to its default. Any reset field is a warning. **Blocked:** a field changed format with no migration rule and no acknowledgement |
| Settings backup | a fresh backup of this half's settings was taken just now; fails if the read fails |
| Split link | the split fingerprint is unchanged, or a warning: "the halves won't talk between the two flashes; the other half's keys won't work until it's flashed too" |
| Layers overlay | the overlay against the new build's layers and keycodes (from the repo, the host's `layers::compile` offline): warns with each cell that won't apply after the flash (a layer or custom keycode gone), and when the layout id changes (the host rebuilds `layers.bin` by itself) |
| Lockout | the new factory layers plus the overlay still have `QK_BOOT` or a way to `_MGMT` |
| Host | the host is up, the keyboard connected, no sync pass in flight (it waits for one to end) |

### After each half, and at the end

- The half comes back, and its image crc matches the `.uf2`.
- Its settings read back as expected: the backup if kept, the carried-over values if converted. A mismatch offers "Restore settings from backup" in one click.
- The overlay status is `applied` (or `none`), not `other-firmware` or `refused`.
- At the end both halves report the same image to each other, which also shows the split link works.

## Settings

Each half has its own: QMK's core block (`eeprom_core_t`, 37 bytes: keymap config, rgb matrix, haptic, ...), the kb word (the trackball cpis, `arcboard_mk22.c`) and the user datablock (`user_eeprom_t`: the sparkle palette, the haptic effects). They live on the SPI flash (`STORAGE_EEPROM`), so a flash doesn't erase them. But the new firmware may reset them at boot (QMK's magic number, a datablock's version) or read them differently (a changed layout).

- **The schema** is a const table in the firmware (`settings_schema.c`): each field's name, block, offset and size (from `offsetof` / `sizeof`, so it can't drift), and a format number. Ours are set by hand and bumped when a field's meaning changes. For QMK's fields it's a hash of the typedef that lays them out (`rgb_config_t`, `haptic_config_t`, ...), generated before the build, so a QMK update that reorders a bitfield shows up. `_Static_assert`s check that the fields cover each block. The keyboard reports its schema over HID, and `build.sh` reads the new build's out of the `.elf`, so both sides of a flash are known without trusting the archive.
- **Carry-over is by field name:** same name, size and format means copy the bytes; a migration rule (a small table in the repo, per field and from/to format) converts; anything else goes to its default and is listed.
- **The operation**, per half: back the settings up, flash, wait for the half, write the carried-over fields, reboot the half (subsystems read their settings at boot), read back and compare. If any step fails, the backup is still there and the app offers to write it back.
- **Backups:** the host also reads each half's settings on every connect (under 100 bytes) and keeps the latest few per half next to the config (`settings-backups/`). So a half reset by accident (a stock build, an old bootmagic) can be put back even without a planned flash.

## The `FW MISMATCH` banner

From the bootstrap release on, each half checksums its own image at boot (in chunks, in the background) and the halves swap version and crc over a split RPC.

- **Different images:** the half on the lower version shows `FW MISMATCH` (both halves, when the versions are equal): a full-width inverted band across the middle of its display, blinking, redrawn over whatever is there, until they match. The newer half shows a one-line notice.
- **No link:** a powered half that hasn't heard its other half for some seconds after boot shows `NO LINK: FLASH OTHER HALF?` the same way. This is the QMK-update case skipped: the halves can't swap versions at all, whichever half has the cable.
- **The app:** the same banner across the Keyboard tab and a badge on the menu-bar icon.

## Pieces

### Firmware (the bootstrap release, flashed by hand once)

A new raw HID type, `_FIRMWARE` (`0x11`), answered by the master for itself:

- **INFO:** version, QMK git hash, side, master or not, image length and crc (once computed), the split fingerprint, the layout id, the settings magic and block versions. Plus the same for the other half, as last swapped over the RPC, or "no answer".
- **SCHEMA:** the settings schema table, a few fields per packet.
- **SETTINGS READ / WRITE:** raw bytes of this half's settings at an offset. A write needs a fixed key, so a stray packet can't do it.
- **REBOOT:** soft reset, so the settings are read again.
- **BOOTLOADER:** with a key. Does what `QK_BOOT` does (the flashing screen, the other half told), then jumps. The screen's "Run flash from terminal now" becomes "Flashing…".

Also: the version and crc swap RPC, the two banners, bootmagic keeping settings, the schema table and its asserts, and the image crc over `__flash0_base__` to `__flash0_free__` (the linker's own bounds; nothing baked in at build time, so `firmware-compare.sh` and `build.sh`'s reuse of a byte-identical build still work).

The **split fingerprint** is a hash, made by `build.sh`, of what decides whether the halves can talk: the split transport and transaction sources and our RPC ids and payload structs. It errs toward "changed" (a comment edit there counts), which only costs a warning.

This release goes on both halves the old way (`QK_BOOT` and `./build.sh flash`, cable moved). From then on the tab does it.

### `build.sh`

The build checks above. A sidecar per archived build, and the `.elf` kept beside the `.uf2` (the schema is read from it). `revert` / `restore` / `keep` stay for the terminal.

### Host

- On connect: INFO for both halves, this half's schema and settings (the backup). Writes `firmware-status.json` next to the config.
- `firmware-request.json` from the app: bootloader, settings write, reboot, re-read. The host sends the packets; the app does the files and the drive.

### App: the Build & Flash tab

- **Build:** runs `build.sh build` through a login shell, for its `PATH` (Homebrew's `qmk` and the ARM compiler aren't on launchd's). It streams the log and shows the build checks as the list.
- **Firmware list:** the archive and `known-good/`, with version, date, git hash, and which half runs which (by crc). Keep (label) and Delete. Flashing an older build is picking it.
- **Flash:** the preflight list, then the walkthrough: this half (over HID, or by hand), the drive (`util/uf2conv.py --deploy`), its after-checks, "move the cable" (it knows the side from INFO, so the same half plugged back in doesn't count), the other half, the end checks. "Skip this half" leaves the banner up.
- **Always listening:** while the tab is open, a tinyuf2 drive appearing for any reason offers the flash.

### Layer changes as the new factory defaults

A checkbox on Flash: "Make my layer changes the factory defaults". It writes the effective layers (factory plus overlay) into `layers.json` (through `gen-layers.py --format`), builds, flashes, and clears the overlay once both halves report the new image. This is safe in any order: the layout id doesn't hash cell contents, so until it's cleared the overlay still applies over the new build, where it equals the factory cells. `layers.json` is left changed for the user to commit (4e later).

## Order of work

1. **Firmware bootstrap release** (both halves, by hand) and the `build.sh` checks and sidecars.
2. **Host:** `firmware-status.json`, settings backups on connect, `firmware-request.json`.
3. **App:** the tab: build, list, preflight, walkthrough, after-checks, the app's banner.
4. **Layer changes as factory defaults.**

Each step is checked on the keyboard before the next. Steps 2 and 3 can only be fully tried once 1 is on both halves.

## Later, not in this

- The foot pedals (`arcpedals_mk2`), which have their own archive beside this one.
- Reading the running image back over HID (~180 KB, under half a minute), so a firmware that isn't in the archive can be kept before it's replaced.
- Flashing the other half without moving the cable. That needs both halves on USB, or a bootloader that takes the image over the split link. Not planned.
