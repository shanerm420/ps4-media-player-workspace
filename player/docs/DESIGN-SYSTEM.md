# Design system — the one source of truth

Written 2026-11-27. Every screen and every theme reads from this file. It exists
because the token set was spread across three places (the ramp in
`src/ui_layer.h`, the anchors in `ui_shell()`, the materials in
`docs/skills/ui-screen-authoring.md`) and a fourth copy lived in
`docs/DESIGN-PROCESS.md` as a wish list. Four copies is how a screen ends up
carrying a 26 px radius on one page and 14 on the next.

**The rule that makes it a system:** a literal value in a screen is a finding.
If a screen needs a number that is not here, the number is added here first, with
a name, a use and a reason — never typed into the screen.

**Status vocabulary**, used in every table below, because a token set that claims
more than it has is worse than none:

- **built** — exists in code, at the named place, and a render proves it.
- **specified** — designed and written here, no code yet.
- **debt** — exists, but not from the source it should read. Named so no new
  work copies it.

## 1. Type

One ramp, eight steps, from `UI_T_MICRO` to `UI_T_DISPLAY` in
`src/ui_layer.h`. Sizes are design units and are converted by `ui_type_px()`.

| token | design px | @1920 | @960 | use | status |
|---|---|---|---|---|---|
| `UI_T_MICRO` | 16 | 16 | 8 | tracked caps: kickers, keys, counts, tab labels. Never the only carrier of meaning | built |
| `UI_T_LABEL` | 20 | 20 | 10 | a tag, a chip, a small secondary name | built |
| `UI_T_CAPTION` | 24 | 24 | 12 | the line under a title: source, format, page position | built |
| `UI_T_BODY` | 28 | 28 | 14 | list rows, values, the reading size | built |
| `UI_T_HEAD` | 34 | 34 | 17 | a section's own name inside the stage | built |
| `UI_T_H2` | 44 | 44 | 22 | a block heading | built |
| `UI_T_H1` | 60 | 60 | 30 | the one title a screen is allowed | built |
| `UI_T_DISPLAY` | 92 | 92 | 46 | the encyclopedia's chapter numeral | built |

Rules that go with the ramp:

- **No size off the ramp.** Measured 2026-11-27: the Settings tab strip is drawn
  at `UI_T_MICRO`, which is 8 device px at 960x540 — the floor of legibility,
  and the smallest text in the app. It is a `good`-blocking finding, not a taste
  one (`quality-bar`).
- **Leading comes from pixels**, `ui_type_px(step) * 7 / 5`, never from the ramp
  index. The Archive shipped four paragraphs on one line doing `step * 3 / 2`.
- **Case is a system property.** H1 titles are set in caps (`TRACKS`,
  `THE PICTURE`, `THE APP`, `GENERAL`). Measured 2026-11-27: the Pictures title
  is set in mixed case (`Sunset at the pier.jpg`) because it is a filename — the
  one place the rule bends, and it must be the *only* place. A second exception
  is a finding.
- **Micro is never alone.** A 16 px label may qualify a thing, never be the thing.

## 2. Space

The spacing scale is **4, 8, 12, 16, 24, 32, 48, 64, 96**. Gaps group; they do
not merely separate. Two gaps between the same kind of thing must be the same
number.

The shell owns the outer geometry, and a screen never re-derives it:

| anchor | value (design units) | what it is | status |
|---|---|---|---|
| margin | 96 all round | the safe edge | built (`ui_shell`) |
| spine | x 96, y 152, w 392 | the app's seven sections | built |
| gutter | 64 | between spine and stage; nothing else may sit in it | built |
| stage | x 552, y 152, w 1272, h 776 | all of a screen's content | built |
| foot | x 96, y 952, w 1728, h 40 | source line and build id | built |
| header band | hairline at y 140 | `app_header()`'s closing rule | built |
| emblem | 150x47 at x 1674, y 56 | the icon's aspect, kept exactly | built (`emblem_corner`) |

Vertical rhythm inside the stage: kicker 8 below the stage top, H1 36 below the
kicker, caption 84 below the H1, content block 176 below the stage top.

## 3. Shape and material

| token | value | use | status |
|---|---|---|---|
| card radius | 26 design px | panels, cards, plates | built (`p.radius`) |
| row radius | 14 design px | list rows and their wash | built |
| surface | `18, 40, 46, 214` | the slab under content | **debt** — a constant in `palette_for()`, not the skin |
| lip | `255, 255, 255, 60` | the lit top edge of a slab | built |
| sunken | `0, 0, 0, 90` | wells: preview frames, thumbnails | built |
| focus wash | palette dim at alpha ~26 | the focused row's ground | built |
| accent wash | own accent at alpha 44 | the active tab, the focused card's rail | built |
| hairline | 1 design px, ink at low alpha | rules that separate, never boxes | built |

**A 1 px box drawn around anything is a finding**, and so is a slab that samples
as opaque black: this project has already shipped both (`ps4-screen-critique`
lists the tells).

## 4. Colour roles

Eight roles, one meaning each. A screen reads the palette; it never names a hex.

