# Keyboard files: host files that travel with the board

> From 6.0.0 the keyboard's own files are those in [`layer-files.md`](layer-files.md): a file per layer, `keycodes` and `setup`. What's here on the filesystem, the file protocol, the history and the copying between the halves still goes. The parts on `layers.json`, `layers.bin`, `profiles.json` and qmk-hid-host's sync are about firmware before that.

**Status:** phase 1 (the chip self-test, 3.2.0) passed on both halves 2026-12-09 (right `ok 46ms`, left `ok 45ms`). Phase 2 (LittleFS on its own thread, 3.3.0) works on both halves 2026-12-09: mounts, counts boots across a power cycle, writes and checks 8 KB in ~253 ms, no trackball or display trouble. Its scan-rate cost is logged in `performance.md` item 8 (idle drop parked as negligible). Phase 3 (the raw HID file protocol, 3.4.0) works on the board 2026-12-09: put, ls, get (byte-identical) and versions; ~6.5-8 KB/s writing, ~10 KB/s reading, no resends. Power-cut test passed once (cable pulled mid-put of a 100 KB file: the old version stayed, byte-identical, and the half-written one was cleaned up). Phase 4a (the host's sync engine, qmk-hid-host `src/sync/`) passed with the keyboard 2026-12-09: first sync, backup after an edit, pull, merge without conflict, and a conflict answered through `sync-decision.json` (`claude-tools/sync-conflict-test.sh`). Phase 4b (the menu-bar app: status lines, conflict alerts, Backup History window, editor history capped at 5 and reread before each change) passed 2026-12-09. Phase 4c (host write retry) built, unplug check passed. Phase 5 (copying to the other half, 3.5.0) passed on the board 2026-12-09. Phase 6 (the board's UI, 3.6.0-3.6.2) passed on the board 2026-12-09. Phase 7 (settings on the SPI flash, 3.7.0) built behind a switch that's off, waiting for checks. Spans this firmware and `~/git/qmk-hid-host` (Rust host + the menu-bar app in `macos/`). Builds on [`app-profiles.md`](app-profiles.md).

The host's files (`profiles.json`, its history, `qmk-hid-host.json`) live on the Mac, so moving the keyboard to another Mac leaves the profiles behind. This puts a filesystem on each half's SPI flash chip. The host backs its files up to the keyboard after each change, and a host on another Mac sees that it's behind and pulls them. The board shows each sync on its four fins as a progress bar.

## Decisions so far (2026-12-09)

