---
name: theme-authoring
description: Write, validate, contrast-check and ship a skin for the PS4 media player - thirteen roles, four computed contrast figures, six screens at three sizes, the hardest frame, and the registration change that keeps the config range honest. Use when authoring a skin, changing a theme role, or wiring the palette to the skin.
---

# Authoring a skin

`docs/THEME-RECIPE.md` is the specification: the roles, the measured contrast of
the six skins that exist, the palette contract and the per-element overrides.
This playbook is the order to work in, the checks that make a skin shippable,
and the claims that are still forbidden while the palette does not read the skin.

## The failure it prevents

- **A skin that measures fine and reads wrong.** Contrast math passes; the
  chrome disappears against a white picture and the focused row stops reading as
  focused. Only the hardest frame shows it.
- **A silent config range.** `theme` accepts 0..15 for six skins, so 6..15 turns
  into SMOKE without a word. Adding skin seven without changing the range keeps
  the bug and adds a second one.
- **A new colour outside the system.** A screen hard-coded its own surface, so
  the new skin changed the room and left the panel blue — the exact reason
  `design-system` refuses literals.
- **"Custom themes work" said too early.** The page previews the room, not the
  app, until `palette_for()` reads the skin.

## 1. Write the skin

1. **One sentence of place.** Two sentences is two skins.
2. **The bake.** Reuse a concept in `ui_bake()`, or add one at the same cost. No
   new pass for one skin.
3. **`text`, `dim`, `faint` first**, then the room around them. The text roles
   are the ones that can fail.
4. **Register:** `k_themes[]`, `ui_theme_name()`, and the `theme` key's range in
   `appcfg.c` in the same change (`0, ui_theme_count() - 1`).

## 2. Validate the contrast, from the numbers

Compute WCAG relative luminance against `bg_bot` — the same formula as
`ui_theme_contrast_x10()` in `src/ui.c`:

| role | requirement | why |
|---|---|---|
| `text` | ≥ 7:1 | AAA body; this is the reading colour at ten feet |
| `dim` | ≥ 4.5:1 | artist names, secondary values |
| `faint` | ≥ 5.0:1 | page notes, key prompts; 4.5 is the legal floor, 5.0 the design target |
| `accent` on `bg_bot` | ≥ 4.5:1 if it carries a value, ≥ 3:1 if only a line | WCAG 1.4.11 for non-text |
| override values | same as the role they replace | an override that fails is refused at load |

A skin that fails any cell is not a skin — it is a draft. OBSIDIAN's `faint` at
4.4 is the open example.

## 3. Render the proof

Six screens × three sizes, fresh process each (`ps4-screen-render`):

```
home · music · videos · pictures · archive · settings
1920x1080 · 1280x720 · 960x540
```

Then the two hardest frames, which are not optional:

- **A white picture** on the Pictures screen: the title, the metadata strip and
  the focus seam must all still read against a near-white plate.
- **The brightest visualizer frame** at the quality step the console runs: the
  chrome must separate from the art without a scrim that dulls the look.

## 4. Wire the palette, only when the go is given

`docs/THEME-RECIPE.md` §3 is the contract. The checks that prove it:

1. `palette_for()` contains no colour literal.
2. Switching to FILM in the preview changes the rail, tab strip, row wash and
   value accent on all six screens in one frame.
3. The About page's CONTRAST equals the figure computed from the skin, for all
   six skins, to one decimal.
4. `ink` on `surface` ≥ 7:1 and `dim` ≥ 4.5 for all six skins.
5. `ps4-screen-critique` finds no hard-coded colour on any screen.

Until 1–5 are shown, the correct sentence is: **"the room previews; the app does
not yet follow the skin."**

## 5. Overrides

Only after §4. Six elements × three roles (`row`, `row_focus`, `title`, `kicker`,
`tab`, `button`; `text`, `accent`, `fill`), stored as `theme_override_<element>_<role>`
in `[ui]`, applied after the skin and before the contrast math, refused when they
fail, and reported on the Theme page. The four acceptance checks are in
`docs/THEME-RECIPE.md` §4; the third one matters most: with no overrides the
screens must be MD5-identical to the build before the feature.

## 6. Ship it

1. `make status` then `make check`.
2. The preview's `skin` mode times the change; record the worst frame during the
   bake against the previous worst (19.1 ms on the host, v115).
3. One ledger line: the place, the four contrast figures, the worst frame.
4. `docs/SETTINGS-REFERENCE.md` if the `theme` range moved.
5. A pending hardware row: the skin on a real panel is the only proof of how it
   looks on a television.

## 7. Where this hands off

- **From:** `docs/THEME-RECIPE.md` (the spec), `design-system` (the roles),
  `ps4-screen-render` (the frames).
- **To:** `ps4-screen-critique` and `quality-bar` (the grade),
  `release-checklist` step 11 (the schema and range check),
  `hardware-test-log` (the panel row), `self-correction` if a render disagrees.
- **Blocks:** a theme editor, a theme gallery, and any release note that claims
  custom themes.

## Evidence boundary

A validated skin proves its roles meet the contrast requirements and that its
frames render at three sizes on this host. It proves nothing about the panel, the
room's motion during a bake, or what it does to the palette — because the palette
does not read it yet. Six skins with figures and frames is `verified in build`;
a skin seen on a television is `verified on hardware` and nothing less.

## A palette passes on the room and fails on the card (measured 2026-11-29, v173)

The first six-theme gate checked text against the room (`bg_bot`) only. Every
theme passed. Widening the same gate to the two card surfaces (`surf`,
`surf2`) failed three real cases immediately: Ember micro 4.38:1 on card2,
Daylight micro 4.28:1 on the room, Daylight accent3 4.24:1 on the room. A card
is one step lighter than the room, so dim type that clears the background can
still sink into the panel it sits on.

Two more lessons from the same round:

- **A light theme is a material, not an inversion.** The shell's hairlines and
  highlights are white at low alpha. On a paper background they vanish. Give
  them a `lip` role: white on a dark room, ink on a light one. With that role
  the same drawing code works in both, and no screen needs to know which.
- **No literal colours in a screen.** Two section accents were still
  `RGB(...)` constants inside the screen file; they now read `acc2`/`acc3`, so
  adding a theme cannot leave a screen behind. The gate counts the roles in the
  table and fails if the count is not the expected number - a new theme cannot
  arrive with a half-filled row.
