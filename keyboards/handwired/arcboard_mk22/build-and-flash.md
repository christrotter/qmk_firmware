# Build & Flash

The menu-bar app's Build & Flash tab (step 3 of [`menu-bar-app-redesign.md`](menu-bar-app-redesign.md)) builds the firmware from this repo and flashes both halves. Since the layers overlay ([`layers-overlay.md`](layers-overlay.md)), layer changes don't need a flash. A flash is for new firmware: a feature, a fix, a QMK update. It should be rare, and painless when it happens.

**Status:** proposed 2026-12-12, revised the same day with the user's rules. Step 1 (the firmware release, 5.12.0, and the build checks) built 2026-12-12: builds clean, its checks pass, and the settings layout check was tried against altered schemas (each change that would read settings wrong fails; a reset a flash can carry over warns; a field appended passes). On both halves 2026-12-13, flashed by hand (image `d2c2aacc`, git `5fcf5d`). Step 2 (the host, qmk-hid-host `src/firmware.rs`) built 2026-12-13: `firmware-status.json`, settings backups on every connect, `firmware-request.json`; packet parsing tested; working with the keyboard 2026-12-13: both halves read (5.12.0, same image, `match: same`), the schema (21 fields, 53 bytes) and the right half's settings backed up, the overlay still `applied`. Step 3 (the app's tab, qmk-hid-host `macos/FlashPage.swift` and `Flash.swift`) built 2026-12-13: the build list, Build, Keep and Move to Trash, the preflight, the walkthrough over both halves, the FIRMWARE MISMATCH band across every tab and a badge on the menu-bar icon; the preflight, the settings plan and the walkthrough checked offscreen against a fake host and a fake `uf2conv.py`, the tab rendered offscreen; deployed 2026-12-13 (host `d1cb816`); the walkthrough run with the keyboard the same day, both halves, and working for the user ("great user experience"). macOS asked once to allow access to removable volumes (the copy to the drive); that can't be granted at install (only by MDM), but it's kept across deploys with the stable signing identity, and the prompt now says why. Added after that run, at the user's ask: a big red DO NOT UNPLUG THE CABLE band at the top of the tab from the copy until the half is back on the new image, and while its settings are written, its big words blinking white and black; and (5.12.1) the keyboard's flashing screen as the same kind of band, DO NOT / UNPLUG / THE CABLE, blinking on the other half while this one's in its bootloader. The removable-volumes prompt is qmk-hid-host issue 31: it comes when the keyboard can't click, so the preflight warns until a drive has been read once on that Mac, with the way out (unplug and replug before anything's written, click Allow, flash again). The app's Build button failed on its first try (`qmk: command not found`: uv puts `qmk` in `~/.local/bin`, which a login zsh doesn't add); fixed the same day. Known gaps: the preflight reports the overlay's state but doesn't compile it against the new build; there is no migration-rule table (a field the layout moves is carried, a changed one is reset with a warning); Delete is Move to Trash. Step 4 not started.

