# Board templates, replacing "factory"

A keyboard's defaults become a **template**: a versioned board definition kept in the repo, holding the whole config (every layer, the custom keycodes and every colour). A **board**, the config a keyboard actually runs, is created from a template and remembers which template and version it came from. When the template gets a new version, the board can take it in with **Pull Latest Template**. "Factory" is renamed "template" everywhere, and Use Factory becomes **Use Default**. The user's design (2026-12-19, `improvements.md`'s Ideas); to be built in a later session.

**Status:** designed 2026-12-19. Phases 0 to 3 built 2026-12-19 (qmk-hid-host and this repo, firmware 5.27.2), flashed and checked by the user 2026-12-19 (the board looks the same; Release looks good). Phase 4 redesigned with the user 2026-12-19 (Upgrade in the devices list) and built the same day (qmk-hid-host only); the user upgraded the board from 1.0.0 to 1.1.0 with it 2026-12-19. The user's decisions are marked **(decided)**; on 2026-12-19 the user took every open question's recommendation, so they're decided too.

## Why

- "Factory" means three things today, and none of them can be edited as such:
  - `layers-factory.json`: the layers compiled into the keyboard's image, written to its flash by `layers_seed.c` and pulled by the host. The change dots, Use Factory and Reset Layer compare against it; `LAYERS_RESET` on `_MGMT` goes back to it.
  - the repo's `layers.json`: what `gen-layers.py` builds the image from. At home base it's also this Mac's working copy (`HomeBase.layersFile`), so the defaults and the user's edits are the same file, and "making the current layers the factory defaults is commit, build, flash".
  - C headers that act as hidden layers: `config.h`'s encoder colours (`LEFT_RING_COLOUR` ... and each encoder's turn colours, used when no layer sets one) and `keymap.h`'s colour names (`TOG_NAV CHART`, `SPACE GREEN`).
- The board view now shows inherited colours (qmk-hid-host `b9f6189`). That made the `config.h` colours visible as a layer under the bottom one that no editor reaches.

## Goals (the user's, 2026-12-19)

1. **A template is a board definition of its own (decided).** A board is created from a template. Templates are versioned; a board made from an older version can bring the newer one in with a **Pull Latest Template** button.
2. **Templates live in the repo, in a `board-templates/` folder (decided)**, each with its own semver version and changelog. Two files per template is fine if it makes more sense.
3. **Editing a template is a no-functionality mode (decided).** The keyboard keeps working as it is, but nothing is changed on it while a template is open. In Settings the template is picked like a device, e.g. "arcboard mk22 (template)".
4. **Every colour is part of the template (decided):** layer colours, key and encoder leds, the encoders' defaults and the colour names. (The user: eventually this could become a separate template of its own.)
5. **Use Default, Reset Layer and the change dots stay (decided),** comparing against the board's template. Use Factory is renamed Use Default.
6. **Pulling in a new template version changes the defaults with it (decided).**
7. **QMK's layer inheritance is unchanged (decided).** QWERTY's colours are the base; the other base layers and app profiles show them dimmed where they inherit, bright where they set their own, and layers above that again show the inherited colour dimmed.

## Design (proposed)

### Files

```
board-templates/
  arcboard-mk22/
    template.json     the template: what layers.json is today, plus colours, minus homeBase
    CHANGELOG.md      one section per version, newest first
```

`template.json`:

```json
{
  "format": 1,
  "id": "arcboard-mk22",
  "name": "arcboard mk22",
  "version": "1.0.0",
  "device": "arcboard_mk22",
  "layers": [ ... ],
  "keycodes": { ... },
  "colours": {
    "names": {"TOG_NAV": "CHART", "SPACE": "GREEN", "...": "..."},
    "encoders": {
      "L_TOP_LOWER": {"still": "ORANGE", "up": "WHITE", "down": "RED"},
      "...": {}
    }
  }
}
```

- `layers` and `keycodes` are today's `layers.json` sections unchanged, so `layer_file.rs`, `LayerFile.swift` and `gen-layers.py` keep reading them as they do.
- `colours.encoders` replaces `config.h`'s `LEFT_RING_COLOUR`, `LEFT_ENC1_UP_COLOUR` ..., keyed by the device definition's slot names (`devices/arcboard_mk22.json`). `colours.names` replaces `keymap.h`'s colour `#define`s. QMK's own names (`HSV_*` in `color.h`) stay QMK's.
- `device` names the qmk-hid-host device definition the template is drawn with.

A **board** is the `layers.json` the keyboard and the Macs already sync, with one new field: `"template": {"id": "arcboard-mk22", "version": "1.0.0"}`. It stays a full copy (every cell, see "Open questions"), so the keyboard and the host read it as they do now.

