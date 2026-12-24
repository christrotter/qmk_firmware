# Multiple boards on one Mac

Design and phases for having more than one mk22 (and more than one set of pedals) plugged into one Mac at once, as when a development board sits beside the daily one. Spans this firmware and qmk-hid-host. Started 2026-12-22 (the user: "a blocker for development work"); `improvements.md`'s Inbox has the idea.

## The problem today

- The host's config lists devices by USB product id and usage page (`qmk-hid-host.json`'s `devices`, `Device` in `src/config.rs`). Each entry's connect thread opens **the first** HID device that matches (`Keyboard::get_device_info` in `src/keyboard.rs`). With two mk22s, which one the host talks to depends on the order of the HID list, and can change across reconnects.
- Everything the host keeps about "the keyboard" assumes there is one. The worst is the file sync: `sync/base/` holds each file as of the last sync, the base of the three-way merge (`src/sync/store.rs`). A second board compared against the first board's base looks like a keyboard whose files all changed, so its files are pulled into this Mac (or come up as conflicts). Also single: `sync/state.json`'s per-file checksums, `settings-backups/`, `layers-factory.json`, `layer-names.json`, `board-marks.json`, and the `*-status.json` files the app reads.

## What's there already

- Both devices already send a USB serial number: QMK's ChibiOS platform defaults `SERIAL_NUMBER_USE_HARDWARE_ID` to `TRUE` (`platforms/chibios/config.h`), so the descriptor carries the chip's 96-bit unique id as 32 hex characters (`tmk_core/protocol/usb_descriptor.c`). Seen on 2026-12-22 in `ioreg`: the mk22 `4C004100165135333837303700000000`, the pedals `E4629C95935523270000000000000000` (the RP2040's flash id, 64 bits, zero-padded). hidapi gives it as `DeviceInfo::serial_number()`.
- So no firmware change is needed to tell two plugged-in boards apart.

## Does the other half's serial matter?

Yes, for one reason: **the serial is the USB half's, not the board's.** Each half has its own chip, and either half can be the master. The same keyboard shows up as a different serial when the cable goes into the other half. That happens:

- when the user swaps sides, and
- in the middle of a Build & Flash run: moving the cable is its fallback for flashing the other half (`build-and-flash.md`).

If the host knew the board only by the USB half's serial, it would lose the active board as soon as the cable moved, and see an unknown board come back. So a board's identity is the pair of chip ids. It doesn't matter for picking a board while it's plugged in, only for recognising it after the cable moves.

**Board id**: the left half's chip id (`is_keyboard_left()`, the handedness pin), whichever half has USB. It stays the same when the cable moves, and the app can show it as one board. A half swapped onto another board makes a new board id. That's correct, since the pair really is a different board. The pedals get the same treatment later, by their left foot.

To learn the board id the host needs the other half's chip id, which only the firmware can give (phase 2, 5.48.0's `FW_UID`). Before the host has learned it, a board is its USB half's serial, and the cable-moving case is handled as described under phase 1.

## Decisions (the user, 2026-12-22)

- The serial shows in the Settings tab's Host devices list, read-only, as live state (not something you type in).
- The Keyboard tab is for one keyboard, plus one set of pedals (and possibly accessory devices later). You don't customise two boards at once in the UI. You pick the **active board** in the Settings tab.
- The serial also shows on the keyboard, so you can tell which board you're holding: the config screen's GENERAL tab is about the board (serial, half, host), and its old lines moved to a new DIAG tab.
- The serial approach applies to every device type, not just the mk22.
- A board that can see the host and is otherwise healthy, but isn't the active one, shows INACTIVE in medium blue in its appsense cell. So the host does talk to it, but only to send that.

## Design

### The host opens only the active board