| role | meaning | today's source | target |
|---|---|---|---|
| `ink` | the reading colour | `p_ink()` = `238,244,246` | skin `text` |
| `dim` | secondary text, artist names | `p_dim()` = `158,184,188` | skin `text` dimmed, or skin `dim` |
| `faint` | tertiary text, notes, keys | `p_faint()` = `112,140,146` | skin `faint` |
| `surface` | the slab | constant `18,40,46,214` | skin `panel` at 214 |
| `lip` | the lit edge | white 60 | unchanged |
| `accent` | this section's colour | `place_color()` constants | derived from skin `accent` |
| `accent_soft` | accent at 44 | same | same |
| `sunken` | a well | black 90 | skin `bg_bot` at 90 |

The six section accents are currently app constants (music teal `70,232,190`,
videos blue `118,172,255`, pictures amber `255,186,120`, files violet
`184,160,255`, settings steel `150,162,174`, home `214,226,230`). They are
**debt**, not tokens: the moment the palette reads the skin they must become
derived hues so a warm skin does not get a cold teal rail. The mapping, the
allowed hue offsets and the acceptance checks are in `docs/THEME-RECIPE.md`.

One accent per section, used for exactly two things: the thing you are on, and
the one number that matters. A second saturated colour competing with it is a
finding.

## 5. Motion

Status: **specified, not implemented**, except the one row marked built. This
section exists so that motion becomes a token set rather than an instinct.

| token | value | use | status |
|---|---|---|---|
| `M_FOCUS` | 90 ms, ease-out | the focus wash and seam arriving | specified |
| `M_PAGE` | 140 ms, ease-out | a tab strip's underline and a page swap | specified |
| `M_OVERLAY_IN` | 160 ms, ease-out | equalizer, fullscreen viewer, delete prompt | specified |
| `M_OVERLAY_OUT` | 120 ms, ease-in | the same three leaving | specified |
| `M_SWATCH` | 60 ms, linear | the theme preview answering a step | specified |
| `M_BAKE` | 12 ms a frame | the room's background bake, sliced so no frame stalls | **built** (`BG_JOB_MS`, v115: worst skin-change frame 110.9 → 19.1 ms) |
| `M_MAX_INPUT_DELAY` | 2 frames | the ceiling from G4 | specified (G4) |

Rules: nothing pops; nothing moves without being asked; the outgoing state keeps
drawing until the incoming one is ready (the v115 lesson); and a motion that
adds a frame of input delay is a loss, logged as one (G4).

Accessibility gate that belongs to motion, not to taste: any onset-driven flash,
strobe or full-screen pulse stays inside WCAG 2.3.1 / ITU-R BT.1702 — at most
three flashes a second, under 25% of the screen, no saturated-red strobe. The
account skill `photosensitive-safe` owns the thresholds; this line is the one
that makes a visualizer pass or fail them.

## 6. Components

Each component has one owner function. A screen that draws its own version of
one of these is the defect the set-level critique names.

| component | owner | what it must always be | status |
|---|---|---|---|
| brand lockup | `brand_word()` / `app_header()` | ULTIMATE over PS4 MEDIA PLAYER, dilation not doubled image, the measured kern table | built |
| emblem mark | `emblem_corner()` | 150x47 at 1674,56, aspect exactly | built |
| spine rail | `spine()` | seven sections, lit only at the current one | built |
| foot bar | `foot()` | source line left, build id right, no page content | built |
| title block | kicker → H1 → caption | one H1 per screen, caption carries source/format/page | built |
| tab strip | `ui_settings_page_tab` + the strip loop | `(stage.w - 8*(n-1))/n` wide, 56 high, underline on the active one | built |
| row | row walk in `ui_app.c` | 84 high, 14 radius, arrows only when it changes something | built |
| action bar | `ui_token` prompts | one prompt per action, under the thing it acts on, never a key that is inert | **debt** — the Music screen draws `SQ SHUFFLE` and no shuffle exists anywhere in `src/` (found 2026-11-27) |
| dialog / prompt | `ui_app_prompt` | one question, two answers, Circle cancels | built |
| theme preview | `theme_preview()` | hue wheel, swatches, the live contrast figure | built |
| pill button | `ui_token` + pill fill | the Pictures screen's treatment, used everywhere | built |

## 7. How a token changes

1. Name the failure it fixes, in the ledger, with the frame that shows it.
2. Change it here first, then in the one owner function.
3. Re-render every screen at 1920x1080 and 960x540 — a token change is never
   local, and the second screen is the proof.
4. If a screen breaks at 960, the token is wrong, not the screen.

## 8. Where this hands off

- **From:** `docs/DESIGN-PROCESS.md` (the direction), `docs/skills/ui-screen-authoring.md`
  (the composition procedure), the skin table in `docs/THEME-RECIPE.md` (colour).
- **To:** `docs/skills/design-system.md` (the procedure for using and changing
  it), `ps4-screen-critique` (which reports a literal, an off-ramp size or a
  second accent as a finding), `theme-authoring` (which must not invent a
  colour outside these roles).
- The quality level each component is judged at is in `docs/skills/quality-bar.md`.
