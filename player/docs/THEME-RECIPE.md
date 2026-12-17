**Note 2026-11-29:** this document describes the pre-rebuild player's skins in
`src/ui.c`. The shipped rebuild now has its own six themes in
`rebuild/theme.c`, documented in `docs/THEMES.md`; where the two disagree,
the shipped app is what a person sees.

# Theme recipe — writing, validating and shipping a skin

Written 2026-11-27. This is the document `release-checklist` has been pointing
at and could not find. It covers three things that were being improvised: how a
skin is authored, how the palette stops being app constants and starts reading
the skin, and how per-element colour overrides will work.

**Status of the whole document: §3 is built, everything else is specified.** The
six skins exist; their contrast figures below were computed from `src/ui.c` on
2026-11-27 and recomputed after OBSIDIAN's `faint` moved. The palette wiring went
in with v154 and is the only built part; the overrides, the validator and checks
3–4 of §3's list are designs with acceptance criteria, waiting for a go.

## 1. What a skin is

A skin is thirteen colour triples plus one concept id, in `k_themes[]` in
`src/ui.c`, drawn by `ui_bake()` into a room, at the same cost as every other
skin. A skin is **a place**, not a hue shift: SMOKE is a smoke-filled room,
FILM is warm and grainy, COAST is night water. If two skins differ only in
rotation of the same hue, one of them is not a skin.

| field | role |
|---|---|
| `bg_top`, `bg_bot` | the room's vertical gradient; `bg_bot` is the contrast reference |
| `panel`, `panel_hi`, `line` | slabs, their lit tops, their rules |
| `sunken` | wells |
| `text`, `dim`, `faint` | the three text levels |
| `accent`, `accent_2` | the skin's own two lights |
| `warn` | the one alarm colour |
| `concept` | which bake draws the room |

## 2. Contrast, measured

