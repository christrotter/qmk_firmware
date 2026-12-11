# Releases

Firmware versions for the pedals, newest first. The version is in `VERSION`; `build.sh` puts it in each archived build's name. The pedals have no display, so the firmware itself doesn't show it.

1.0.0 was worked out afterwards from git history on 2026-12-11. Each version is a range of commits ending at the commit named, so any of them can be tagged later (as `pedals2-v<version>`, since this fork already carries upstream tags like `v4.0`).

## What the numbers mean

As on the mk22, semver is judged by what else has to change for the new firmware to work:

- **major**: something outside this firmware has to change in step: qmk-hid-host or the mk22 (an existing HID packet changes meaning), the wiring, or saved EEPROM settings get reset or read differently.
- **minor**: a new feature, or a visible change in behaviour, that works with the current host, mk22, hardware and saved settings. A new HID packet the old host ignores is minor.
- **patch**: bug fixes, tuning values, cosmetic tweaks.
- no version: docs, tooling and `claude-tools/` changes that don't change the firmware.

Two flags are separate from the number:

- **both halves**: a synced struct, RPC or serial setting changed, so a half on the older version won't talk to the new one. Flash both (each with its own hand's firmware).
- **host**: needs a qmk-hid-host update to get the feature. Breaking host changes are major; this flag on a minor means the feature just doesn't show up until the host is updated.

To cut a release: `claude-tools/bump-version.sh major|minor|patch`, add its section here, commit both with the change.

## Summary

| Version | Date | Last commit | Kind | Both halves | Host | Headline |
|---|---|---|---|---|---|---|
| 1.1.0 | 2026-12-11 | app profiles | minor | yes | yes | `_APP` takes the focused app's pedal slots from the host's profile push, replacing `_FUSION`; the mk22's `KC_PD_LAYER` and the `_MGMT` rect key work again; the firmware builds again |
| 1.0.0 | 2026-11-23 | 02920c5bde | | | | the pedals as they were before this file: `_SCROLL`, `_MOUSE`, `_FUSION`, `_MGMT`, `_FUSION` picked by the host's app IDs |

## 1.1.0 (2026-12-11)

- **App profiles:** a new `_APP` layer, layer 1, just above the base, filled from the pedal slots (`PEDAL_*`, `0xE0`–`0xE7`) of the profile qmk-hid-host pushes on each app switch (`app_profile.c`; readme "App profiles"). The ring and indicators show the profile's colour. The pedals never reply to the host.
- **`_FUSION` removed,** with the host's `_APPSENSE` app IDs it relied on, which the host no longer sends (issue 2). Fusion's old pedal layer is in qmk-hid-host's `dist/profiles.json`; copy its `PEDAL_*` slots into the installed `profiles.json`, or set them in the App Profiles editor. `_MOUSE` moves from layer 1 to 2; `_MGMT` stays 3. The trackball's flick up, which picked `_FUSION`, does nothing.
- **Layer changes keep `_APP`:** the ball pedals, flicks and `KC_PD_LAYER` go through `pedal_layer_move()`; the ball pedals cycle `_SCROLL` → `_MOUSE` → `_MGMT`.
- **Fixes:** the mk22's `KC_PD_LAYER` (`0xBA`) cycles the pedal layer again (issue 3); `KC_KB_RECT` is sent as `_LAYER` / `_TOGGLE_KB_RECT`, which the mk22 reads (issue 4); the right half's bootmagic key is its left pedal (issue 9); `keyboard.json` passes lint, so the firmware builds (issue 1).
- **Per-half firmware:** `build.sh` builds both halves with `PEDAL_HAND` and flashes one at a time (`flash left|right`), archiving pairs.
- **Both halves:** new split RPC (`RPC_ID_USER_APP_SYNC`). **Host:** pedal slots need qmk-hid-host's `PEDAL_SLOTS` and `MS_*` keycodes (2026-12-11); with an older host the pedals still follow the profile's colour, with no pedal slots.
- **EEPROM:** no `EE_CLR` needed. Nothing saved changes; the layers aren't saved, and the RGB effects are the same.
- **Check on the pedals:** issues 2, 3, 4 and 9 list what to try. Try the app switch with USB on each foot, since the slave's ring colour comes over the new RPC.