- **LittleFS, not a single stored file.** More files are expected later, so prove a real filesystem now.
- **Back up every host file** except ones the host rebuilds from the firmware (`keyboard-keycodes.json`).
- **No per-computer settings.** Same files on every Mac. See `wont-do.md`, "Different profile settings per computer".
- **The host pulls automatically when it's behind**, and snapshots its own files first.
- **Both sides changed:** merge per profile; ask the user only when the same profile, or a non-profile file, changed on both. No silent "latest wins".
- **Five versions of history.** The keyboard keeps the previous 5 versions of each file. Before an overwrite, it renames the current copy, so history costs no transfer. The host keeps its own 5 snapshots too, and `profiles-history.json` (the editor's per-profile history) is capped at 5 per profile. Space: about 6× each file's size on a 16 MB chip, e.g. 300 KB for a 50 KB `profiles.json`; RAM: none, since files stream through in chunks.
- **Input never pauses.** File work runs on its own thread; the transfer is paced for the scan rate and mouse reports, not hurried.
- **The fins tell the story,** with no display icon. Orange for a sync or a pull, red for a failure.
- **Internal EEPROM stays usable** as the fallback until the SPI chip has proven itself (see "Settings storage"). Since 4.0.0 (phase 8) the SPI chip is the default anyway, by the user's decision; the internal store is a rebuild away.
- **Licence compliance** is deferred (`improvements.md`, Host and WLED).

## Hardware

From the mainboard schematic (`~/git/kicad/arcboard-stm32-mk2`, U14), traced 2026-12-09:

| Flash pin | Net | MCU |
|---|---|---|
| 1 CS# | `FLASH_CS` | **PB0** (U2 pin 35). The commented-out `B11` in `config.h` is wrong (issue 32) |
| 2 DO, 5 DI, 6 CLK | `SPI1_MISO`, `SPI1_MOSI`, `SPI1_CLK` | shared with the display and the trackball; not traced pin by pin |
| 3 IO2 (/WP), 7 IO3 (/HOLD), 8 VCC | `+3V3` | main rail, not switched, so powered from boot; 100 nF (C14) |

- **Chip:** W25Q128JV, 16 MB, 4 KB sectors, 256-byte pages. Fitted on both halves. Both answer with the expected ID, erase, write and read back at 21 MHz; a 4 KB sector erase measured 45–46 ms (3.2.0 self-test, 2026-12-09).
- **SPI clock:** start at divisor 4 (21 MHz); faster only once proven.
- **MCU:** the schematic has an STM32F407**VG** (1 MB). The build links as `STM32F407xE` (512 KB), which is plenty.
- **RAM:** about 80 KB free in main RAM, plus the 64 KB CCM, which is unused (from `arm-none-eabi-size`, 2026-12-09). The CCM can't feed DMA and SPI uses DMA, so **no flash buffers or the file thread's stack in CCM**.
- **Program flash:** about 135 KB of about 320 KB used. LittleFS adds 10–20 KB (estimated).

## Firmware

### Flash driver

One driver in this folder (`FLASH_DRIVER = custom`, which QMK supports), used by both LittleFS and (later) QMK's wear leveling:
- It locks the chip for a whole operation (write-enable plus program or erase), not just per SPI transfer. Otherwise two users can interleave, and a write is silently dropped.
- It releases the SPI bus while the chip is busy, so the display and trackball keep working through an erase.
- From the file thread, "wait while busy" sleeps the thread. From the main loop (EEPROM writes), it still blocks, as QMK's own driver does.

QMK's SPI layer already takes the bus lock in `spi_start` (`SPI_USE_MUTUAL_EXCLUSION` is `TRUE` by default; checked 2026-12-09).

### LittleFS

- **Source:** a copy of LittleFS pinned to a release, in this folder, so nothing outside it changes. tzarc's `qmk_modules/experimental/filesystem` is the model for the API (`fs_open`, `fs_read`, …), but isn't used as is, because its `rules.mk` also moves QMK's EEPROM into the filesystem.
- **Mounting:** three tries. A chip with no LittleFS on it at all (no `littlefs` magic in block 0 or 1) is formatted; one that has LittleFS but won't mount is reported as failed and left alone, since formatting would throw the host's files away over what might be a passing read error. Only `FORMAT` from the host wipes it.
- **Partition:** the first part of the chip for files (a few MB is plenty); the rest is reserved, with a fixed block set aside for EEPROM.
- **Layout:** `/host/` for the host's files, plus a small `/host/.meta` per file (hash, timestamp, the Mac that wrote it, generation).
- **The firmware's own files** (5.18.0, [`layers-on-keyboard.md`](layers-on-keyboard.md)): the half with usb writes `layers-factory.json` and `layer-names.json` from its image, and seeds `layers.json`, through `storage_files_put` (the commit's checks and versions, from `/host/.own`, writer `firmware`, mtime 0, so a Mac's copy of a file always beats the firmware's between the halves). Replication copies the factory and names files from the half with usb whatever their mtimes (`storage_file_from_usb_half_user`), since they describe its firmware.

### File thread

The firmware's first ChibiOS thread, one priority above the main loop. ChibiOS doesn't time-slice equal priorities here and QMK's main loop never sleeps, so a lower-priority thread would starve. Instead the thread sleeps almost all the time and wakes only for short pieces of work:
- It does all LittleFS work, so the main loop never waits on the chip. That's about 0 scans lost during a sync (estimated).
- The main loop hands it work through a small queue and reads its progress through flags.
- It calls nothing from QMK except the SPI and flash code.
- Its stack and the LittleFS buffers go in main RAM, not CCM.

### Raw HID file protocol