### What compares with what

| Today | After |
|---|---|
| `layers-factory.json` (the image's layers) | the board's template at the board's version, as the keyboard got it from its image (same file and job, its contents the template's) |
| Use Factory | Use Default: back to the template's cell |
| Reset Layer | the same, against the template |
| the change dots | the same, against the template |
| `factory_merge` (a new factory file merged in, the current file winning) | Pull Latest Template (below) |
| `LAYERS_RESET` on `_MGMT` | back to the template, as now |

### Upgrade (replaces Pull Latest Template; the user, 2026-12-19)

The board's template and version are shown where its device is: Settings' Host devices list gets two more columns, **Template** and **Version**, for each keyboard (the pedals' layers are the keyboard's, so a pedal row has none). Next to them, **Upgrade…** when the repo has a newer version than the board's.

- **The versions** come from git history (decided): every commit where `template.json`'s `version` changed is that version, so the base (the board's version) and any target are `git show <commit>:…/template.json`. Upgrading needs the repo, so it's offered at home base; away, the columns show and Upgrade doesn't.
- **Upgrade…** lets the person pick a version, newest first (the default), with each version's changelog section. Then it merges per cell, three ways, as `factory_merge` does today: base the board's version, theirs the picked version, mine the board.
- **The list (decided: only clashes):** a cell the board still has at the old default takes the new one by itself, and these are shown as a list to read. A cell both the person and the template changed gets **Yes** (take the template's) / **No** (keep mine) buttons, one per cell, so nothing of the person's is overwritten without a click. Apply writes the board, `template.version` moves to the picked one, and the cells taken are marked on the board, as Bring Them In's are meant to be (the Ideas row). One undo.
- A major version (layers added, removed or reordered) can't merge per cell: a layer that's gone or new is listed as such, and the rest merges as above.

**A flash changes only the firmware (decided).** Today a new image's factory file is merged into the board on its own (`factory_merge`, the host). From phase 4 it isn't: the board keeps its version, the devices list says the image is built from a newer template than the board (its `layers-factory.json`'s `template`), and Upgrade is how the board takes it. So the change dots, Use Default and Reset Layer compare with the template **at the board's version** (git, the repo's), falling back to the keyboard's `layers-factory.json` when the versions match or there's no repo.

### Editing a template

- Settings' Keyboard row lists each template as well as the devices: "arcboard mk22 (template 1.0.0)".
- With a template picked, the Keyboard and Keycodes tabs show and edit the template instead of the board. A band across the window says so: "Editing the template arcboard mk22 1.0.0. The keyboard isn't changed."
- Nothing reaches the keyboard: Save writes `template.json`, never `layers.json`, so there are no live edits, no `layers.bin` and no layer sync. The host carries on: profiles, AppSense, the relay and WLED are untouched (decided: the keyboard operates as-is).
- The change dots compare against the template's last released version, so a template's unreleased edits are visible.
- **Release** (in the template's bar): asks for the next version (major, minor or patch; see "Open questions") and a changelog line, writes both, and the commit is the person's. Until a template is released, a board can't pull its edits.
- Build & Flash builds the image from the template (`gen-layers.py` reads `template.json`), so the image's `layers-factory.json` is the template at the version built.

### Creating a board

- **Adding a device asks (decided: in Settings' Host devices list only):** adding a keyboard row there pops up the template to make its board from and the version, the latest by default. The board is then seeded from that version (written as the keyboard's `layers.json` once it connects, as `layers_seed.c` seeds from the factory file today), with its `template`.
- A keyboard whose `layers.json` has no `template` (every board before 5.27.2) shows "unknown" in the columns until it's given one; Upgrade… then asks which version it was made from, suggesting the one whose layers match its factory file.
- `_MGMT`'s `LAYERS_RESET` still seeds from the image's factory file.

### Firmware

- `gen-layers.py` reads `board-templates/<id>/template.json` instead of the keymap's `layers.json`, and writes `colours.encoders` into `layers.c` as an encoder default table, which `encoder_leds.c`'s `enc_colours` reads instead of `config.h`'s defines. `colours.names` become `#define`s in a generated header, as `factory_keycodes.h` is today.
- `layers-factory.json` carries `id` and `version`, so the host knows which template version a keyboard's image has.
- Over `layers.bin` the template's encoder defaults could also be changed without flashing (a keycode-section-like part). Not needed for the first version: a template change is a build anyway.

## Phases

0. **Rename (app only):** Use Factory → Use Default, "factory" → "template" or "default" in every string, tooltip and doc the person reads. No file or protocol changes. Small; can go first.
1. **The template file (firmware repo, host, app):** `board-templates/arcboard-mk22/template.json` from today's `layers.json` (version 1.0.0) and a `CHANGELOG.md`. `gen-layers.py` reads it. `layers-factory.json` carries `id` and `version`; the board's `layers.json` gets `template`. The repo's keymap `layers.json` stops being the defaults, so at home base the working copy and the template are two files at last.
2. **Colours into the template (firmware 5.x, host, app):** `colours.encoders` and `colours.names`, generated into the image; `config.h`'s encoder colour defines and `keymap.h`'s colour names removed; `LedColours` (the app) reads the template instead of the headers. Check on the board that every encoder and key looks the same before and after.
3. **Editing a template (app):** the Settings entry, the no-functionality mode and its band, Save to `template.json`, Release with version and changelog.
4. **Upgrade and new devices (host, app; redesigned with the user 2026-12-19):** Template and Version columns and Upgrade… in Settings' Host devices list, the versions from git history, the three-way merge with Yes / No for each clash (`factory_merge` generalised), the marks; a flash no longer merges by itself; the dots against the board's version; adding a device asks for a template and version.

## Built (phases 0 and 1, 2026-12-19)

- Phase 0: the menu-bar app says "template" where it said "factory" (the bar, the board's tooltips, the Keycodes tab, Build & Flash's preflight), and Use Factory is **Use Default** (the key editor, the Keycodes tab's popover, its undo name). The code keeps its `factory` names, and the files theirs (`layers-factory.json`, question 6).
- Phase 1: `board-templates/arcboard-mk22/template.json` (1.0.0: the keymap's `layers.json` as committed at `91acbc0601`, without `homeBase`) and `CHANGELOG.md`. `gen-layers.py` reads the template (checked: `format` 1, `id` its folder's name, `name`, `device`, a semver `version`, then the layers and keycodes as before), and compiles in, as `layers-factory.json`, the template as a board holds it (`--factory`: `version` 1, `template`, the layers and keycodes, canonically formatted); `build.sh` archives that as `<build>.layers.json`; `build-checks.py`'s lockout check reads the template. `--format` formats the template, `--format-board [path]` a board. The generated code is the same apart from its comments.
- A board records `"template": {"id", "version"}` after `version` (gen-layers.py, qmk-hid-host's `layer_file.rs` and `LayerFile.swift` all write it so, checked byte for byte on the board and the factory file). The keymap's `layers.json` has it by hand. qmk-hid-host's `factory_merge` takes a new factory file's `template` over the board's, since the layers it merges in are that version's.
- The app compares with the repo's template when no keyboard has given its `layers-factory.json` (`FirmwareRepo.templateFile`); qmk-hid-host's tests that check the firmware against its factory layers read the template.

## Built (phase 2, 2026-12-19, firmware 5.27.2)

- `template.json`'s `colours`: `names` (in the editor's order, each another colour's name, `[h, s]` or `[h, s, v]`) are `keymap.h`'s old colour `#define`s, generated into `template_colours.h`, which `keymap.h` includes; `encoders`, by slot (`L_TOP_LOWER` ... `R_RING`), each `{"still", "up", "down"}` a colour name or `[h, s]` (white is `[0, 0]`), are `config.h`'s old `LEFT_ENC1_COLOUR` ... `RIGHT_RING_DOWN_COLOUR` (removed), generated into `layers.c`'s `encoder_default_colours`, which `encoder_leds.c` reads. `gen-layers.py` checks both. The numbers came out the same as `config.h`'s, and `layer-names.json`'s colours are unchanged.
- `layer-names.json` gains `encoders`, `[{"slot", "still", "up", "down"}]` as `[h, s, v]`, in the encoders' order, so a Mac without the repo knows the defaults: the app's board falls back to it (`LedColours.encoderDefault`); at home base `LedColours(repo:)` reads the repo's generated `layer-names.json`. The renders came out pixel for pixel the same.
- The keyboard's own colour names (`arcboard_mk22.h`'s `RED` ... `BLACK`) and QMK's stay in their headers: they're the keyboard's palette, not the template's.
- The template stays 1.0.0: no keyboard had run it, and the values didn't change.

## Built (phase 3, 2026-12-19, qmk-hid-host only)

- Settings' Keyboard row lists the repo's templates, "arcboard mk22 (template 1.0.0)". While one is picked, an orange band under the window's top says "Editing the template arcboard mk22 1.0.0. The keyboard isn't changed.", the Keyboard tab lists only the base layers (no app profiles: they're the board's), and it and the Keycodes tab show and save `template.json`. The home base questions and the keyboard's status wait; the bar says how many changes there are since the template's last commit.
- The change dots, Use Default and Reset Layer compare with the template as last committed (`git show HEAD:`), so its unreleased edits show; after a commit they're gone.
- The app writes the template as `gen-layers.py --format` does, its `colours` kept as the file has them (the app doesn't edit colours yet).
- **Release** in the bar: Patch / Minor / Major (suggested from the change: major for layers added, removed or reordered, minor for keys or keycodes, patch for leds, colours and labels), a changelog line, and Release x.y.z, which writes the version into `template.json` and a section at the top of `CHANGELOG.md`. The commit is the person's; Release waits for it before the next one.

## Built (phase 4, 2026-12-19, qmk-hid-host only)

- Settings' Host devices list: a keyboard row (its name a keyboard definition's id, or given a template) shows the board's template and version ("arcboard mk22 1.0.0", from this Mac's `layers.json`; "version unknown" without one; "(asked for x)" when the row asked for another), its tooltip the version the keyboard's image was built from. **Upgrade…** shows when the repo's history has a newer version, "Upgrade to x…" (glowing) when the row asked for one newer than the board's.
- The versions come from git (`BoardTemplates.versions`: `git log` of `template.json`, each version the oldest commit that has it, cached per HEAD). Upgrade… is a popover: From (the board's version; picked, with the one matching best suggested, for a board with no `template`), To (newest, or the one asked for), each version's changelog section, the cells that take the new default by themselves listed, and a Yes / No per clash (`TemplateMerge`, the host's `factory_merge` three ways per cell, keycodes one at a time). Apply needs every clash answered, writes the board through `LayerFile.write` with `template.version` the new one, and is one undo in the Settings tab. The host then syncs it and puts it on the keyboard as any save.
- A version that adds, removes or reorders layers isn't upgraded here: the popover says so and points at flashing a build of it.
- **A flash changes only the firmware:** the host's `factory_merge` runs only when the new `layers-factory.json` has no `template` or its layer list differs from the board's (`layer_file::factory_merges`, tested); otherwise it logs `layers: a new factory file (template x); the board keeps its own version: Upgrade in Settings takes it`.
- The change dots, Use Default and Reset Layer, and the Keycodes tab's dots, compare with the template at the board's version (`BoardTemplates.boardDefaults`), falling back to the keyboard's `layers-factory.json`, then the repo's template.
- Add Device asks for the new row's template and version (newest by default, or None for pedals and devices without one), kept in its config entry as `"template": {"id", "version"}`.
- The keys an upgrade brought in are marked on the Keyboard tab's board with an orange diamond (a hollow square in the 8-bit looks; the change dot is the other corner), each while it keeps the value it came in with: `board-marks.json` next to the config (`{reason, at, cells}`), which Apply writes and its undo puts back. The tab's band says "2 keys came in with the upgrade to arcboard mk22 1.1.0" with Clear Marks. Bring Them In can mark its keys the same way.
- Deferred to the Ideas list (the user, 2026-12-19): seeding a new device's board from the version it asked for (the host doesn't read the entry's `template` yet), until there's a new board; and upgrading across a major version.

## Open questions (all decided 2026-12-19: the recommendations)

1. **One file or two per template?** Recommendation: two, `template.json` and `CHANGELOG.md`. The changelog is for people and diffs well as Markdown; the template is for tools.
2. **A full copy or only differences for a board?** Recommendation: a full copy, as `layers.json` is today. The keyboard needs every cell, the per-cell merge and sync already work on full files, and the template version tells what it came from. Differences would make every reader need the template.
3. **Where the previous version comes from for a three-way merge:** git history of `template.json` (only at home base), or a copy the keyboard keeps (`layers-factory.json` already is one, for the version its image was built from). Recommendation: the keyboard's copy, which works away from home base too; git as a fallback.
4. **Semver rules.** Suggestion: major when the layout changes (a layer added, removed or reordered, the device definition's LAYOUT), minor when keycodes or layers' contents change, patch for colours and labels only. Major means Pull Latest can't merge per cell and needs a person.
5. **Which repo holds `board-templates/`?** The firmware repo (it builds the image from it) or qmk-hid-host (next to `devices/`). Recommendation: the firmware repo, `keyboards/handwired/arcboard_mk22/board-templates/`, since a template is the source of an image. The pedals' layers live in the keyboard's template, as they live in its `layers.json` today.
6. **The wire and file names:** keep `layers-factory.json` on the keyboard's flash (no firmware or sync change; only what the person reads changes), or rename it `layers-template.json` (both firmware and host, with a fallback for older firmware). Recommendation: keep it until a firmware change is needed anyway (phase 2), then rename it with a fallback.
7. **A separate colour template later** (the user's note): leave room for `colours` to come from its own versioned file, by keeping it a top-level section that could later be replaced by a reference.
