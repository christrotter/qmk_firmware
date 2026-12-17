# claude-tools

Helper scripts for Claude to use while working on the pedals. Nothing here is needed to build or flash; that's `build.sh`.

One job per script, named for what it does. Shared code goes in a `*-lib.sh` file that the scripts source. Add a row here for each new script. These started as copies of the mk22's (`../arcboard_mk22/claude-tools/`); a fix to one may apply to the other.

| Script | What it does | Writes to | Exit codes |
|---|---|---|---|
| `bump-version.sh` | bumps `major`, `minor` or `patch` in `VERSION` and prints old -> new; `release.md` says which, and gets the release's entry in the same change | `VERSION` | 0 bumped, 1 bad argument, 2 bad or missing `VERSION` |
| `firmware-baseline.sh` | builds the firmware and saves the binary; run before editing | `.build/` | 0 saved, 2 failed |
| `pedal-layers.swift` | `info`, `names`, `test`, `reset`: speaks `_PEDAL_LAYERS` to the pedals as qmk-hid-host will (1.5.0, `layer_block.c`); `test` writes a block (each pedal a letter, the balls left to the compiled `_QWERTY`, `m` on `_MGMT`'s left toe) | the pedals' eeprom (`test`, `reset`) | 0 done, 1 bad arguments, 2 not found or a send failed, 3 no reply, 4 refused |
| `firmware-compare.sh` | rebuilds and compares with the baseline; run after editing | `.build/` | 0 identical, 1 different, 2 failed |

The firmware scripts don't touch the normal build or the `.uf2` files. Their builds leave out the version info (it has a timestamp) and the handedness write (no `PEDAL_HAND`), so they aren't for flashing. A difference can be harmless, since link-time optimisation can reorder code that only moved.

To push a test profile without the host, the mk22's `claude-tools/app-profile-push.swift` speaks the same protocol, but it waits for an ack, which the pedals never send, and looks for the mk22's product ID. With the host running, focusing an app is simpler.
