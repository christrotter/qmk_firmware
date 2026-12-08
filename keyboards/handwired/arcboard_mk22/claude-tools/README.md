# claude-tools

Helper scripts for Claude to use while working on this board. Nothing here is needed to build or flash; that's `build.sh`.

One job per script, named for what it does. Shared code goes in a `*-lib.sh` file that the scripts source. Add a row here for each new script.

| Script | What it does | Writes to | Exit codes |
|---|---|---|---|
| `bump-version.sh` | bumps `major`, `minor` or `patch` in `VERSION` and prints old -> new; `release.md` says which, and gets the release's entry in the same change | `VERSION` | 0 bumped, 1 bad argument, 2 bad or missing `VERSION` |
| `firmware-baseline.sh` | builds the firmware and saves the binary; run before editing | `.build/` | 0 saved, 2 failed |
| `firmware-compare.sh` | rebuilds and compares with the baseline; run after editing | `.build/` | 0 identical, 1 different, 2 failed |
| `make-clock-glyphs.py` | regenerates the slave clock's digits from a vector font, Avenir Next Bold by default (`--height`, `--width`, `--index`); run with qmk's python, which has Pillow (usage in the script) | `keymaps/christrotter/graphics/clock-glyphs.h` | 0 written, 1 failed |

The firmware scripts don't touch the normal build or the `.uf2` files. Their builds leave out the version info (it has a timestamp), so they aren't for flashing. A difference can be harmless, since link-time optimisation can reorder code that only moved.