- A device entry gets an optional `serial` (`"serial": "4C0041…"`, the active board; later its board id). The connect thread lists **every** matching HID device with its serial and opens only the one that matches.
- With no `serial` set: if exactly one matches, open it (today's behaviour). If more than one matches, open the board this Mac synced with last (the newest per-board sync folder, below). If none of them has synced here, open none and say so: the app shows a band asking you to pick a board in Settings. It never guesses.
- An inactive board is opened only to send it `_INACTIVE` (`0x18`, `BA CE 18`) once a second, on its own small thread, which reads and drops whatever the board sends. It gets no heartbeat, clock, profiles, WLED or sync, and none of its packets reach the host's channels (the relay, the profile acks). Its appsense cell reads INACTIVE on medium blue, and the config screen's `HOST` line reads `INACTIVE` (firmware 5.41.0). An older firmware ignores the packet.
- The host writes `usb-devices.json` next to the config whenever the list changes (checked on each connect-loop pass, ~1 s): for each device entry, every matching device's serial, the product string, and whether it's the one opened. The app reads this file. It doesn't call hidapi itself.
- Log: `<name>: connected` stays exactly as it is (`pipeline.sh status` and `Core.swift` parse it). A new line, `<name>: serial <serial>`, follows it.

### Choosing the active board in the app

As built (phase 1):

- Each row of Settings › Host settings › Devices has a **Board** popup under it: Automatic, then every board of that kind plugged in, by its serial, plus the one the entry names if it's unplugged. Beside it is the live line from `usb-devices.json`: `In use: 4C00 4100 1651 3533 3837 3037 (already connected). Also plugged in, shown INACTIVE: …`, or why none is in use. This works for every device entry, the pedals included.
- Picking a board writes the entry's `serial` with the rest of the form when you click Save & Restart Host. Changing the active board is rare, so a restart is acceptable, and it means the host never has to hand over a live connection.
- Serials are shown in fours without QMK's zero padding (`formatSerial`), the same way the keyboard's config screen shows them.
- While two or more boards of a kind are plugged in and none is in use, an orange band across the window says to pick one (`MainWindow.followBoards`).
- The This Mac Keyboard and Pedals rows still pick the definition the board is drawn from, not the physical board.

### Per-board state

Everything the host keeps about "the keyboard" moves under the board's id:

| Today | Per board |
|---|---|
| `sync/base/`, `sync/state.json`'s per-file part, `sync/snapshots/` | `sync/boards/<id>/…`; `state.json`'s machine name and `id` stay shared (they're this Mac's) |
| `settings-backups/<side>-<time>.json` | `settings-backups/<serial>/…`. A serial belongs to one half, so each half's backups sit in its own folder, whichever board it's in; the app's restore check reads the connected half's folder (`firmware-status.json`'s `board`) |
| `layers-factory.json`, `layer-names.json` (pulled from the keyboard) | not moved in phase 1: they're pulled again on every connect, so they always describe the active board |
| `board-marks.json` | not moved: it marks this Mac's `layers.json`, not a board |

The runtime `*-status.json` files stay where they are and describe the active board. They gain a `board` field so the app can tell if one is stale.

**Migration**: the first time the new host runs, it adopts the existing single-board files as the first board it connects to, but only if exactly one mk22 is plugged in at that moment. If more than one is plugged in, it waits until only one is. That way the dev board can't inherit the daily board's base by accident.

**A new board's first sync** works as with any keyboard the host hasn't seen: there's no base, so this Mac's files are pushed to it, and `layers.json` follows the home base rules. Nothing comes back into this Mac's files without a base, except what the home base rules already allow (the `incoming` hold).

### Build & Flash

- A flash targets the active board only. The bootloader request already goes over the active board's HID connection.
- **Finding its drive**: with two boards, two tinyuf2 drives could be mounted. Phase 3 matches the drive by its USB serial. tinyuf2's serial isn't QMK's, and it has two forms. Builds from before `~/git/tinyuf2`'s d972c72 (2026-09-01, "Make F4 serial number match proper serial number") send the 12-byte chip id as 24 hex characters: QMK's serial without its 8 trailing zeros. The daily board's tinyuf2 is one of these, seen 2026-12-24 as `4C0041001651353338373037`. Builds since then send 6 bytes mixed from the chip id, as 12 hex characters (`~/git/tinyuf2` `ports/stm32f4/boards.c`, `board_usb_get_serial`: `uid[11]`, `uid[10]+uid[2]`, `uid[9]`, `uid[8]+uid[0]`, `uid[7]`, `uid[6]`, the uid bytes in the order QMK's serial prints them). The host can work it out from a half's chip id: `4C004100165135333837303700000000` is `377137843335` in the bootloader, `4C0042…` is `377237843335` (the second seen on the board 2026-12-24). Before phase 3, while more than one mk22 was plugged in, the preflight's `One board` check failed ("unplug the one you're not flashing"), rather than guess.
- Moving the cable mid-run: with phase 2 the board id carries across. In phase 1 the run already knows which board it is flashing, so while it waits for the other half it accepts a mk22 that is (a) a serial it hasn't seen, (b) on the run's new image crc, and (c) the only new one. It then records that serial as the same board.

## Phases

1. **Host and app: pick by serial, per-board state; firmware 5.41.0's config screen and INACTIVE.** Built 2026-12-22, checked on the board 2026-12-24 (two mk22s plugged in, `4C0041…` and `4C0042…`: the one not picked shows INACTIVE in blue, and GENERAL shows both halves' serials). This makes two boards safe.
   - The `serial` field, the device listing and `usb-devices.json`.
   - The per-board folders and the migration.
   - The Settings popup, the serial in the devices list, and the no-board-picked band.
   - The Build & Flash preflight block.
   - `cargo test`: choosing between matching devices, the migration rules, a new board's first sync never pulling.
2. **The board id**. Built 2026-12-24 (firmware 5.48.0 and qmk-hid-host), not yet checked on the board.
   - Done early, in 5.41.0 (the user wanted the other half on the config screen): the halves swap chip ids over `RPC_ID_USER_FW_SYNC` as a 12-byte `fw_uid_t`, told apart by its size since every split transaction is taken, and each config screen shows the other's serial or `link down`.
   - `_FIRMWARE` `FW_UID` (`0x0B`, 5.48.0; `0x0A` went to the factory wipe) gives both halves' ids and which is left, from the half on USB, so only it needs the new firmware. `_IDENT` has no byte left, so byte 4 (firmware info) goes to 2.
   - The host keys boards by board id and keeps every serial it has seen for a board, as built:
     - `boards.json` next to the config maps each serial seen to its board id (`boards.rs`: `learn`, `board_of`). The board id is written as the left half's serial (its 12 bytes in hex, then `00000000`), so a board first seen by its left half keeps its folder.
     - The active board asks `FW_UID` on connect and with each INFO refresh (every 5 s) until a reply names the board (`FirmwareSync::ask_uids`). A right half whose link is down can't name it. An inactive board is asked every 5 s on its `_INACTIVE` thread, so a board is known before you pick it.
     - The sync waits for that first ask, then keys its state by `board_of(serial)`, which is the serial until the id is learned. It checks every tick. When the id arrives, a folder kept under either half's serial is renamed to the board id if the board id has none yet (`Store::use_board`). If both exist, the board id's wins and the other stays where it is.
     - The config's `serial` may be a board id or a serial. The watcher finds the half plugged in for either (`present_for`), as it does for the last-synced board. `usb-devices.json` gives each device's `board` and the entry's `active_board`.
     - The app's Board popup lists boards by board id, one item per board whichever half has the cable. The live line names the right half when it's the one plugged in.
     - Settings backups stay per serial (one folder per half, as phase 1 has it).
     - `in_use()`, which the Bootloader tab's refusal uses, now covers both halves of the board picked in Settings.
   - The config screen: no new line. The board id is the left half's serial, which GENERAL already shows on both halves (`SERIAL` on the left, `OTHER LEFT` and its serial on the right).
3. **Build & Flash with two boards**: match the tinyuf2 drive by USB serial (via IOKit's IOMedia → USB device), and lift phase 1's block. Built 2026-12-24 (qmk-hid-host's app, and `claude-tools/flash-other.swift`). Checked on the board 2026-12-24 with both mk22s plugged in: the daily board flashed both halves to 5.48.0, its drive taken by its plain-form serial, `flash-other.swift` on `4C0041…`, and the dev board stayed INACTIVE, untouched:
   - The run keeps the USB serial of the board on the cable when it starts (`FlashRun.runBoard`). Its drive is the one whose USB serial is a tinyuf2 serial of either half of that board, in either form (`BootloaderDrive.expected`: the half's serials from the host's `boards.json`, each as the plain chip id and through `tinyuf2Serial`). The run logs the drives it sees and the serials it expects whenever they change.
   - First run on the board, 2026-12-24: it waited forever with no word, the right half dark in tinyuf2. The app expected only the mixed form, and the daily board's older tinyuf2 sends the plain one. Fixed the same day by expecting both. Nothing was written: the copy never started. It reads a volume's serial from DiskArbitration's media, up through the IOKit parents.
   - Another board's bootloader drive is left alone, and the instructions name it. A drive whose serial can't be read is taken only when it's the one mounted. A run started with no keyboard talking takes any one drive, as before, and none while two are mounted.
   - The app writes `NEW.UF2` to that drive itself. `uf2conv.py --deploy` writes to every bootloader drive mounted, and its `-d` does nothing. A write that stops after bytes went still waits for the half to come back, as before (issue 38).
   - The link flash runs `flash-other.swift` with `KEYBOARD_SERIAL` set to the board on the cable. The `keyboard-files.swift` it stages with reads it too. Without it and with two mk22s plugged in, the script stops before staging.
   - The preflight's `One board` fail is now `Boards`: a pass when the host is using a board (that's the one flashed), a fail when it's using none.
   - The host and the app also find a Settings pick by either half (`boards.rs` `present_in`, `usb-devices.json`'s `wanted_board` and `wanted_serials`). Found on the board 2026-12-24: a pick saved as the right half's serial told the left half it was INACTIVE when the cable moved.
   - **Flashing another board** (the user, 2026-12-24: "it defaults to the active board, but you should not be prevented from flashing other devices"):
     - Build & Flash's Firmware side has a Board popup beside Flash Keyboard, shown when two or more mk22s are plugged in. It lists them by board id, marks the one the host uses `(in use)`, and starts on it.
     - Picking another board writes `flash-board.json` next to the config (`{"entry", "board", "updated"}`), refreshed every 5 s and ignored once 15 s old. Back on the board in use, leaving the tab, or switching to the Bootloader side (with no run going) deletes it.
     - **The host's own board never changes** (rebuilt 2026-12-24, after the first design took it over). The host's sync, profiles, WLED, palette, clock and the rest stay on the board it uses. `picked.rs` talks to the picked board on a link of its own (`direct.rs`, as the Bootloader tab does). It runs a second `FirmwareSync` (`for_picked`) that answers `firmware-request-picked.json` and writes `firmware-status-picked.json`, the same shapes with `"picked": true`. That copy:
       - keeps the picked board's settings backups in its own `settings-backups/<serial>/`;
       - asks `FW_UID` without `_IDENT`;
       - sends the picked board the flash run's stripes while a run on it is on;
       - opens the board again whenever the link dies, for example when the half resets into tinyuf2. The status reads offline meanwhile.
       The picked board stays INACTIVE throughout, since the host isn't using it.
     - The app reads and writes the picked files while a board is picked (`FirmwareFiles`). A run keeps the files it started with. `flash-run.json` gains `"board"`, the run's board. The host's FlashRunProvider and its sync's pause follow only a run on the host's own board (`flash_run_for_host`). The picked board's stripes come from `picked.rs` (`flash_run_for`). A run on the picked board waits 8 s after its first half is back, for its storage to mount before the staging, instead of the host's `files_ready`. The host doesn't sync with that board, so its layers stay as they are.
     - The preflight's `Boards` line says the picked board is flashed on a connection of its own, and fails ("the host is opening the board picked here") until its status has come in.
     - Checked on the board 2026-12-24: the dev board flashed twice from the popup, both halves, with the daily board active and syncing throughout and its backup in the dev board's own folder. The left half's boot loop after both link flashes was firmware, not the popup (issue 45, fixed in 5.48.1).
     - The first design (built and tried the same day) made the picked board the host's active board for as long as it was picked. Everything followed it:
       - The sync took the dev board for a sync partner, prompted about another Mac's `qmk-hid-host.json` on it, and pushed this Mac's files.
       - A settings backup landed in the daily board's folder (moved by hand).
       - The sync resumed on the dev board's state for ~2 s while the handover back was still under way.
       What's kept from it: the host sorts `usb-devices.json`'s devices, so the file changes only when they do; the app's popup goes by what it shows; a settings backup takes its board before it's written; and the connect thread lets go of a board 2 s after it stops being active (`keyboard.rs`, `HANDOVER_TICKS`).
4. **Pedals**: the same for the arcpedals_mk2 (a foot's id over its split link, the board id from the left foot), and their own flash path. Built 2026-12-24 (pedals 1.8.0, qmk-hid-host), not yet deployed, flashed or checked on the pedals. The app's run was tried against a simulated host and drives only.
   - **Firmware** (the pedals' `firmware.c`): each foot checksums its own image after boot. The foot with USB asks the other for its version, side, checksum and chip id (`foot_t`, `RPC_ID_USER_FW_SYNC`) once a second until it has them, then every 5 s. `_FIRMWARE` `INFO` now answers for both feet with the image crc, and `FW_UID` gives both chip ids in the mk22's layout. The RP2040 has no id of its own, so it's the flash chip's 8 bytes, zero-padded, which is also the USB serial.
   - `_FIRMWARE` `REBOOT` and `BOOTLOADER` take the pedals' own keys (`PRBT`, `PFLS`). The host broadcasts the keyboard's request to every device with the feature, so with the mk22's keys, flashing the keyboard would have put the pedals in their bootloader too.
   - **Host** (`src/pedals.rs`): every set plugged in, active or not, gets a link of its own (`direct.rs`). It's asked `_IDENT`, `INFO` for both feet and `FW_UID`, which teaches `boards.json` the set's board id. `pedals-status.json` lists the sets; the app's `pedals-request.json` asks one, by serial and side, for its bootloader, and is dropped once 10 s old. The keyboard's own `FW_UID` ask goes by the keyboard's `_IDENT`, not the pedals' (`Idents::version_with`).
   - **App** (Build & Flash › Pedals; `macos/PedalsFlash.swift`, `PedalsFlashPage.swift`): the pedals' archive, a popup when more than one set is plugged in, the checks, and the run: the foot on the cable, then the cable moved to the other. Each foot gets its own side's `.uf2` and must come back on that side with that image's crc. The build's crc is taken from the `.uf2` over the length the foot reports, so the archive needs no sidecar.
   - **Finding the drive**: the RP2040's bootloader is in its ROM, and its USB serial is believed to be the same on every chip (from memory, not checked; the flash log records what the drive shows). So the drive is matched by the USB port the foot was on (IOKit's `locationID`). A foot replugged into another port is taken only when no other pedals were plugged in and the drive wasn't there before the run. The keyboard's side no longer sees RP2040 drives, nor this one tinyuf2's.
   - A foot found in its bootloader with no run on is offered the selected build once you say which foot it is.
   - The first flash to 1.8.0 is by hand on each foot (1.7.0 has no bootloader request), and the feet don't talk to each other until both are on it.
   - Not done: an inactive set shows nothing (the pedals have no display and ignore `_INACTIVE`), and with two sets and no pick in Settings the host uses neither, since the "synced with last" rule goes by the keyboard's file sync.

## Known gaps in phase 1

- Moving the cable to the other half counts as a different board until phase 2 (built 2026-12-24; still true for a board on firmware before 5.48.0, and for a right half alone while its link is down): its sync has no base, so the first pass merges this Mac's files with the keyboard's instead of comparing against a base. Nothing is pulled without a base. A mid-run cable move during Build & Flash is the case to watch.
- A board whose serial isn't set in the config and that this Mac has never synced with isn't opened while another board of its kind is plugged in. The band asks you to pick one.

## Open questions

- Answered 2026-12-24: tinyuf2 doesn't report QMK's serial (see Build & Flash above). The user's first `ioreg -p IOUSB -l | grep -i serial` didn't show the half in the bootloader. `ioreg -r -c IOUSBHostDevice -l -w0` did: `"USB Serial Number" = "377237843335"` for `4C0042…`, as computed.
- Should the inactive board get anything from the host at all, such as the clock? Recommended: no. Opening it would make it a second device on every broadcast (the relay, profile acks), which is the problem this design avoids.