Built in 3.4.0 (`storage_fs.c`, `storage_files.c`); `claude-tools/keyboard-files.swift` speaks it. Packet type `_FILES` (`0x0C`), 32 bytes, numbers big-endian:

| Bytes | Field |
|---|---|
| 0-1 | source: the host's `0xBACE`, or the keyboard's product ID in a reply |
| 2 | type `0x0C`, echoed |
| 3 | subtype (the request), echoed |
| 4 | request ID, chosen by the host and echoed |
| 5 | status, in replies: 0 ok, 1 not found, 2 busy, 3 bad request, 4 io error, 5 no storage, 6 checksum mismatch, 7 size mismatch, 8 out of order, 9 no space |
| 6-31 | by subtype, below. A name is bytes 10-31: 1-21 of `A-Z a-z 0-9 . _ -`, not starting with `.`, NUL-padded |

| Subtype | Request | Reply |
|---|---|---|
| `0x01` INFO | | 6 protocol (1), 7 state (off, mounting, testing, ready, stress-testing (unused since 4.2.0), failed), 8-11 boots, 12-13 KB used, 14-15 KB total, 16 versions kept (5), 17 longest name (21), 18 failed step, 19-20 LittleFS error, 21 the other half's copy (3.5.0: not checked, same, copying, failed), 22 the last failed copy request (a subtype; high bit set = on the other half's chip), 23 its answer (a status, or `0xFF` no reply) (3.6.1) |
| `0x02` LIST | 6 index | 6 index, 7 file count, 10-31 that file's name (empty past the end) |
| `0x03` META | 9 version (0 current, 1-5 older), name | 6-9 size, 10-13 crc-32, 14-17 mtime (unix s), 18-21 generation, 22-29 writer (8 bytes) |
| `0x04` BEGIN | 6-9 size, name | starts a write; replaces any unfinished one |
| `0x05` DATA | 6-8 offset, 9 length (1-22), 10-31 data | 6-8 the next offset expected. A repeat of the last packet is accepted as is; any other wrong offset is "out of order", and the host resumes from 6-8 |
| `0x06` COMMIT | 6-9 size, 10-13 crc-32, 14-17 mtime, 18-25 writer | 6-9 the new generation |
| `0x07` ABORT | | drops the unfinished write |
| `0x08` READ | 6-8 offset, 9 version, name | 6-8 offset, 9 length (0 at the end), 10-31 data |
| `0x09` DELETE | name | removes the file and its older versions |
| `0x0A` FORMAT | 6-9 `"WIPE"` | wipes and remounts |
| `0x0B` SYNC_BEGIN | 6-9 bytes to push, 10-13 bytes to pull | starts a sync for the fins' progress bar (3.6.0) |
| `0x0C` SYNC_END | 6: 0 worked, 1 failed | ends it; a host silent for 10 s mid-sync counts as failed |
| `0x0D` DIGEST | | 6-9 one checksum for all the files the halves share, 10 how many they are (6.10.0): the sum of the crc-32 of each one's name and its crc-32. Files named `fw-` and older versions aren't in it. Kept in RAM until a file changes |

- **One request at a time.** The host waits for each reply. The main loop copies a request into a mailbox for the file thread and sends the thread's reply on a later pass; a request that arrives before the last one is answered gets "busy". The keyboard keeps its last reply, and a request repeated with the same ID and subtype gets that reply again instead of running twice, so resending after a lost reply is always safe.
- **A write** goes to `/host/.tmp`, with a running crc-32. At commit, the size and crc must match what arrived. The file is closed (with its meta: crc, mtime, generation and writer, as a LittleFS attribute), read back from flash and checked again. Only then do the older versions shift down (`name~4` → `name~5`, …, `name` → `name~1`) and `.tmp` becomes `name`. A write left without a packet for `STORAGE_FILES_IDLE_TIMEOUT_MS` (10 s) is dropped.
- **At mount,** a leftover `.tmp` is removed, and a commit cut off between its renames (`name~1` present, `name` missing) is undone by renaming `name~1` back. The keyboard then looks as it did before the write, so the host sends it again.
- **crc-32** is zlib's (LittleFS's `lfs_crc` with the start and end inverted).
- **The generation** is a commit counter kept in `/sys/generation`.
- **Host side** (phase 4): qmk-hid-host relays packets from the keyboard to its other devices, so `_FILES` replies need to be handled and not relayed, as with the profile ACK. App-profile packets go ahead of file packets in its send queue. Its write thread also treats a single failed write as a disconnect (issue 33), which a sync must not trigger.

