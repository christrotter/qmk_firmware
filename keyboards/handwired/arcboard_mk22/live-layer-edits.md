# Live layer edits: a saved layer change on both halves in under a second

**Only for firmware before 6.0.0** (2026-12-26). From there on every layer is kept, sent and looked up as [`layer-files.md`](layer-files.md) says.

**Status:** designed 2026-12-18. Phase 0 (no reverting while the files catch up) built as firmware 5.20.1 and checked on the board 2026-12-18 (both halves flashed; no revert on the left after a save). Phase 1's firmware side built as 5.21.0 and checked on the board 2026-12-18 with `claude-tools/layers-live.swift` (both halves flashed: two leds, one on each half, and one key changed at once; the master's resend after a reset of the other half and the drop on a save not yet seen); the host's side (phase 2 below) built in qmk-hid-host and checked on the board 2026-12-18 (saves on both halves under a second; two quick saves and a save with a key held worked; unplugged mid-copy, the files brought it back in ~7 s). Spans this firmware and `~/git/qmk-hid-host` (the host and the menu-bar app). Builds on [`layers-on-keyboard.md`](layers-on-keyboard.md) (the layer file, `layers.bin` format 2) and [`layers-overlay.md`](layers-overlay.md) (`layers.bin`'s entries, `_LAYERS`). Borrows the app profile push's shape ([`app-profiles.md`](app-profiles.md): begin, entries, commit, ack; the slave's leds over RPCs).

## Why

A base layer change saved in the menu-bar app reaches the half with USB in ~7 s and the other half in 40-54 s (the user, 2026-12-18: three saves of two key leds, timed on each half). The user wants it under a second on both halves.

