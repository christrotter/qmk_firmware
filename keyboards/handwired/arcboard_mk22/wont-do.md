# Won't do

Changes that look worthwhile but that we've decided against, and why. Check here before suggesting or retrying one.

- Add an entry when a change is tried and rejected, or ruled out for a reason that isn't obvious from the code.
- Include what it was, why it looked worth doing, what happened, the reasoning, and what would justify another look.
- Keep what was observed separate from what's guessed.
- If it came from `issues.md`, put that ID in the heading here, then delete the issue's row there.

## Lower the trackball SPI clock to within spec (issue 4)

- **Change:** `PMW33XX_SPI_DIVISOR` 16 → 64 in `config.h` (5.25 MHz → 1.3125 MHz).
- **Why it looked worth doing:** the PMW3360's maximum is 2 MHz (per QMK's driver and `performance.md`; datasheet not rechecked). 64 is also QMK's default, and the fastest divisor within spec: only powers of two are available, and 32 gives 2.625 MHz.
- **What happened (2026-12-01):** flashed to one half, and that half's trackball stopped working completely. It worked again after going back to 16. Tried once each way. The display wasn't checked.
- **Why we won't:** 16 works and has caused no known problem, so being in spec isn't worth losing the trackball.
- **Cause:** unknown. A slower, in-spec clock shouldn't stop the sensor, and a one-off bad sensor init hasn't been ruled out.
- **Not tried:** 32, 64 on the other half, a repeat after a full power-cycle, or looking at the SPI signals.
- **Look again if:** the shared SPI bus (display + sensor) gets flaky, or someone can put a logic analyser on it. Test on the board before keeping any change.

## Guard and throttle the kb_config RPC (issue 1)

