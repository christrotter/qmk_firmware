# Building

The detail behind `CLAUDE.md`'s Building section, moved out of it on 2026-12-24. The rules there still apply, above all: Claude never flashes.

## Build and checks

- `./build.sh build` lints and compiles in seconds. Run it after every code change. It runs `keymaps/christrotter/build-checks.py` before and after the compile, like a pre-commit hook: each check prints `PASS`, `WARN` or `FAIL`, and a `FAIL` stops the build without archiving it (the root `.uf2` is put back). Before: the factory layers' way out, a `release.md` section for `VERSION`, `VERSION` against the archive, uncommitted changes; then lint; after: size, the settings layout against the last archived build, the split link. Each archived build keeps its `.elf` and a sidecar `<name>.json` (image crc, settings schema, the checks), which the menu-bar app's Build & Flash reads; `./build.sh checks` prints the current build's checks again. Report any `WARN` or `FAIL`.
- Lint must pass: since 5.12.0 a lint failure stops the build.
- The script's `.uf2` outputs (repo root and `~/git/keyboards/qmk_userspace`) are build products; don't edit or commit them.
- The ARM toolchain isn't on `PATH`; it's in `~/Library/Application Support/qmk/bin` (e.g. `arm-none-eabi-size` on `.build/handwired_arcboard_mk22_christrotter.elf` in the repo root).

## The archive

- `./build.sh revert` puts the previous archived build in the root `.uf2`, and `flash` then flashes it without building; `build` returns to the latest; `history` lists the archive (in `~/git/keyboards/qmk_userspace/firmware-history/`). `keep [label]` copies the current build into `firmware-history/known-good/`, which is never pruned, and `restore [name]` puts a known-good build back for `flash` (the newest if no name). Don't revert, restore or delete known-good builds unless asked.

## Saved settings

- **Settings schema** (`keymaps/christrotter/settings_schema.c`): every saved setting is listed there by name, offset, size and format, so a flash can keep or carry them over (`build-and-flash.md`). Its asserts stop the build when QMK or the keymap adds a field that isn't listed. Bump a field's format when the meaning of its bytes changes; a field moved or changed in the user datablock needs a new `EECONFIG_USER_DATA_VERSION` (the build fails without one); the kb word has no version, so add a new field rather than change one. A new field goes on the end of `user_eeprom_t`.
- Say when a change might need `EE_CLR` (on `_MGMT`), in the reply and in its `release.md` entry: anything that changes what's saved or how it's read back, such as `user_eeprom_t` or the kb block's layout, a default that's only written at reset (`eeconfig_init_*`), or the enabled rgb matrix effects (the saved mode is an index into them, so adding or removing one can change which effect a saved mode means). `EE_CLR` resets every saved setting on that half, so say what it costs. If a change needs it, it's major (see `release.md`).