### Copy to the other half

Built in 3.5.0 (`storage_replicate.c`, `storage_split.c`).

- **Same protocol, two chips.** The half with USB is a client of both: its own chip through `storage_files_handle`, the other's over a split RPC (`RPC_ID_KB_STORAGE`) carrying the same 32-byte packets. A copy is `READ` from one side and `BEGIN` / `DATA` / `COMMIT` to the other, so it gets the same checks, versions and power-cut safety as a write from the host. A sync counts as done once the half with USB has the file.
- **The RPC.** Split transactions only start from the main loop, so the file thread leaves a request in an outbox and waits (up to `STORAGE_SPLIT_TIMEOUT_MS`, 5 s since 3.6.2: a `COMMIT` there can take over 1 s), answering host requests meanwhile. The main loop sends it every `STORAGE_SPLIT_RPC_MS` (10 ms) until the real reply comes back: the other half's handler, on QMK's serial thread, hands the request to its file thread and answers "busy" until it's done, then gives the stored reply. Requests carry a per-boot session (the boot count) in bytes 0-1, and the dedupe compares bytes 0-4, so a new boot's request IDs can't collide with the last boot's.
- **Direction.** Per file, the newer host mtime wins (a tie goes to the half with USB), not always from the half with USB: if the halves were swapped before a copy finished, the half now plugged in can hold the older file.
- **When.** 2 s after a host commit or delete (`STORAGE_SPLIT_SETTLE_MS`, once the host has gone quiet), every `STORAGE_SPLIT_CHECK_MS` (60 s; one `DIGEST` when nothing differs, and only when the two aren't the same a `LIST` and a `META` per file), and `STORAGE_SPLIT_RETRY_MS` (10 s) after the other half didn't answer. Never while host requests are arriving. Host requests that come in during a copy are answered between packets.
- **Deletes** are remembered in RAM and done on the other half before comparing, so a deleted file isn't copied back. A reset before that happens forgets them, and the file comes back from the other half.
- **Cost** (estimated): each RPC blocks the main loop ~0.7 ms, so ~7% of the loop while copying (~-250 scans), for ~3 s per 3 KB file (two RPCs per 22-byte packet, ~1 KB/s). When idle, one or two RPCs a minute (6.10.0). Before that the minute check listed every file on both halves, ~20 s of lower scans every ~80 s with a file per layer (issue 50).
- `INFO` byte 21: the other half's state (0 not checked yet, 1 same files, 2 copying, 3 failed).

### Without a working chip

- At boot, each half reads the chip's ID. If that fails, files are off, `INFO` reports "no storage", and the host carries on with its own copies. Nothing is lost.
- Write errors mid-sync fail the sync (red fins).
- Now and then, the file thread reads each stored file back and checks its hash. LittleFS also checksums its own records.
- The config page shows a health line: chip ok or missing, error count, and the last check.

## Settings storage (EEPROM)

Built in 3.7.0, **on** in every build since 4.0.0 (`STORAGE_EEPROM ?= yes`; phase 8). How it's built, where the plan below differs:
- **Not QMK's `spi_flash` wear-leveling driver.** That forces QMK's SPI flash driver (`FLASH_DRIVER := spi`), which has no lock. Instead `WEAR_LEVELING_DRIVER = custom`, and `storage_eeprom.c` is the backing store (init, erase, read, write), modelled on QMK's `wear_leveling_flash_spi.c`, on `storage_flash.c`. Values are stored complemented, as QMK's does, so erased flash reads as zero.
- **Where:** `STORAGE_EEPROM_ADDR`, the 64 KB block at 4 MB, just after LittleFS; 1 KB of settings (`WEAR_LEVELING_LOGICAL_SIZE`, as the internal store has), 64 KB of log, erased as one 64 KB block (~150 ms typical on the main loop, 2 s max, from memory).
- **Sharing the chip:** every command in `storage_flash.c` takes a ChibiOS mutex, reads the status, and goes ahead only if the chip is idle, so a write enable and its program or erase stay together and nobody sends a command while the other user's operation is still running. The settings functions wait (1 ms at a time) until the chip is idle again before returning; the file thread, finding the chip busy, waits for idle and retries (`STORAGE_BUSY_TIMEOUT_MS` after its own operations, which allows for a settings block erase).
- **The switch lives in `storage_eeprom.mk`,** included from `rules.mk`: QMK's tools read `EEPROM_DRIVER` and `WEAR_LEVELING_DRIVER` straight from `rules.mk`'s text, whatever `ifeq` is around them, which first turned it on in every build.
- **To turn it off** (an emergency: settings lost or not saving, the chip failing its self-test): `STORAGE_EEPROM=no ./build.sh flash` on both halves, or change the default in `rules.mk` (its comment says how). Make takes the `?=` from the environment; `build.sh` always recompiles, so a separate `qmk compile -e` gets overwritten, and a line setting it only counts above the `?=`. The internal store comes back as it was. With it on, the config screen's title reads `SPI EEPROM LEFT` / `RIGHT`.


Today QMK keeps settings in a 2 KB wear-leveling log in the last 128 KB internal flash sector. When the log fills (roughly every 100–200 settings changes; inferred), that sector is erased. On the single-bank F407 that freezes the whole MCU for about 1–2 s (estimated, datasheet from memory). The freeze hasn't been looked for on the board.

- **A build switch** in the keyboard's `rules.mk`, off by default, moves the settings onto the SPI flash with QMK's own wear leveling (`WEAR_LEVELING_DRIVER = spi_flash`) through the shared flash driver. Flipping it means flashing both halves.
- **The internal sector stays reserved** in both modes. Switching back finds the settings as they were when you switched.
- **A major release:** switching resets the settings once (palette, haptics, RGB).
- **No automatic fallback at boot:** QMK's wear leveling supports one storage per build, so falling back by itself would mean writing our own. Not worth it while flashing to switch is fine.
- Not tzarc's settings-as-files. It's experimental, and saves would run through LittleFS on the main loop.

## Host

### When syncs happen

- **On connect:** one `STAT` round trip; a transfer only if something differs.
- **After a change:** the host watches its files and backs up a few seconds after the last change. That covers the editor, closing the dialog, and hand edits.
- **Nothing in between.** No periodic syncs.

| On connect | Action |
|---|---|
| hashes match | nothing |
| only the keyboard's copy changed since this Mac last synced | pull, with a notification naming the Mac and time it came from |
| only this Mac's copy changed | back up to the keyboard |
| both changed, different profiles | merge, then back up |
| both changed the same profile, or a non-profile file | ask, showing both; the choice is backed up |

- The merge needs the last synced version as its base; the history keeps it.
- History in the menu-bar app lists this Mac's snapshots and the keyboard's versions, so a version saved on another Mac can be restored here.
- Before any pull or merge overwrites a local file, the host snapshots it into the history.
- **History** in the menu-bar app: pick a version to restore. A restore is a normal edit, so it syncs. The history needs a cap on how many versions it keeps.
- A new profile takes effect from the host's own file straight away. The backup never holds it up.

### Host config

`qmk-hid-host.json` syncs like the rest. Its WLED address (`apiEndpoint`) is the only machine-specific value: harmless while there's one WLED, revisit if another Mac gets its own.

`layers-overlay.json` (the user's layer changes, firmware 5.11.0) syncs like the rest too, merged per cell. The host also writes `layers.bin`, built from it for the keyboard's firmware, outside the sync: it's never merged or pulled, only rebuilt ([`layers-overlay.md`](layers-overlay.md)).

## On the board

### Fins as a progress bar

Built in 3.6.0 (`keymaps/christrotter/sync_ui.c`, sync tracking in `storage_fs.c`). Decided 2026-12-09: **one bar per sync** (the host works out every push and pull first and sends `SYNC_BEGIN` with the totals; the bar covers the estimated time of all of it, a quarter per fin), and **"SYNC FAILED" goes in the message area**, not over the clock (the clock's glyphs are digits only, and it's hidden on bongocat).

- **What counts:** the host's `DATA` and `READ` bytes. `SYNC_END` ends the sync, since a sync counts once the half with USB has the files. The copy to the other half runs afterwards in the background and isn't on the bar (since 4.1.0; before that the bar waited for it too, which roughly doubled a sync).

Both halves (the slave follows over the UI sync). The fins are taken over for the whole sync, modifiers included (accepted 2026-12-09). Fill order is the same as the boot wave.

- **Timing:** the host sends the total size first. The expected time is size ÷ the last sync's measured speed, kept between `SYNC_MIN_MS` (2 s since 4.1.0, was 6 s: four fins × one 500 ms blink) and `SYNC_MAX_MS` (20 s, since 3.6.2); the learned speed is kept between `SYNC_MIN_BYTES_PER_S` and `SYNC_MAX_BYTES_PER_S`. Each fin gets a quarter of it.
- **When a fin fills:** only when both its share of the time has passed and the bytes moved reach its quarter. The bar never runs ahead of the data. If the transfer runs slow, the current fin keeps blinking. Once the data is done, the rest fill by `SYNC_MIN_MS` alone (since 4.2.0), so a slow sync before it can't hold a finished one on the fins.
- **The fin being filled:** orange, blinking 250 ms on, 250 ms off (750 ms before 4.1.0).
- **Filled fins:** solid orange, with a mild pulse.
- **Done:** all four pulse, then fade back to normal.
- **Text:** the slave's message area shows `SYNCING` with dots that cycle (`.`, `..`, `...`) while the fins fill. The dots redraw only their own few characters, every 400 ms or so (~0 scans).
- **Failed:** all four red, 500 ms on, 500 ms off, for 3 s, then back to normal. The message area says "SYNC FAILED" for those 3 s and 3 more, filled like the appsense cell when it loses the host: pulsing orange for the first 3 s, then solid red (4.2.1).
- **While asleep:** the sync still runs, but shows nothing and doesn't wake the board. A failure still counts.

All of these timings are named settings in the keymap `config.h`.

### Slave display: message area

One line of text, in priority order: `SYNCING...` during a sync, then `SYNCFAILS n`, else blank.


- The slave's scan count goes. Row C (scans | appsense) becomes one message area on the slave. The master keeps its scan count, and the config page still shows each half's.
- First message: `SYNCFAILS n`. Blank when there are none. It goes up with each failed sync and clears after 3 good syncs in a row. RAM only, from the master over the UI sync.
- Later messages could go here too, e.g. the version-mismatch warning (`improvements.md`).

### Config page

- New line: `SYNCFAILS`, the same counter, plus the flash health line (above).
- The trackball CPI lines (`R BALL`, `L BALL`, `DRAGSCRL`) are removed to make room. (Back in 4.6.0, adjustable, with the config screen scrolling.)

## Performance (estimated, not measured)

- File work on its own thread: ~0 scans during a sync.
- Profile and file packets: one raw HID packet per 10 ms, handled like profile packets: ~0 scans.
- EEPROM on the SPI flash (later): removes the rare 1–2 s freeze. A consolidation becomes a ~45 ms stall.

## Phases

1. **Chip test** (firmware only; 3.2.0, passed on both halves 2026-12-09: erase 46 ms right, 45 ms left). Read the ID and do a write/read-back on a scratch sector, and show the result on the config page. Fix the chip-select pin (issue 32). Check by flashing only the half with USB, then move the cable and flash the other half.
2. **Flash driver, LittleFS and the thread** (3.3.0; works on both halves 2026-12-09: `1b 28K 252ms` → `2b` after a replug, right and left. Scan rate measured ~300-400 lower while writing, ~100 lower idle; `performance.md` item 8). Write, read and check a test file, show space used on the config page, and confirm the scan rate doesn't drop during a write (the user reads `SCANS`).
3. **Raw HID file protocol**, with a test script in `claude-tools/` (3.4.0; works on the board 2026-12-09, power-cut test passed once). Also: only a chip with no LittleFS on it is formatted automatically.
4. **Host sync**, in qmk-hid-host, in three steps (decided 2026-12-09):
   - **4a, sync engine in the Rust host:** a file client (one packet in flight, like the script; the relay stops forwarding `_FILES` replies); the files `profiles.json`, `profiles-history.json` and `qmk-hid-host.json` (not the generated or temporary ones); a `sync/` folder next to the config with each file as last synced (the merge base) and 5 snapshots per file taken before a pull or merge overwrites it; sync on connect and 5 s after the last change (mtimes checked every 2 s; 1.5 s and 500 ms since 2026-12-09, timed from the file's mtime; a push whose file changes mid-way is dropped with `ABORT` and the next pass sends the latest, so quick saves don't queue up); merges: `profiles.json` per profile, `profiles-history.json` combined, `qmk-hid-host.json` always asks; a conflict is written to `sync-status.json` and answered by the menu-bar app in `sync-decision.json`. Unit tests for the decision table and merges.
   - 4a as built: `sync-decision.json` is `{"file": "profiles.json", "keep_keyboard": ["<profile>", ...]}` (names not listed keep this Mac's side; `(whole file)` for the config). This Mac's writer name is the first 5 and last 3 ASCII letters and digits of its computer name (`ChrisPro`), kept in `sync/state.json`, which isn't synced, so it can be edited there. A pulled `qmk-hid-host.json` takes effect when the host restarts.
   - **4b, menu-bar app:** a status line in the menu (synced, syncing, pulled from <Mac>, needs a decision, no storage), with no macOS notification; the conflict dialog (per profile: this Mac's or the keyboard's); a History window over this Mac's snapshots.
   - **4c, host issue 33:** retry a failed write before dropping the keyboard, as its own change. Built 2026-12-09 (qmk-hid-host `src/keyboard.rs`, `start_write`: 3 tries, 20 ms apart, each retry logged); unplugging still reconnects (checked 2026-12-09). Issue 33 stays open until a retry is seen working.
   - The editor's history (`profiles-history.json`, Revert to Previous) is capped at 5 per profile instead of 20, so the file stays small: the host writes about one packet per 10 ms, ~1.5 KB/s, so a 2.5 KB `profiles.json` takes ~2 s. (Measured later at ~1.2 KB/s, 18 ms per packet, from the host's two 10 ms sleeps; both removed 2026-12-09.)
5. **Copy to the other half** (new RPC; flash both halves). 3.5.0, passed on the board 2026-12-09.
6. **The board's UI:** fins, failure notice, slave message area, config page lines (3.6.0-3.6.2, plus qmk-hid-host's `sync_begin`/`sync_end`; passed on the board 2026-12-09).
7. **Settings on the SPI flash** (major release), only after the chip has held up for a while. Built in 3.7.0 behind `STORAGE_EEPROM`, off; passed a trial on the board 2026-12-09. Turned on in phase 8.
8. **Settings on the SPI flash in every build** (4.0.0, major): `STORAGE_EEPROM` defaults to `yes`, with a comment in `rules.mk` on how to turn it off. Done before the checks below were finished, by the user's decision (2026-12-09); they still say whether to keep it.

## When the chip has proven itself (before phase 7)

The hardware is expected to be fine, so this is mostly about our code and QMK's handling. All on both halves, with 0 errors on the config page's health line throughout:
- **Soak:** two weeks of daily use after phase 5, with at least 50 real syncs.
- **Boots:** at least 100 clean mounts. The health line counts them.
- **Power loss:** the cable is pulled mid-write 20 times (1 done 2026-12-09, mid-transfer; `claude-tools/keyboard-files.swift put` with a ~100 KB file). Each time, the filesystem mounts and the file is the old or the new version, never a mix.
- **Sharing the chip:** palette changes (EEPROM writes) while a sync runs, once phase 7's shared driver exists, run on a test build first.
- **Scan rate:** `SCANS` doesn't drop during writes (read by the user).

## Open questions

None yet.