- **Change:** in `housekeeping_task_kb`, add an `is_transport_connected()` check and update `last_sync` on every attempt, like `ui_sync_task`. Never applied.
- **Why it looked worth doing:** `last_sync` only updates on success, so with the other half missing it looked like every loop would block on a failed RPC.
- **What happened (2026-12-01):** with the unmodified code, the slave was unplugged for 10 s. The master's `SCANS` jumped to ~11,000 and stayed there. A 20 ms timeout on every loop would cap it at ~50. The first ~2 s after unplugging weren't measured.
- **Why we won't:** `transaction_rpc_exec` already returns false when the link is down, so the extra check is redundant and the retries cost almost nothing.
- **Estimated from the code, not measured:** the link only counts as down after 10 failed scans (~2 s of core's own retries), and this RPC adds at most ~180 ms to that. Updating `last_sync` on failure could also leave the slave's `kb_config` stale for up to 500 ms more after a reconnect.
- **Not tried:** the proposed change itself, or a flaky link. Core and the RPC share the same handshake, and no case was found where only the RPC keeps failing.
- **Look again if:** `SCANS` collapses with the slave missing, QMK's check in `transaction_rpc_exec` changes, or an RPC is found failing while the link is up.

## Raise the split serial speed to 2 Mbaud (`performance.md` item 4)

- **Change:** `SERIAL_USART_SPEED` 1200000 → 2000000 in `config.h`. Applied, then reverted in `5f342ae6c4` (2026-12-01).
- **Why it looked worth doing:** about +500 scans/s. The master makes three serial round-trips per scan, so wire time is a large part of each scan.
- **What happened:** slave-side instability, most visible as RGB lights flickering and random commands firing (the shift/cmd indicators would flicker on).
- **Reported, not rechecked:** another user found 1.5 Mbaud was the highest they could use without issues. Their hardware isn't recorded here.
- **Why we won't:** random commands and flickering aren't worth the scan rate.
- **Cause:** unknown. Baud error is unlikely, as 2 Mbaud divides exactly from the 84 MHz clock. A guess that fits: corrupted bytes being accepted. Master-to-slave syncs such as `PUT_MODS` carry no payload checksum, and the slave applies the mods it receives, which is what the shift/cmd indicators show. Confirmed in the code: parity is enabled, but ChibiOS's serial interrupt handler only flags an error and still queues the byte, and QMK's `serial_usart.c` never reads those flags. Not confirmed: that bytes were actually corrupted.
- **Not tried:** 1.5 Mbaud (estimated at about +200 scans/s, ~18 µs per scan), or looking at the signal.
- **Look again if:** the cable or link hardware changes, the cause is found, or someone can put a scope or logic analyser on the link. Flash both halves, and treat any flicker, stray command, no-link panel or slave reset as a fail. A short clean session isn't enough.

## Draw white LEDs instead of skipping them (issue 3)

- **Change:** stop `set_rgb_range` and `set_rgb_from_layer_stack` skipping hue 0 + sat 0, so white is drawn at its own brightness. Never applied.
- **Why it looked worth doing:** the skip is meant for black/off but also catches `HSV_WHITE`, so the 40 white panel LEDs show the base effect and ignore `PANEL_BRIGHTNESS`. An explicit white or black in a ledmap or range does the same.
- **Why we won't:** the user is fine with the panel following the base effect. The skip is also what lets `___t___` LEDs show it: `layer_stack_color` returns `{0, 0, 0}` when every layer is transparent, so simply removing the check would turn those LEDs black.
- **Performance (estimated, not measured):** the skip saves ~20 µs per RGB frame (~4 of ~3,500 master scans/s), so it isn't the main reason. The base effect has already written those LEDs, and the flush re-encodes every LED regardless.
- **Not tried:** the change itself.
- **Look again if:** the panel's brightness should be independent of the base effect, or a ledmap needs an explicit white or black. Keep transparent LEDs falling through.

## App profiles compiled into the firmware

- **Change:** keep app profiles in a host-side JSON file, but generate them into a C table at build time, so the host only sends an app ID. Proposed 2026-12-07 alongside the host-push design; never built.
- **Why it looked worth doing:** almost no new protocol or split traffic (both halves share the table, only the ID is synced), bad entries caught at build time, and profiles keep working without the host.
- **Why we won't:** every new or changed profile means building and flashing both halves, which the user finds too intrusive. Profiles have to change live from the host.
- **Not tried:** any of it.
- **Look again if:** pushing profiles over raw HID proves unreliable or too slow, or profiles are needed with no host running. Even then, only as a fallback under host-pushed profiles, never as the only way to change one.

## Whole keymap on the host

- **Change:** the keyboard only sends key positions over raw HID, and qmk-hid-host turns them into keystrokes for the focused app, with a QMK keymap as the fallback when the host isn't running. Discussed 2026-12-07; never built.
- **Why it looked worth doing:** no layer limit, and a key could do anything the Mac can (scripts, menu items, snippets), not just send keycodes.
- **Why we won't:** typing would depend on a user-space app. The host would have to reimplement home-row mods, oneshots, layers and key repeat. It needs Accessibility permission or a virtual keyboard driver to type. It breaks at login, FileVault and on other machines, and keys are lost in the gap before the fallback kicks in. Mouse buttons and the automouse have to stay on the keyboard anyway. The host would also see every keystroke.
- **Not tried:** any of it. The design and its problems are in `app-profiles.md`.
- **Look again if:** never as the whole keymap. Forwarding only a few chosen keys to the host ("host actions") is kept as an extension in `app-profiles.md`.

## Different profile settings per computer

- **Change:** profiles backed up to the keyboard carry per-computer overrides, so the same app can behave differently on each Mac. Proposed 2026-12-09 with the keyboard backup idea (`improvements.md`, Host and WLED); never built.
- **Why it looked worth doing:** the keyboard moves between Macs, and each might be used differently.
- **Why we won't:** no real case for it yet (the user, 2026-12-09: YAGNI). It adds a merge layer to the file format, the editor and the sync logic.
- **Not tried:** any of it.
- **Look again if:** a real app needs different controls on different Macs.

## Hold the link-up chime until the solo startup melody ends (issue 29)

- **Change:** in `piezo_task`, while `master_fresh` is set and `is_playing_notes()`, skip the link poll, so the master's solo melody finishes before the link-up duet starts. Proposed 2026-12-10; never applied.
- **Why it looked worth doing:** the startup chime was sometimes cut off, mostly on the master, seen on the board but hard to reproduce. From the code (not reproduced): a master that doesn't reach the slave within `UI_STARTUP_WAIT_MS` plays the melody solo and keeps `master_fresh` set, and if the link comes up while that melody is still playing, the duet's `PLAY_SONG` restarts it (`audio_play_melody` stops the playing note first).
- **Why we won't:** the user doesn't want the solo-then-duet behaviour the fix would give, and is happy with the chime as it is (2026-12-10).
- **Not tried:** the fix, or reproducing the cut-off (boot the master alone, plug in the slave ~1.5 s later). A USB suspend (`suspend_power_down_quantum` stops all notes, master only) wasn't ruled out as the cause.
- **Look again if:** the cut-off chime starts to bother the user, or happens often.

## qmk-hid-host draws the WLED sleep sparkle and streams it over DDP

- **Change:** qmk-hid-host would run the keyboard's `SLEEP_SPARKLE` maths (5 s smoothstep + gamma, the same twinkles per LED) across the whole strip and send the frames to WLED over DDP (UDP 4048, ~42 fps), instead of running a WLED effect. Never built.
- **Why it looked worth doing (2026-12-12):** no WLED effect matches the keyboard's twinkle; this would match it exactly, and WLED's segments wouldn't need saving and restoring around sleep.
- **Why we won't:** the Mac is usually asleep while the keyboard sleeps, so the host can't send frames (the user). The sparkle has to run on WLED itself; it's Twinklefox now.
- **Look again if:** something always awake (not the Mac) can reach WLED, or the sparkle is written as a WLED usermod.
