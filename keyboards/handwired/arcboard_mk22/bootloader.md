# Bootloader

**Status:** designed 2026-12-22 with the user. The spike by hand **passed** the same day (below, "The spike"). Step 2, the pipeline's scripts, built the same day (`tools/tinyuf2-build.py`, `tools/firmware-bin.py`). Spans this firmware and `~/git/qmk-hid-host` (the host and the menu-bar app). Builds on [`build-and-flash.md`](build-and-flash.md). The idea's row is in `improvements.md` ("bootloader a bare board").

A **Bootloader** sub-tab in the menu-bar app's Build & Flash tab puts tinyuf2 and a chosen firmware build on one half at a time, through the STM32F407's ROM DFU bootloader: a factory-new half with nothing on it, or a half with tinyuf2 whose bootloader is upgraded. Each run wipes the half to a clean slate, and can keep its settings and files across the wipe.

## Decisions (the user, 2026-12-22)

| | |
|---|---|
| Source | the user's fork, `~/git/tinyuf2` (`git@github.com:christrotter/tinyuf2.git`, branch `custom_bootloaders`, forked from drashna's); the board is `ports/stm32f4/boards/arcboard_mk22`. A config item names the repo |
| Way in | by hand only: hold BOOT, press reset. It's destructive, so a person is always in the loop; the app never sends a half to the ROM bootloader for this |
| Firmware | written in the same DFU session, straight after tinyuf2; the user picks the build |
| Fresh settings | the defaults, and the layers from the board template at its latest version (the image's factory file) |
| Wipe | every run wipes the half: the MCU's flash (mass erase) and the SPI flash (settings and files). "Keep this half's settings and files" pulls them first and puts them back after |
| One at a time | each half is a USB device of its own here; after one, offer the next ("unplug this one, plug in the next, hold BOOT and press reset, then Ready") |
| The other half over the split link | out of scope (below) |
| Toolchain | whatever's reliable, simple and automatable: see "Building tinyuf2" |

## Which board (the user, 2026-12-22)

With a development board beside the daily one (`multiple-boards.md`), wiping or flashing the wrong one is the real risk. So:

- **A run is about one board, named by serial.** The half in DFU is known by its DFU serial, and the firmware it then boots by its USB serial; both come from the chip's unique id. The DFU serial is `%08X%04X` of (id word 0 + id word 2, id word 1 >> 16), the words read little-endian from the USB serial's first 24 hex digits: checked 2026-12-22 on `4D004E00…`, whose DFU serial was `377E37853335`. The run records that serial, and every HID step (pull, wipe, restore) goes to that device only, never to "the first mk22".
- **Never the live board.** A wipe, flash or restore aimed at the board the host is using (`usb-devices.json`'s `active`, or the one chosen in Settings) is refused unless the user overrides it in so many words. A bench board shows INACTIVE, so the host leaves it alone; the run talks to it directly.
- **The other half belongs to the same board.** The wipe's both-halves command goes over that board's split cable, so it can't reach another board.
- Claude's tools follow the same rules: `claude-tools/factory-wipe.swift` needs `--serial` and refuses the host's board without `--live-board`; `keyboard-files.swift` takes `KEYBOARD_SERIAL`.

## Can a half be bricked?

Not by anything this does, as long as two rules hold. The ROM bootloader is in mask ROM, so nothing written over USB can erase it, and BOOT0 always reaches it. A failed or cut-off write leaves the half in, or able to return to, ROM DFU: hold BOOT, press reset, and run again.

The ways to lose it for good, and what keeps them away:

- **Read protection level 2** (an option byte) permanently turns off the ROM bootloader and debugging. The app never writes the option bytes: only DFU alt 0 (internal flash), never alt 1. Level 1 can be undone (with a mass erase), but the app doesn't set that either.
- **Write protection on tinyuf2's sectors.** tinyuf2 can set it itself (`TINYUF2_PROTECT_BOOTLOADER`, 0 in the board's `board.h`). It would make the next upgrade's writes fail. That can be undone, but only through the option bytes. A build check refuses a tinyuf2 built with it on.
- **Hardware:** a dead 12 MHz crystal (the ROM's USB DFU needs the HSE; its USART path doesn't), or a broken BOOT button. SWD is broken out as the last resort.

## How a run goes

1. **Before.** If the half is running our firmware and "keep settings and files" is on, the app pulls them over HID: the settings as the Build & Flash backup already does (`_FIRMWARE` read, with the schema), and every file on the SPI flash (`_FILES` list and read). It says what it got and where it put it. A half with only tinyuf2, or a blank one, has nothing to pull.
2. **The split cable can stay in** (USB-C between the halves; serial on USART1, not USB). A half with the split cable in powers the other, which boots and sends on USART1 (A9/A10). The ROM bootloader listens on USART1 as well as USB and takes whichever speaks first (`rom-dfu-flash.md` in qmk-hid-host, risk 1). In the spike it picked USB with the cable in (one try, "The spike"). So unplugging it is only a fallback: if no DFU shows up within 10 s, the app suggests unplugging it and pressing BOOT and reset again (the user, 2026-12-22).
3. **Into DFU, by hand.** "Hold BOOT, press and release reset, release BOOT." The app waits for `0483:df11`. Any other `0483:df11` that appears while the tab is open (another STM32) is shown, but needs Ready pressed before anything runs.
4. **What's on it.** `dfu-util -U` reads the first 32 KB, which is read-only. All `0xFF` is a factory-blank half. A `TinyUF2 Bootloader <version>` string is tinyuf2: the version is `git describe` of the commit it was built from, plus tinyusb's (below), so the app can name it and match it to an archived build. Anything else is an unknown bootloader. The app shows what's on the half and what will replace it.
5. **Confirm.** A factory-blank half: one button. A half with something on it: the app names what will be erased (bootloader, firmware, settings, files, and whether they were kept in step 1), and needs the word `ERASE` typed.
6. **Write.** Two `dfu-util` runs with the half staying in DFU between them: mass erase plus tinyuf2 at `0x08000000`, then the firmware at `0x08010000`. The firmware goes in plain order. Writing its vector table last isn't possible with stock `dfu-util`: DfuSe erases each sector a write touches, so a second write of the first 256 bytes would erase the rest of sector 4. It isn't needed either: a cut-off write is fixed by BOOT and running again. A custom DfuSe client could write the vector table last if that's ever wanted. Progress goes to the app's band, and `dfu-util`'s output to the flash log.
7. **Verify.** Read both regions back (`dfu-util -U`) and compare them byte for byte with the images. A mismatch stops the run here, with the half still in DFU: try again without unplugging.
8. **Boot.** `:leave`. The DfuSe ROM often reports an error on leave even when it worked, so success is the half coming back over HID, with the build's image crc, within a timeout.
9. **Wipe the SPI flash.** The new firmware boots onto the old SPI flash (a mass erase only covers the MCU's flash). The app sends a factory wipe (new, below), which takes both halves (the user, 2026-12-22: the other half's files are only backups and conveniences, and step 1 kept what's wanted; left alone, they'd copy back onto the wiped half). So it's sent with the split cable back in, once both halves run the new firmware; a half done on its own is wiped alone (`[10]` 1) and the board isn't finished until the other half is too. Each half erases its settings store and LittleFS's superblocks, then reboots. On that boot, QMK writes default settings and `layers_seed.c` writes the image's factory `layers.json`, which is the template at the version the build carries.
10. **Restore** (if kept): settings through the same plan Build & Flash uses for a carry-over (the schema decides what's kept, reset or refused), then the files back over `_FILES`. Then the usual post-flash check: version, crc and settings.
11. **Next.** "Done. If you have another half to do, unplug this one, plug in the next, hold BOOT and press reset, then press Ready." From step 1 again.

A **blank half** has no firmware to answer HID in step 1, and a blank SPI flash, so it goes 3-8, then 9 as a no-op, then 11.

**The template check:** the preflight compares the chosen build's factory template version (its sidecar) with `board-templates/arcboard-mk22/template.json`, and warns when the build is older than the template.

## Building tinyuf2

`tools/tinyuf2-build.py` does all of this (2026-12-22): `python3 tools/tinyuf2-build.py` builds if the fork changed and says the archived build is current if not; `--status` only checks, `--force` rebuilds, `--json` gives the app the sidecar. Builds are temporary files, never committed (the user, 2026-12-22): the build runs in a fresh temporary folder, the fork only gains what its own setup fetches (its submodules and `lib/mcu`, which its git ignores), and the archive is under `firmware-history/`, whose `.gitignore` ignores everything. ~10 s with a setup, ~4 s without. By hand it's:

```
python3 tools/get_deps.py --board arcboard_mk22    # the ST HAL and CMSIS, ~1 s
git submodule update --init lib/tinyusb lib/uf2
cd ports/stm32f4
PATH="$HOME/Library/Application Support/qmk/bin:$PATH" make BOARD=arcboard_mk22 all
# -> _build/arcboard_mk22/tinyuf2-arcboard_mk22.bin (and .elf, .hex)
```

- **Compiler:** QMK's own arm-none-eabi-gcc (15.2.0), which the firmware build already needs. No cmake (the Makefile path) and no second toolchain.
- **Make:** the system's `make`, Xcode's command line tools.
- **The compiler goes on `PATH`.** `CROSS_COMPILE` with the full path breaks, because make splits it at the space in "Application Support".
- **A harmless error:** `ports/make.mk` calls `realpath --relative-to`, which macOS's `realpath` doesn't have, so it prints an error. The build still worked. Worth a fix in the fork (a Python one-liner, or `grealpath`).
- **`dfu-util`** isn't installed: `brew install dfu-util` (0.11). The preflight checks for it; the app could bundle it later.

**Same source, same image.** tinyuf2 compiles `__DATE__` and `__TIME__` into its drive's file dates (`src/compile_date.h`), so two builds of one commit differed. The script sets `SOURCE_DATE_EPOCH` to the commit's time, which gcc uses for both, and two builds now match byte for byte. The drive's `INFO_UF2.TXT` `Date:` is then the commit's date, not the build's. The spike's image (built by hand, without it) is 15,696 bytes against the script's 15,708, with the same version string: the date's constants change one function's code.

**The version** comes from `ports/make.mk`: `UF2_VERSION` is `git describe --dirty --always --tags` plus each submodule's, and it's in the image (`TinyUF2 Bootloader 0.8.0-816-gd972c72 - tinyusb (0.18.0-309-g2a364ca27)`) and in `INFO_UF2.TXT`. `--dirty` marks a build from uncommitted changes.

**When to rebuild.** At each run's start, the app runs the script, which compares the source key (the fork's commit and a hash of its uncommitted and untracked changes, the same for each submodule and dependency, the compiler's version and the script's format) with the archived build's, and rebuilds if it differs. It doesn't fetch or pull on its own: the fork is the user's working repo, and moving it is the user's call. The app shows how far the branch is behind its remote, when that's known.

**The archive:** each build is kept beside the firmware's (`firmware-history/bootloader/`, the newest 20, `current` naming the latest): the `.bin`, `.elf` and a sidecar `<name>.json` with the version string, commit, `git describe`, dirty flag, submodule and dependency commits, compiler, image length, crc-32 and sha-256, the source key and the checks. An unknown tinyuf2 read off a half (step 4) is matched against it.

**Build checks** (before the image can be offered), each `PASS` or `FAIL` like `build.sh`'s:

| Check | Fails when |
|---|---|
| Size | the `.bin` runs past `0x08007c00`: 31 KB, tinyuf2's region before its 1 KB config. Well short of the firmware at `0x08010000` |
| Vectors | the first word isn't a RAM address (`0x2000xxxx`) or the reset vector isn't inside the image |
| Board | the image's `Board-ID` isn't `STM32F407-ArcBoard` |
| App start | the port's `BOARD_FLASH_APP_START` (`ports/stm32f4/boards.h`) isn't `0x08010000`, where the firmware is built to start |
| Protection | the board is built with `TINYUF2_PROTECT_BOOTLOADER` on |

## The other half over the split link: out of scope

It wouldn't be as reliable as USB:

- **It can't reach a blank half.** An F4 with an empty flash doesn't fall back to the ROM bootloader by itself, so BOOT has to be held on that half anyway, and its USB port is right there.
- **There's no reliable way back over the link.** A cut-off write to sectors 0-1 over the split link leaves that half with no bootloader and no reliable way back over the link: it needs a person with BOOT and USB anyway.
- **It's slow.** ~4 KB/s at 115200, against USB's full speed.

`rom_link.c` keeps refusing sectors 0-3.

## Pieces

**Firmware (arcboard_mk22)**
- `_FIRMWARE` `FW_FACTORY_WIPE` (`0x0A`, key `WIPE`; 5.42.0, built 2026-12-22): the half the host talks to (the half on USB, never forwarded) replies, leaves a marker in CCM RAM (`0x1000FFF8`) and soft resets. Early in the next boot, from `backing_store_init` before QMK reads the settings, `storage_wipe.c` clears the marker and erases the settings' 64 KB block and LittleFS's blocks 0 and 1, so the boot takes the factory-new path: QMK's defaults, a format, the layers seeded, boot 1. Done at boot rather than on the file thread (the first plan), nothing is running that could be mid-write and no scans are lost; the boot is ~0.25 s longer (datasheet, from memory). The soft reset is safe for the DRV2605L since `keyboard_pre_init_kb` power-cycles it on every boot. INFO's flags for this half: 32 wiped this boot, 64 the wipe failed. `_IDENT` byte 6 at 2. The rest of LittleFS's 4 MB keeps stale bytes until reused, unreachable after the format; erasing it all would hold the boot ~10 s.

**Host (qmk-hid-host)**
- `firmware-request.json` actions: pull everything (settings and files), factory wipe, and push them back. The file protocol and settings read and write already exist.

**App (qmk-hid-host `macos/`)**
- Built 2026-12-22 (step 5):
  - the Bootloader sub-tab
  - the fork's path, on the sub-tab itself rather than in Settings (default `~/git/tinyuf2`)
  - the tinyuf2 build, through `tools/tinyuf2-build.py`
  - the DFU watcher (`0483:df11`) and the `dfu-util` runs
  - the walkthrough
  - the `ERASE` confirmation
- Not yet: the flash run's stripes and the DO NOT UNPLUG band. The page's instruction line says it instead, and quitting the app asks first.

**This repo** (`tools/`, the pipeline's tools, which the app runs): `tinyuf2-build.py`, the tinyuf2 build, its checks and archive; `firmware-bin.py`, a firmware build's `.bin` cut from its `.uf2` by the sidecar's length and checked against its crc. Both built 2026-12-22.

## Order of work

1. ~~Spike by hand~~: passed 2026-12-22 ("The spike").
2. ~~The build script, its checks and the archive~~: `tools/tinyuf2-build.py`, 2026-12-22. And `tools/firmware-bin.py`, the firmware's `.bin` cut from a build's `.uf2` (2026-12-22): its cut of 5.41.0 is byte-identical to the image the spike wrote, and every archived build with a sidecar cuts with a matching crc.
3. The firmware's factory wipe, and what happens on the boot after it: built as 5.42.0 and checked on the board by Claude over HID (2026-12-22, "The wipe on the board"); both halves at once in 5.43.0, checked the same day.
4. The host's pull, wipe and push: built in qmk-hid-host and deployed 2026-12-22, checked on the bench board ("The host's part").
5. The app's sub-tab: built 2026-12-22 ("The app's part"), not yet run on the board.

## The host's part (step 4)

In qmk-hid-host: `src/bootloader.rs`, `src/direct.rs`, and `tools/bootloader-request.py` to drive it from the terminal.

- **One board, by serial, on its own handle.** The host's channels reach only the board it uses (`multiple-boards.md`), so the run's requests go to the board named by the USB serial of the half plugged in, on a HID handle of their own (the crate opens devices shared on macOS, so this works beside the host's own handle on the same board). The firmware and file clients take either link.
- **The run file.** The app writes `bootloader-run.json` (`{"serials": [...], "live_board": bool}`) while a run is on and rewrites it every 5 s; older than 30 s, it's one left behind. Its boards' file sync is paused, as for a flash run: a wiped board's re-seeded factory `layers.json` set against this Mac's base would otherwise be pulled over this Mac's copy, and nothing of the sync's may land mid-wipe. It picks up again, comparing every file, when the run ends.
- **The guard ("Which board").** A request for a board not in the run is refused, and so is one for a board the host uses (its active board, the one connected, the one picked in Settings) unless the run and the request both say `live_board`. One board on its own is the board the host uses, so the app's normal run passes `live_board` after the `ERASE` confirmation; with a bench board beside it, the bench board needs no override and the daily one can't be hit by mistake.
- **Requests** (`bootloader-request.json`, one at a time; the outcome in `bootloader-status.json`, the steps while it runs, `bootloader: ...` lines in the host's log):
  - `info`: both halves as INFO gives them.
  - `pull`: the connected half's settings with their schema, and every file the host wrote, into `bootloader-backups/<serial>/<time>/` (`manifest.json` and `files/`), the newest 10 per serial. Files written by `firmware` (seeded from the image: `layers-factory.json`, `layer-names.json`, and `layers.json` until the host writes it) are left out: the new image seeds its own. So "what keep covers" is the host's files, the user's `layers.json` included once the host has written it.
  - `wipe` (`this_half` optional): checks the firmware has it (5.42.0; 5.43.0 for both halves), sends it, waits for the board to come back and for each half to say it wiped.
  - `push-files` (`backup`): checks every kept file against its checksum first, waits for the file system to mount, then puts each back with its own time and writer and reads its checksum back. The keyboard copies them to the other half itself.
  - `write-settings`: as Build & Flash's, read back after. The app works out the writes from the pull's settings and the new schema (the carry-over plan), since the schema can change between builds.
- **Checked 2026-12-22** on the bench board `4C004200…` (inactive, the daily `4C004100…` active beside it), with `tools/bootloader-request.py`: `info` on the daily board without `live_board` was refused; on the bench board, `cpi_right` set to `05` and a host-written test file put on, then `pull` (the test file kept, the three seeded files left out, `cpi_right` `05`), `wipe` (both halves wiped, back in 2.5 s), `push-files` (waited for the file system to mount, then the file back with its own time and writer; the other half had it within ~90 s) and `write-settings` with a reboot; a second pull read `cpi_right` `05` and the file back. Not yet exercised: the sync's pause and `live_board` on the board the host uses, which only a run on the daily board would show.
- **Settings are per half.** HID reaches only the half on USB. The other half saves the CPI, sparkle palette and haptic effects the USB half sends it, so those follow; the rest of its settings are its own, and come back when the app has that half on USB (the run does each half in turn).

## The app's part (step 5)

In qmk-hid-host's `macos/`: `Bootloader.swift` (the logic) and `BootloaderPage.swift` (the page), behind a **Firmware | Bootloader** switch at the top of Build & Flash (`FlashPage.swift`).

- **Before Start:** the firmware build (archived builds with a sidecar, newest first), **Keep settings and files** (on by default), and the tinyuf2 fork (Choose…, kept in the app's defaults as `tinyuf2Repo`, default `~/git/tinyuf2`). The checks: `dfu-util` (Homebrew's), the fork has the board, the firmware repo, the build (a warning below 5.43.0: no wipe of both halves), the host running, and the boards on USB, with the one the host uses marked.
- **Each half in turn:**
  1. Pick the half on USB from the plugged-in mk22s by serial, or **Blank half**. The bench board is picked by default, never the board the host uses. The run file names the half from here on, with `live_board` if the host uses it.
     - Picking the board the host uses brings up a critical alert with a blinking "THIS WILL WIPE THE ACTIVE BOARD" band, a beep, and Cancel as the default button (the user, 2026-12-22: the active board was nearly picked when the bench board wasn't plugged in).
     - A blank half stops if the chip in DFU has the DFU serial of a board the host uses.
  2. The host pulls its settings and files, if Keep is on and it runs firmware.
  3. BOOT and reset, with the split cable in or out. After 10 s with no DFU, the instruction line suggests unplugging it and doing BOOT and reset again.
  4. The wait. The app polls `dfu-util -l` for the chip whose DFU serial matches the half's USB serial (`Dfu.serial(fromUSB:)`). Any other chip in DFU is listed and never written. A blank half takes the only chip in DFU.
  5. The first 32 KB is read: blank, tinyuf2 with its version, or unknown.
  6. `tools/tinyuf2-build.py --json` (built or current) and `tools/firmware-bin.py --json`.
  7. **Write**: one button for a blank half, `ERASE` typed otherwise (the text names the board the host uses when it's that one).
  8. `dfu-util -d 0483:df11 -S <its DFU serial>`: mass erase and tinyuf2, then the firmware, then both read back and compared.
  9. Press reset. The half has to come back on USB running the build's version. A blank half's USB serial is found there by its DFU serial.
  10. **Next Half** or **Finish**.
- **After the halves:**
  1. Split cable in (if it was taken out), then **Ready**.
  2. The host wipes both halves.
  3. It puts back the newest pull's files.
  4. It writes back the settings of the half on USB, mapped by name onto the new build's schema (`wipeRestoreWrites`: same size and format; a wipe resets everything, so a field that moved is written where it is now). Then the half reboots.
  5. Move USB to the other half for its settings, or **Skip**.
- **Failures:**
  - A failure with the half still in DFU (the read, the write, the check) offers **Try Again**, which goes back to waiting for DFU with what was kept.
  - **Cancel** ends the run and its run file.
  - Quitting the app during a run asks first, as a flash does.
- Checked without a board (2026-12-22): the DFU serial formula against both spike chips, `dfu-util -l` parsing, blank/tinyuf2/unknown, and the settings plan, in a scratch build of the app's sources. Not yet run on the board, and the page hasn't been seen: `render` doesn't draw it.

## The spike (2026-12-22, passed)

Done by hand by the user on a new board, both halves factory-new, with `dfu-util` 0.11 and the commands Claude gave. The files are in `~/git/keyboards/qmk_userspace/firmware-history/bootloader-spike/`.

- **Images:** tinyuf2 `0.8.0-816-gd972c72` (the fork's `HEAD`, 15,696 bytes), and firmware 5.41.0 (`34668dfe30+dirty`, 247,380 bytes, crc `1df2f238`) cut from the archived `.uf2`.
- **Into DFU:** BOOT and reset brought up `0483:df11` (ROM DFU 2.2, ver `2200`). Alt 0 is `@Internal Flash /0x08000000/04*016Kg,01*064Kg,07*128Kg`, so 1 MB. The other alts are option bytes, OTP and device feature.
- **What was on it:** the first half's full read-back (1 MB) was all `0xFF`, as a factory-new F407 should be. The ROM said "Device's firmware is corrupt" first, which is how it reports an empty flash, and cleared it.
- **Write and verify:** `-s 0x08000000:mass-erase:force -D tinyuf2.bin`, then `-s 0x08010000 -D fw.bin`. The read-back matched both images. No times taken.
- **Boot:** after reset, both halves started on 5.41.0. A double-tap showed tinyuf2's drive, whose `INFO_UF2.TXT` reads `TinyUF2 Bootloader 0.8.0-816-gd972c72 - tinyusb (0.18.0-309-g2a364ca27)`, `Model: Crazymittens ArcBoard MK22`, `Board-ID: STM32F407-ArcBoard`, `Flash Size: 0x00100000 bytes`. The halves found each other over the split cable (QMK console). The bare boards had no display, so the screen through tinyuf2 is still to be seen.
- **The split cable:** both halves on firmware and talking, then BOOT and reset on the USB half: `0483:df11` came up on USB, tried once. So the ROM picks USB over USART1, PA9 (the split link's pin) doesn't stop USB DFU, and the 12 MHz HSE works: `rom-dfu-flash.md`'s risks 1-3 are answered for this board. A few more tries would show whether it's a race.
- **Serials:** the ROM's DFU serial differs per chip (`377237843335`, `377E37853335`), 12 hex digits made from the STM32 unique id. So the app can tell which half is in DFU, and may be able to match it to the serial the firmware sends since 5.41.0 (`multiple-boards.md`). Not checked: that the two are derived from the same id in a way the app can compute.

## The wipe on the board (2026-12-22)

On the bench board's half `4D004E00…` (the other half is `4C004200…`, the board's two chips; both read left on B12, so "left" and "right" below are only which half had USB), on USB with 5.42.0 and the right still on 5.41.0, the split cable in. Run by Claude with `claude-tools/factory-wipe.swift --serial 4D00` and `KEYBOARD_SERIAL=4D00 keyboard-files.swift` (two mk22s were plugged in, so both tools now pick a board by serial).

- **Settings:** `cpi_right` set from `0x00` to `0x01` and kept over a reboot; after the wipe it read `0x00` again, and no other field changed (the board had only defaults). INFO said "wiped this boot".
- **Time:** the half answered HID again 2 s after the request, the same as a plain reboot (1.5-2 s, the script's polling).
- **Files:** the boot count went from 5 to 1 (formatted), and the three factory files were seeded again. Right after the reboot the file system wasn't mounted yet (`no storage`), and it was within 15 s.
- **The split copy:** a test file put on the half and copied to the other half came back onto the wiped half within 15 s of the wipe. So the first open question below is answered: a wipe of one half isn't a clean slate for the host's files while the other half keeps them. Deleting the file afterwards held on both halves.

**Both halves (5.43.0, 2026-12-22).** On board `4C004200…` (left half on USB), both halves flashed 5.43.0 by the user, the split cable in, with the daily board `4C004100…` also plugged in and left alone (the host's active board; the script's guard). A test file put on and copied to the other half first.

- **Settings:** `cpi_right` touched (`0x05` to `0x04`, kept over a reboot); after the wipe `cpi_right`, `cpi_left` and `cpi_dragscroll` read `0x00`, so this board's earlier CPI settings went too. INFO said wiped for the USB half, and `INFO 1` said the same for the other half 0.5 s after the USB half was back.
- **Files:** boot count 6 to 1; only the three factory files, and the test file didn't come back (checked at 15, 45 and 75 s+). The other half read "copying" for between 45 and 75 s, then "same files": the factory files are seeded on the USB half only, so the wiped other half starts empty and is copied to over the split link at its throttled pace (inferred from the code, not timed).

## Open

- ~~**The split copy after a wipe.**~~ Checked 2026-12-22: the other half's files come back onto a wiped half (above). Decided (the user): wiping one half wipes the other; 5.43.0's wipe takes both over the split link, or neither.
- ~~**What "keep" covers.**~~ Settled in step 4: every file the host wrote (so the user's `layers.json` once the host has written it) and the connected half's settings; the image's seeded files aren't kept.
- **A half that won't answer HID in step 1** (a broken build): nothing can be pulled from it. The app would offer the host's latest settings backup for that half, when it has one.