Where the time goes (the host log and the firmware's settings; the copy rate is measured as slower than the ~1 KB/s in [`keyboard-files.md`](keyboard-files.md)):

| Step | Time |
|---|---|
| the host notices the saved `layers.json` (500 ms check, then 1.5 s with no change) | ~2 s |
| the host pushes `layers.json` (~13.7 KB) | ~2 s |
| the host builds `layers.bin` (every cell, ~6.3 KB) and writes it | ~3 s |
| **the half with USB uses the new layers** | **~7 s** |
| the half waits for the host to go quiet (`STORAGE_SPLIT_SETTLE_MS`) | 2 s |
| the copy to the other half: `layers.json`, then `layers.bin`, two split RPCs per 22 bytes, `STORAGE_SPLIT_RPC_MS` apart | ~30-45 s |
| **the other half's leds change** | **40-54 s** |

The files are the right way to keep the layers: they survive a power cut, go with the keyboard to another Mac, and keep both halves the same. They are the wrong way to show an edit: the time is in the sizes and the copy, and making the copy faster costs scans (qmk-hid-host issue 41: the scan rate drops to ~500 after a save, most likely from this copy). So the edit is shown one way and kept the other.

## The idea

On a save, the host sends the changed cells to the keyboard straight away as live edits, in `layers.bin`'s own entry format. The master applies them over its layers at once (keys once every key is up, as a new `layers.bin` is) and sends the led cells to the other half over the split link. The files are still written and copied as now, in the background. Each half drops a live edit once it has applied a `layers.bin` that has the change in it.

Target: under 500 ms from Save to both halves (estimated: up to 100 ms for the host to notice, ~10 ms for the packets, one main loop pass, a few RPCs).

## Phase 0: no reverting while the files catch up (firmware 5.20.1, built)

A format 2 `layers.bin` is used only while `layers.json`'s crc matches the one in its header, and a change to either file reloads it. A save changes both, and they arrive one after the other, so in between each half found its file stale and went back to the compiled layers: every earlier change went away for ~15-20 s on the other half (seen 2026-12-18: an encoder ring set to cyan turned green, then the saved layers came), and probably for ~3 s on the half with USB, keys included (not seen). Now a half keeps the file it's using when the new one is stale, until the pair matches (`layers_overlay.c`'s `live_in_use`); no file, a damaged one, other firmware, a refused one and safe start still go back to the compiled layers, so `LAYERS_RESET` works as before. `LAYERS_INFO` still says `stale`, so the host still resends a `layers.bin` it lost. The copy order no longer matters.

Live edits need this: without it, the background copy would undo a live edit on the other half for those seconds, and the user would see the change, then the old layers, then the change again. The rule is the one live edits drop by (below): what a half shows only moves forward.

## Phase 1: live edits (firmware and host)

### Raw HID: `_LAYERS` (`0x10`) requests 3-5

A batch is one save's changed cells. Like the profile push: begin, entries, commit, then an ack. Each packet is `[source 2][0x10][request][id 2][...]`, as the other `_LAYERS` requests; the reply echoes the request and id.

| Request (`data[3]`) | Host to keyboard | Reply |
|---|---|---|
| `0x03` `LIVE_BEGIN` | `[6]` batch (1-255; with the target, which batch it is), `[7-10]` target: the crc-32 of the `layers.json` the cells are from (the host's file, which it's about to push), `[11-14]` base: the crc-32 of the `layers.json` it compared that with (the one the keyboard's `layers.bin` is from), `[15-18]` the keyboard's layout id, `[19]` cell count (1-64) | `[6]` result, `[7]` batch |
| `0x04` `LIVE_ENTRIES` | `[6]` batch, `[7]` the first cell's index, `[8-31]` up to 4 cells of 6 bytes, as `layers.bin`'s (`layer kind index sub value value`) | none |
| `0x05` `LIVE_COMMIT` | `[6]` batch | `[6]` result, `[7]` batch |

Results: 0 ok (applied, or waiting for keys up), 1 full (the batch is over 64 cells, or the table has no room: send it as files only), 2 bad (cells missing, a cell this firmware hasn't got, or no begin for that batch), 3 refused (it would leave no way out, or safe start is on), 4 other firmware (the layout id).

The checks are a `layers.bin`'s: the layout id, each cell through `take_entry`, the way out. A batch is applied whole or not at all. The ack is the commit's reply; the host resends the whole batch up to 3 times, as the pusher does. A begin for a batch the keyboard already holds (the same number and target: the ack was lost) is taken, and its commit only acks it.

A cell going back to the factory layers is sent with its factory value, as format 2 does: a live edit never means "transparent to the file"; it is the cell's new value.

### Keyboard

- **The table.** Both halves keep the live batches in RAM, at most `LAYERS_LIVE_MAX_BATCHES` (4) of up to `LAYERS_LIVE_MAX_ENTRIES` (64) cells in all, each batch with its number, target and base crcs. A batch is written into `live` itself (`take_entry`), so the lookups (`layers_overlay_keycode`, `_colour`, ...) cost nothing more per frame; the table is kept to write them again over each new file and to know when to drop them. RAM: ~0.7 KB with the other half's rpc queue (57 KB left for the heap after).
- **The master** writes a committed batch over `live` on the main loop once every key is up (the rule a new file already follows, so a held key can't come back up as another keycode), resends `_WLED` (a layer colour may have changed), and counts it in `layers_overlay_generation`, so the screens redraw a label. The other half writes its batches at once.
- **To the other half:** the led-side cells (kinds 2, 3, 5, 6 and 7; keys are the master's alone), 3 at a time with the batch's number, target and base, over `RPC_ID_USER_FW_SYNC` as a 30-byte rpc (`layers_live_rpc_t`), which `firmware.c`'s handler tells from its 26-byte identity swap by size and hands to `layers_overlay_rpc`. A new rpc wasn't possible: qmk's 32 split transactions are all taken (2 matrix, 3 encoder, sync timer, 2 layer, led state, mods, rgb matrix, wpm, 3 pointing, watchdog, haptic, activity, 4 rpc, and this keyboard's 10), which is why `rom_link.c` rides on the same rpc. Sent on commit, and again every `LAYERS_LIVE_SYNC_MS` (2 s) while the other half hasn't answered with a file that has it, in case it restarted. The other half queues each rpc (8 deep; the serial thread only copies) and takes a batch once it has every cell; it never takes a batch it holds, one whose target its file in use was built from, or one it lately dropped as in its file (the last 4 targets), so a resend crossing its own drop doesn't bring back older cells. Its reply (`layers_live_reply_t`) is the crc of the `layers.json` its `layers.bin` in use was built from. An older half ignores the rpc's size; the split fingerprint changes, so flash both.
- **Dropping a batch:** each half writes its batches over `live` again, oldest first, every time it swaps in a new file, so what it shows only moves forward. When it applies a `layers.bin` built from a batch's target, it drops that batch and every older one (their cells are in the file). One built from a batch's base is the older file still arriving (the host's `layers.json` lands ~3 s before its `layers.bin`, and the copy to the other half takes ~40 s): the batches stay. Any other (a reset, a merge, another save the host sent as files only) drops them all and the file wins; so does a swap to no file (`LAYERS_RESET`), and a power cycle (RAM). The master also keeps a batch until the other half's reply names its target or a newer one, so its resend can still repair the other half; a batch with no led cells needs no answer. To make room for a new batch the master drops the oldest ones its own file already has, even if the other half hasn't answered yet; the other half, with no room, drops its oldest.
- **Status:** `LAYERS_INFO` adds the number of batches held (byte 15), the newest one's number (16), and the crc of the `layers.json` the file in use was built from (17-20; 0 for none or format 1), so the host knows the base for its next batch and can show "live, waiting for the files".
- **`_IDENT`:** the layers byte becomes 5 (live edits). The host sends live edits only to a keyboard with 5.
- **Not checked again:** a batch's way out is checked when it's committed, over the layers then in use; when a new file comes, the batches still held go back over it without a second check. A file that would lock the keyboard out is refused on its own.

Estimated scans: ~0 (a few HID packets and RPCs per save, and one 4-RPC resend every 2 s while a batch is held, ~1.4 ms each 2 s); the copy's cost is unchanged by this phase (phase 2 is the one that cuts it).

### Host (qmk-hid-host)

- **Noticing a save sooner:** the sync worker checks this Mac's `layers.json` (`HomeBase::layers_path`) every 100 ms instead of 500 ms. A `stat` per check; or an FSEvents watch, if the 100 ms check isn't enough. The file sync keeps its 1.5 s settle: live edits don't wait for it.
- **The cells:** `layers::compile_layers` on the new file and on the last one the keyboard has taken (what `layers.bin` was built from, kept from `layers_task`), and the batch is the entries that differ, with the new file's crc as its target and the old one's as its base (`LAYERS_INFO` bytes 17-20 say which the keyboard has). Over `LAYERS_LIVE_MAX_ENTRIES` (64: a big paste, a reset in the app), no live edit: the files carry it as now. Cells that don't compile are left out, as for `layers.bin`.
- **When not to send:** away without the keyboard, while the keyboard's changes are held at home base (`incoming`, when saves wait anyway), and to a keyboard whose layers byte is under 5.
- **Through `request()`** with its own policy (250 ms, 3 tries), on the sync worker's thread between passes, as `FirmwareSync` is, so it never lands mid-file.
- `layers-status.json` adds `live` (batches waiting, the newest batch's number, the last ack's time), and the bar on the Keyboard tab says "on the keyboard now; saving to its flash" until the files catch up.
- Tests: the batch from two files (changed cells only, the target crc, the cap), the packets, the resend.

### Edge cases

| Case | What happens |
|---|---|
| unplugged before the files land | the master's batches are gone with its RAM; on reconnect the sync pushes the changed `layers.json` as today, and the layers come back with the files (~7 s); the other half's batches go with its power too |
| two saves within a second | two batches, the newer on top; each is dropped when a `layers.bin` with its crc (or a later one) is applied |
| the other half restarts mid-copy | the master's 2 s resend brings its batches back |
| a big save (files only), then a small one before its `layers.bin` lands | the small batch's base is the big save's `layers.json`, so that `layers.bin` arriving keeps it; its own drops it |
| a key held during the save | the master waits for every key to be up, as for a file |
| the host stops before the files are written | the batches stay until a power cycle; the next host on connect pushes the file, and the matching `layers.bin` drops them |
| another Mac's save while batches are held | its `layers.bin` names a crc no batch has: every batch is dropped, the file wins |
| the pedals | not part of this: the pedals' block is ~120 bytes and written in ~50 ms already |

## Phase 2: a smaller `layers.bin` (firmware and host; built as 5.22.0, the phases list's 3)

Phase 1 hides the copy; it doesn't make it cheaper, and the scan dip (issue 41) stays. Format 2 has every cell (1,053, ~6.3 KB) so it can't depend on the compiled layers; the factory layers are on the flash now (`layers-factory.json`), and the compiled layers are built from the same file, so a format 3 can carry only the cells that differ from the compiled layers, as format 1 did, plus the factory file's crc so it's never used over another build's layers. A typical file goes from ~6.3 KB to well under 1 KB. Estimated: the copy goes from ~30-45 s to ~15-25 s (`layers.json` is most of it), and the dip after a save is that much shorter (latency only, no change at idle).

Further, only if the dip still matters: not copying `layers.json` to the other half until it's settled for a minute (the other half needs it only if it becomes the one with USB), or keeping no older versions of `layers.bin` (it is built from `layers.json` anyway). Both change `storage_replicate.c`'s rules and need their own look.

## Phases

0. **Firmware:** no reverting while the files catch up. Built (5.20.1). Check on the board: flash both halves, save a led change on each half's keys, and watch the other half through the whole copy: it should go straight from the old layers to the new ones.
1. **Firmware:** the live table, `_LAYERS` 3-5, the rpc, `_IDENT` layers 5. Built (5.21.0). Check on the board with `claude-tools/layers-live.swift` before the host sends any: flash both halves, then `swift claude-tools/layers-live.swift 0.led.0=RED 0.led.40=RED 0.key.1=KC_B` (a led on each half and one key, on the base layer): the leds change on both halves within a second, the key types `b`, and `--info` says 1 batch; the master's resend every 2 s keeps the other half's led if that half is reset; a save in the app (a new `layers.bin` with another crc) drops the batch and the board shows the saved layers.
2. **Host:** the 100 ms check, the batch, the policy, the status. Check: Save to both halves under a second, by eye and against the host's debug log; then unplug mid-copy, two quick saves, a held key.
3. **Firmware and host:** `layers.bin` format 3 (phase 2 above). Built (firmware 5.22.0, `_IDENT` layers 6; the host's `compile_layers` with `sparse`, the live edits still compared over every cell, since a cell back to its factory value is missing from a format 3 file). Checked on the board 2026-12-18: the layers the same after flashing, `layers.bin` of 2 cells then 0 (against 1,053), live edits as before. `SCANS` through a save (the user): before, a low of ~483 then ~2,700 while copying; after, the same, back to normal after ~40 s. So the dip isn't `layers.bin`'s: it's `layers.json`'s push and copy (13.7 KB), which this phase doesn't change (issue 41).