**The flash run** (5.16.0 and qmk-hid-host, 2026-12-13, the user's ask; not yet checked on the board): from Flash Keyboard until the walkthrough is over (both halves and the final check; a failure waiting on Try Again or Restore Settings still counts), the keyboard shows that a flash is under way. The menu-bar app writes `flash-run.json` next to the config (`FlashRunFlag` in `macos/Flash.swift`, rewritten every 5 s, deleted when the run ends, on Done and on quitting); the host takes a file older than 30 s as left behind. The host's `FlashRunProvider` (`src/providers/flash_run.rs`) sends `_FIRMWARE` `FW_FLASH_RUN` (`0x09`, `data[6]` 1 on / 0 off, no reply) on a change, every 2 s while on, and each time the providers start, since the USB half's reboot into tinyuf2 clears the flag. The master keeps it (`firmware_flash_run`), dropping it 10 s after the last packet (`FW_FLASH_RUN_TIMEOUT_MS`) unless a long gap between passes shows its loop was blocked (flashing the other half), and syncs it in `ui_state_t`; both halves' middle panel shows diagonal yellow and black construction stripes in place of sparkle or bongocat (`panel_flash_stripes` in `ui.c`, `UI_FLASH_STRIPE_*`). The FIRMWARE MISMATCH, no-link and DO NOT UNPLUG bands still win where they show, so between the two halves' flashes it's the mismatch band. WLED: the bezel's left and right sides (the meeting segments, which the host's meeting provider owns) go yellow and black, 4 leds each (WLED's Solid Pattern, fx 83), and fade back to the meeting state over 2 s once the file's gone; meeting changes meanwhile wait.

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

- The foot pedals (`arcpedals_mk2`), which have their own archive beside this one. Built 2026-12-24 as a side of the tab of their own (`multiple-boards.md`, phase 4).
- Reading the running image back over HID (~180 KB, under half a minute), so a firmware that isn't in the archive can be kept before it's replaced.
- Flashing the other half without moving the cable: see below, a spike since 5.13.0.

## Flashing the other half over the split link

**Status:** adopted 2026-12-13 (the user, after a look at Bastard Keyboards' Argos, which doesn't do this: their guide flashes the USB half, and the other by moving the cable). Spike built 2026-12-13 (5.13.0) and **passed on the board** the same day, twice in a row, identically: both halves on 5.13.0, the right on USB. The rom bootloader answered sync after 13 tries (600 ms from the request: the left half's reset, tinyuf2, the jump), ack at 115200 8E1 over the cable, one stray byte before it; version 3.1, 11 commands (`00 01 02 11 21 31 44 63 73 82 92`: GET, GET VERSION, GET ID, READ, GO, WRITE, EXTENDED ERASE, the protection commands); chip id `0x0413`; the stub written, read back and gone to; the left half back on its firmware within ~6 s (the tool waits out the master's 5 s memory of the other half, so it may have been sooner). The master's keys stalled 0.66 s.

The STM32F407's rom bootloader (ST's AN2606) listens on USART1 at A9/A10, which are our split pins, full duplex and crossed in the cable, and speaks ST's AN3155 protocol at up to 115200 baud, 8E1. So the half on USB can write the other half's flash over the TRRS cable, without tinyuf2, the cable move, or macOS's removable-volumes prompt for the second drive. tinyuf2 is never touched, and the rom bootloader can't be overwritten, so a write cut off part way leaves the half in its rom bootloader to retry, or fixable over USB as now.

**The spike** (`keymaps/christrotter/rom_link.c`, `claude-tools/rom-probe.swift`) does everything a flash would except erase and write flash:

1. the host's `_FIRMWARE` `FW_ROM_PROBE` (`0x07`, key `ROMP`) asks the master
2. the master sends `ROMB` in a new `command` field of the identity swap (`fw_sync_t`, `RPC_ID_USER_FW_SYNC`; qmk's 32 split transactions are all taken). The other half leaves a marker in the last word of ccm ram and resets
3. early in that half's next boot (`early_hardware_init_pre`, before chibios sets the clocks; the clocks are put back to the hsi in case tinyuf2 left the pll on), the marker, cleared and read back first, sends it to system memory (`0x1FFF0000`)
4. the master switches its usart to 8E1 at `ROM_LINK_BAUD`, sends `0x7F` until the bootloader answers (`ROM_LINK_SYNC_WINDOW_MS`), then GET, GET ID, writes a 24-byte stub to ram at `0x20010000` and reads it back
5. GO to the stub, which resets that half (`SCB->AIRCR`); it boots normally and rejoins the split link
6. the master puts its usart back to qmk's split settings and answers with each step's result

The marker is in ccm ram, which a reset keeps (and tinyuf2 doesn't use) but a power cut clears; the firmware places nothing there. So a half left in its rom bootloader, which never times out, comes back when the USB cable is unplugged and replugged. The master's main loop blocks for the probe, so its keys stall for up to ~3 s.

**What the spike answers:** whether the rom bootloader comes up from a software jump after tinyuf2 and picks USART1 (not USART3, CAN2 or USB, which it also listens on); the autobaud at 115200 over our cable; the chip id (`0x0413`) and bootloader version; and that write, read and go work. **Not answered yet:** erase and write times for the image's sectors (sectors 4-7 for ~180 KB, 128 KB each; estimated ~1 minute in all), and whether the link runs faster than 115200.

**The flash** (5.14.0, built 2026-12-13, **worked on the board** the same day: the right half on 5.14.0 by tinyuf2, then the left from 5.13.0 to 5.14.0 over the split link, no cable move. Measured: the upload 22 s (185 KB at 8.2 KB/s, 7 resends); the flash 54.3 s, of which ~9 s before the first write (the staged image's crc, the left half's reset and sync, 2 sectors erased) and ~45 s writing with read-back (~4 KB/s); the left half back on its new image crc `e1d899fa` 2.6 s later; `FW MISMATCH` gone. The host took the 54 s stall badly: it dropped and reconnected the keyboard 3 times and reported its firmware `unsupported` afterwards (qmk-hid-host issue 32). 5.14.1 (2026-12-13) adds the progress: the usb half's display shows a bar and the step (Checking image, Erasing, Writing n%, Restarting) under the blinking DO NOT UNPLUG band, from the start, before the image check; the host writes the progress packets to `flash-other-status.json` and holds its writes to that keyboard while one runs, which fixed issue 32, and the menu-bar app's band shows the step, the percent and a bar. Measured on 5.14.1, the left half rewritten with the same build: 51.9 s, back after 3.0 s on crc `638dcbc6`, no host reconnects; the user saw both progress displays work; `rom_link.c`'s `run_flash`, `claude-tools/flash-other.swift`):

1. the host reads an archived `.uf2` and its sidecar (the image's true length and crc: the `.uf2` pads its last block with `0xFF`), and stages the image on the USB half's spi flash as `fw-other.bin` over the file protocol: a 16-byte header (`ARFW`, address `0x08010000`, length, crc-32, big-endian), then the bytes. Files named `fw-` (`STORAGE_FILES_LOCAL_PREFIX`) are this half's own and never copied to the other half
2. `_FIRMWARE` `FW_FLASH_OTHER` (`0x08`, key `FLOT`): the USB half releases its keys (its main loop blocks from here), reads the staged image through the file thread's mailbox (`storage_fs_local_request`) and checks it against the header's crc
3. the DO NOT UNPLUG THE CABLE band on its display; the other half to its rom bootloader as the probe does. If it doesn't answer, the USB half syncs anyway: a half left in its rom bootloader by a failed try takes a retry
4. GET and GET ID: chip `0x0413`, and the bootloader has extended erase and write
5. erase the sectors the image covers, one at a time (4 and 5 for ~180 KB), never tinyuf2's 0-3
6. write 256 bytes at a time from the staged file, each read back and compared, every chunk but the first; then the first, which holds the vector table, so an image cut off part way has no reset vector and tinyuf2 keeps it rather than running half a program
7. go to the reset stub; the half boots the new image. The usart goes back to qmk's settings, the display fades back to normal, and the final reply goes to the host (progress every 4 KB before it)
8. the tool waits for the other half to rejoin and checks its image crc is the build's, then deletes `fw-other.bin`

Estimated ~45 s for the flash (erase ~2-4 s, writes and read-backs ~36 s at 115200, the file reads), plus the upload. A failure after the erase leaves the other half in its rom bootloader without firmware: run it again (`--staged`) without unplugging. Unplugged, that half wakes in tinyuf2 with no valid app, and needs its own USB cable and drive, as now. The menu-bar app's walkthrough does it (qmk-hid-host, 2026-12-13: Flash Keyboard runs `flash-other.swift` for the other half, the cable move kept as the fallback), working on the board through the app (the user, 2026-12-13). Not yet: a key held before it starts (`improvements.md`), and a faster baud. A key held on the keyboard before a flash starts is noted as a safety (`improvements.md`): a flash over the split link would otherwise need no person at all.

### The fast loader

**Status:** built 2026-12-27 (6.9.0, the user: "go for gold"), flashed on a real keyboard the same day: 26.4 s for a whole install, both halves, 14.2 s of it the other half (by Arc Host's log; 1 Mbaud, nothing damaged). Before, it was 136 s for 6.5.0: 21 s for the half with USB, 34 s to stage the image, 81 s for the other half. At 115200 baud the image alone takes 26.5 s each way, so the rom bootloader can't do it.

- **No staging.** The app only asks for this when the half with USB has the same build, so that half sends its own program flash (`firmware_image`). The request (`0x08`) has `[10]` 1 for that, `[11]` 1 for the slow way, and `[12..15]` the crc that the image has to have. Without them it's as before.
- **The loader** (`keymaps/christrotter/rom_loader/loader.c`) goes to `0x20010000` in the other half's ram by the rom bootloader's own write command, is read back, and started with GO. It sets the clock to 42 MHz from the crystal, so 1 Mbaud is exact, and has no interrupts and no library. `tools/rom-loader.py` compiles it into `blob.h`, which is committed; the build's `fast loader` check fails when that's of other source.
- **The protocol** is in `rom_loader/protocol.h`: requests of up to 1 KB, each with a crc-32 and answered before the next. A damaged one is sent again, up to 5 times. Every request does no harm when it's done twice.
- **Two rates.** It starts at 115200, which the rom bootloader has just shown to work. Then 1 Mbaud, and 8 blocks to test it before anything is erased. After a second without a good request the loader goes back to 115200 by itself, and so does the other side, which goes on from the block where it was. So a line that's bad at 1 Mbaud makes it slower (~30 s more) and doesn't fail it.
- **Not in the first 4.5 s** (`ROM_LINK_SETTLE_MS`): the half with USB has just started itself then, and its startup screen and chime have to be over, as the flash blocks both.
- **What can't happen:** it only erases sectors 4-7 and only writes from `0x08010000` on, so tinyuf2 is safe whatever is asked. The first block, with the vector table, goes last, after the crc of all the rest, so half an image is never started.
- **After a failure** the loader stays, at 115200, for as long as there's power. The next try looks for it first when the other half has been silent, and needs neither the rom bootloader nor an rpc. Only the power going off loses it; then that half is in tinyuf2 and needs its own USB cable, as before.
- **If it can't be put there,** the rom bootloader is still there and writes it the old way. If it was started and never answers (status 19), nothing is erased: the cable has to come out and in, and Arc Host asks for the slow way the next time.

Measured, that first time: 0.65 s to the rom bootloader, 0.44 s to put the loader there, 0.16 s for its hello (sent twice, as the loader was still starting), 2.2 s to erase 3 sectors, 4.5 s to write 265 KB, 0.34 s to check, then 2.5 s until the half was back.

**What it says about itself** (progress packets, `rom_link.c` above `fast_packet`; Arc Host logs them under "firmware"): step 11 for each request sent again, each change of rate and each sector's erase time; 12 for how it ended, with the loader's own counts of damaged bytes and requests; 13 for the times. What to look at:

| In the log | Suspect |
|---|---|
| `method: slow` without having been asked for | the loader couldn't be put in ram: the rom bootloader's write or read there |
| status 19, no answer from the loader | GO, or the loader's start: its clock, its pins |
| retries at 1 Mbaud, `damaged bytes` going up | the cable or the line at that rate. Try `ROM_LOADER_BAUD` 500000 |
| retries without damaged bytes | the half with USB: its serial queue, or its display's drawing holding it up |
| `on its own clock` | the other half's crystal |
| `it crashed` | the loader itself |
| a slow block (typical 17 ms), an erase over 2 s | the chip's flash wearing |

**To go back:** 5.12.1 is kept as known-good (`20261213-071859_v5.12.1_58617f573e_pre-rom-spike`); the app's Build & Flash lists it. The spike does nothing unless asked (the marker, the key), so 5.13.0 can also just stay.
