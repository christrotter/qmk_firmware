# arcboard mk22 template

The keyboard's defaults (board-templates.md): every layer, the custom keycodes and, from phase 2, every colour. A board
records the version it came from (its `layers.json`'s `template`). Newest first, one section per version.

Versions: major when the layers or the layout change (a layer added, removed or reordered, the device's LAYOUT), minor
when keys or keycodes change, patch for leds, colours and labels only.

## 1.2.0 (2026-12-20)

- The led animation presets (led-animations.md, R1): breathe, breathe-wave, pulse, blink, construction, rainbow. No key
  is animated yet.

## 1.1.0 (2026-12-19)

- testing a key change

## 1.0.0 (2026-12-19)

- The first template: `keymaps/christrotter/layers.json` as committed at `91acbc0601`, without its `homeBase`. That file
  is now a board, the home base Mac's working copy, and the image is built from this template instead.
- Its `colours` (before any keyboard ran it): `names`, the keymap's colour names from `keymap.h`, and `encoders`, each
  encoder's still, up and down colour from the keymap's `config.h`, the same values.
