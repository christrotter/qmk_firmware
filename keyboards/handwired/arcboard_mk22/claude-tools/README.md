# claude-tools

Helper scripts for Claude to use while working on this board. Nothing here is needed to build or flash; that's `build.sh`.

One job per script, named for what it does. Shared code goes in a `*-lib.sh` file that the scripts source. Add a row here for each new script.

| Script | What it does | Writes to | Exit codes |
|---|---|---|---|
| `app-profile-push.swift` | pushes one app profile to the keyboard over raw HID, as qmk-hid-host will, and prints the ack (`swift claude-tools/app-profile-push.swift --label TEST 'L_DPAD_LEFT=KC_A@RED'`; `--clear`, `--dry-run`; usage in the script). For testing `_APP` before the host sends profiles | the keyboard (raw HID) | 0 applied or staged, 1 bad argument, 2 keyboard not found or send failed, 3 no ack, incomplete or unsupported |
| `bump-version.sh` | bumps `major`, `minor` or `patch` in `VERSION` and prints old -> new; `release.md` says which, and gets the release's entry in the same change | `VERSION` | 0 bumped, 1 bad argument, 2 bad or missing `VERSION` |
| `firmware-baseline.sh` | builds the firmware and saves the binary; run before editing | `.build/` | 0 saved, 2 failed |
| `firmware-compare.sh` | rebuilds and compares with the baseline; run after editing | `.build/` | 0 identical, 1 different, 2 failed |
| `keyboard-files.swift` | reads and writes the host files on the keyboard's spi flash over raw hid, as qmk-hid-host will (`swift claude-tools/keyboard-files.swift info`; `ls`, `meta`, `versions`, `put`, `get`, `rm`, `format --yes`, `sync-fail`; `put` and `get` show on the fins as a sync; usage in the script). For testing the file protocol before the host does it | the keyboard (raw hid); `get` writes a local file | 0 done, 1 bad argument, 2 keyboard not found or send failed, 3 no reply, 4 the keyboard answered an error, 5 read back with the wrong checksum |
| `sync-conflict-test.sh` | checks qmk-hid-host's sync conflict handling: changes one profile's label differently here and on the keyboard, waits for the host to report the conflict, answers it in `sync-decision.json`, and checks the chosen side lands on both (`--keep keyboard\|local\|manual`, manual = answer in the menu-bar app's dialog; `--profile NAME`). Stop the host first; the script says when to start it | `~/Documents/qmk-hid-host/profiles.json` (label put back at the end), the keyboard (raw hid), `sync-decision.json` | 0 passed, 1 bad argument or setup, 2 no conflict reported, 3 decision not applied as expected |
| `make-clock-glyphs.py` | regenerates the slave clock's digits from a vector font, Avenir Next Bold by default (`--height`, `--width`, `--index`); run with qmk's python, which has Pillow (usage in the script) | `keymaps/christrotter/graphics/clock-glyphs.h` | 0 written, 1 failed |

The firmware scripts don't touch the normal build or the `.uf2` files. Their builds leave out the version info (it has a timestamp), so they aren't for flashing. A difference can be harmless, since link-time optimisation can reorder code that only moved.