WCAG 2.1 relative luminance, text against `bg_bot`. AA for body text is **4.5:1**;
AAA is **7:1**. Non-text UI (an accent line, a focused row's seam) needs
**3:1** against its neighbour (WCAG 1.4.11).

| skin | text | dim | faint | accent | verdict |
|---|---|---|---|---|---|
| SMOKE | 16.7 | 7.6 | 5.1 | 7.5 | passes AA at every level |
| AURORA | 17.9 | 8.8 | 5.1 | 12.9 | passes |
| FILM | 17.6 | 9.7 | 5.5 | 10.4 | passes |
| NEON | 17.8 | 8.6 | **4.6** | 6.4 | faint is at the AA edge |
| OBSIDIAN | 18.4 | 8.5 | 4.9 | 17.0 | passes since 2026-11-27 |
| COAST | 17.7 | 8.6 | 5.2 | 10.3 | passes |

Two findings fell out of the table; the first is fixed, the second is still a
watch item:

1. **OBSIDIAN's `faint` was 4.4:1** and `faint` carries the page notes, the key
   prompts and every micro label. It was below AA. It is now `124,124,130` and
   measures **4.9:1**, computed from source on 2026-11-27 — moving it to `124`
   rather than the `116` originally suggested bought three tenths instead of
   two, because the ratio is computed against `bg_bot`, not guessed.
2. **NEON's `faint` at 4.6** leaves no margin for a television's gamma. Treat
   4.6 as a watch item, not a pass, and prefer 5.0 as the design target. This one
   is still open: NEON is a magenta room and its `faint` has to stay cool or the
   skin stops being a place.

The 16 px micro step is the one that matters here: at 540 it renders at 8 device
px, where AA is a floor and not a comfort.

## 3. The palette contract — how colour comes from the skin

**Built 2026-11-27.** `palette_for()` in `src/ui_app.c` used to return app
constants — `p_ink()`, `p_dim()`, `p_faint()`, a surface `{18,40,46,214}`, a
literal `p_lip`, and a fixed `place_color()` table per section. A screen was
theme-ready because it went through the palette; the palette was not skin-ready.
It is now: every role below reads `ui_theme_*`, and the three `p_*` helpers are
thin wrappers over the skin rather than colours. Two things stayed literal on
purpose — `lip` (the material, not the hue) and the alphas.

| palette role | source | rule |
|---|---|---|
| `ink` | `ui_theme_ink()` | skin `text`, unchanged |
| `dim` | skin `text` at 0.68 toward `bg_bot` | must still measure ≥ 4.5 on `bg_bot` |
| `faint` | skin `faint` | must measure ≥ 4.5 on `bg_bot`, else the skin is rejected |
| `surface` | skin `panel`, alpha 214 | alpha stays 214: the room must read through it |
| `lip` | white, alpha 60 | unchanged in every skin — it is the material, not the hue |
| `sunken` | skin `bg_bot`, alpha 90 | dark, always |
| `accent` | section hue derived from skin `accent` | see the offset table |
| `accent_soft` | `accent` at alpha 44 | same hue, never a second colour |

**Section hues are derived, not fixed.** Each section keeps a stable *offset*
from the skin's own accent, so a warm skin gets a warm family and a cold skin a
cold one, while the sections stay tellable apart:

| section | offset from skin accent (hue degrees) | why |
|---|---|---|
| music | 0 | the skin's accent is the music colour; it is the most-used section |
| videos | +40 | adjacent but distinct |
| pictures | +80 | the warm end of the family |
| files | −60 | the counter-hue, so the archive reads unlike the library |
| settings | desaturated 55% | the place where colour must not compete with values |
| home | +20, lifted to the skin's `text` value | home is the skin speaking |

Acceptance checks for the wiring (all in a host render, all checkable today):

1. `palette_for()` contains no colour literal; it calls only `ui_theme_*` and the
   offset helper.
2. Switching to FILM in the preview changes the rail, the tab strip, the row
   wash and the value accent on all six screens, in one frame.
3. The contrast figure on the About page equals the figure computed from the
   skin, for all six skins, to one decimal.
4. Every screen's `ink`-on-`surface` contrast is ≥ 7:1 and `dim` ≥ 4.5 on the
   live room, for all six skins.
5. `ps4-screen-critique` finds no "hard-coded colour" tell on any screen.

Status of the five, 2026-11-27:

1. **shown** — `palette_for()` contains no colour literal; the only literal left
   in the file is `lip`'s white, which the table above requires.
2. **shown** — the preview's `skin` run switches skin at frame 40; the rail, the
   cards, the tab strip and the value accents all change in the frame after it,
   and the section hues stay tellable apart (teal, blue, violet on AURORA).
3. **not shown** — the About page's figure is computed from the skin already,
   but no render compares all six against the Theme page side by side.
4. **partly shown** — measured from source for all six skins: ink-on-room is
   16.7–18.4 and `dim` 7.6–9.7, both clear of 7:1 and 4.5; `faint` is 4.6 at the
   worst (NEON). Nothing here measures ink on *panel* over a bright picture.
5. **shown** — `ps4-screen-critique`'s hard-coded-colour tell is gone from
   `ui_app.c`; the remaining literals are in `ui.c`'s own skin table, where the
   colours are supposed to live.

Checks 3 and 4 need one more render each before this section is finished; the
Theme page's `COLOR OVERRIDES` row still says `NONE` because that is the truth.

## 4. Per-element colour overrides

The Theme and Appearance page shows a read-only `COLOR OVERRIDES: NONE`. This is
the design for making it real. It is deliberately small: an override system that
can restyle everything is a theme editor, and a theme editor is a different
product.

**Scope: six elements × three roles.** An element is a named thing on screen; a
role is one of `text`, `accent`, `fill`.

| element id | what it colours | where it appears |
|---|---|---|
| `row` | list rows | music, videos, pictures, settings, archive |
| `row_focus` | the focused row's wash and seam | the same five |
| `title` | the screen's H1 | every screen |
| `kicker` | the small line above the H1 and the page notes | every screen |
| `tab` | the active tab and its underline | settings, archive |
| `button` | action prompts and pill buttons | every screen |

**Storage**, in the existing `[ui]` section so the parser does not grow a
concept:

```
theme_override_row_text   = 238,244,246
theme_override_row_accent = 70,232,190
theme_override_tab_fill   = 18,40,46
```

Rules:

- An absent key means "use the palette". A key's absence is never an error and
  never a reset (G6): the startup line's unknown count stays 0.
- Values are `R,G,B`, 0..255, no alpha — alpha belongs to the material.
- An override is applied **after** the skin and **before** the contrast math, so
  the Theme page's CONTRAST figure and the About page's figure describe what is
  actually drawn.
- Validation: an override that takes any text role below 4.5:1 on its own
  background is refused at load, logged once as
  `theme override <element>.<role> refused: contrast 3.9`, and the palette value
  is used. A refused override is reported on the About page, not hidden.
- The Theme page's `COLOR OVERRIDES` row then reads `3 SET` or `NONE`, and
  Cross opens a read-only list of which three.

Acceptance checks:

1. Setting `theme_override_row_accent = 255,0,0` changes exactly the value
   accents on list rows, and nothing else, in one render.
2. Setting a failing override (`theme_override_title_text = 20,20,20`) logs the
   refusal and draws the palette colour.
3. With no overrides, all six screens are MD5-identical to the build before the
   feature — an override system that changes the default is a bug.
4. `config loaded … (N keys, M missing, B bad, U unknown)` keeps `bad 0`,
   `unknown 0` on a file written by the previous version.

## 5. Writing a new skin — the recipe

Nine steps. A skin is not done at step seven.

1. **One sentence of place.** "Night water, a light path, a horizon." If it needs
   two sentences it is two skins.
2. **The bake.** Choose the concept that draws the room, or add one to `ui_bake()`
   with the same cost as the others. Never a new pass for one skin.
3. **The thirteen roles.** Author `text`, `dim`, `faint` first — they are the
   ones that can fail — then the room around them.
4. **The contrast math.** Compute all four figures with the WCAG formula in
   §2. Text ≥ 7:1, dim ≥ 4.5, faint ≥ 5.0, accent ≥ 4.5 if it carries a value
   and ≥ 3:1 if it is only a line.
5. **Six screens, three sizes.** Render home, music, videos, pictures, archive
   and settings at 1920x1080, 1280x720 and 960x540 with that skin live.
6. **The hardest frame.** A white picture on the Pictures screen and the
   brightest visualizer frame: the chrome must still separate from the content.
   This is where a skin that measures fine still reads wrong.
7. **Register.** `k_themes[]`, the name in `ui_theme_name()`, and the count the
   Theme page reads (`6 AVAILABLE` becomes `7`). The `theme` key's range in
   `appcfg.c` must match the count in the same change — today the key accepts
   0..15 for six skins, which silently turns 6..15 into SMOKE.
8. **Gate.** `make status` then `make check`; the preview's `skin` mode times the
   change and the worst frame is recorded.
9. **Say what it is.** One line in `docs/LEDGER.md`: the place, the four contrast
   figures, the worst frame during the bake.

## 6. What is true today, stated so it is not overclaimed

- **Six skins exist and are built**: SMOKE, AURORA, FILM, NEON, OBSIDIAN, COAST.
- **Contrast figures in §2 are computed from source**, not read off a console.
- **The palette reads the skin** since v154: ink, dim, faint, panel, well and the
  six section hues all come from `ui_theme_*`, and a skin change reaches the six
  screens without touching one. **Built, not yet seen on a television.**
- **Overrides do not exist.** `OVERRIDES NONE` is the truth.
- **The `theme` key's ceiling is the skin count** since v154:
  `KI("ui","theme", …, 0, UI_THEME_COUNT - 1, …)`, with a `_Static_assert` in
  `src/ui.c` tying the constant to `k_themes[]`. The compile-time constant is
  used because `appcfg.c`'s key table is a static initializer and cannot call
  `ui_theme_count()`; the assert is what keeps the two from drifting.
- **Still open:** NEON's `faint` at 4.6, and the per-element overrides in §4.
- **No skin has been seen on a television.** Every judgement here is a host
  render; the panel is the owner's (`MISSING-PIECES.md` §D).

## 7. Where this hands off

- **From:** `docs/DESIGN-SYSTEM.md` (roles and materials), `docs/SETTINGS-REFERENCE.md`
  (the key surface), `ps4-screen-render` (the frames).
- **To:** `docs/skills/theme-authoring.md` (the procedure), `docs/skills/design-system.md`
  (no colour outside the roles), `ps4-screen-critique` and `quality-bar` (the
  grade), `release-checklist` step 11 (the schema check).
- **Blocks:** a theme editor, a theme marketplace, and any claim that the app
  supports custom themes.
