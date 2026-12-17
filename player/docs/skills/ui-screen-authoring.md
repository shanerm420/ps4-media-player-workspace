---
name: ui-screen-authoring
description: Compose a new screen for the PS4 media player from the shell's fixed anchors, the type ramp and a focus contract, then render the states it must survive - empty, full, longest text, first and last focus - at 1920x1080, 1280x720 and 960x540 before judging it. Use before writing a new screen, or when one has drifted off the shell, the ramp or the small canvas.
---

# Composing a screen

This is the entry point Craft did not have. `ps4-screen-render` renders a screen
that exists, `ps4-wordmark-lettering` sets one element, `logotype-hierarchy`
decides which line leads - none of them says how a screen is put together. So
Archive and Files were rebuilt by imitating `ui_app.c`, and the same three
anchors were re-measured by hand twice.

## The failure it prevents

- **A screen built by imitation.** Archive and Files spent six versions on the
  old plaque chrome because nobody started from a written composition rule. The
  chrome was not wrong; the screens were not on it.
- **A screen with no page structure.** The Settings screen shipped as one column
  of ten rows in no order - volume next to subtitle size, skin next to reload -
  so nothing on it could be found twice.
- **A demo fixture shipped as an empty state.** The Pictures screen's title fell
  back to the literal string `SUNSET AT THE PIER` when no picture was loaded.
  A hard-coded sample string is not an empty state; it is a screenshot of a
  different app.
- **A layout that only works at 1080p.** UI code is authored in design units and
  scaled by `ui_px()`; a call that takes raw device pixels puts the element
  somewhere else at 960 wide. That is how the visualizer came to sit up and left
  of its own plate.

## 1. The anchors — measured, never re-derived

`ui_shell(w, h, &spine, &stage, &foot)` is the whole geometry. It returns design
units; every screen composes inside those three boxes.

| anchor | value (design units) | what it is |
|---|---|---|
| margin | 96 all round | the safe edge; BBC/Android 10-foot use the same |
| spine | x 96, y 152, w 392 | the app's seven sections, drawn by `spine()` |
| gutter | 64 | between spine and stage; nothing else may sit in it |
| stage | x 552, y 152, w 1272, h 776 | all of a screen's content |
| foot | x 96, y 952, w 1728, h 40 | `GITHUB.COM/SHANERM420` and the build id |
| header band | hairlines at y 140 | `app_header()`'s closing rule |
| emblem | 150x47 at x 1674, y 56 | the icon's aspect, kept exactly |

Do not re-derive these by measuring a render. Call `ui_shell()` and use what it
returns; if a number is needed that the shell does not own, add it to the shell,
not to the screen.

## 2. What is reused and never redrawn

Every screen calls, in this order: `begin()` (palette, gradient, baked room),
`ui_shell()`, `emblem_corner()`, `app_header()`, `spine()`, and ends with
`foot()`.

- **The left rail** belongs to the app, not the page: a screen lights its own
  place and draws nothing else there.
- **The emblem corner mark, the header band and its hairlines** are one lockup on
  all six screens. A screen that draws its own title bar is the defect.
- **The foot bar** carries the source line and the build id. Never page content.
- **The overlays** — equalizer, full-screen viewer, delete prompt — are the three
  named exceptions that may cover the shell, and they are named out loud
  wherever the set is judged (`ui-set-consistency`).

## 3. The type ramp and the rhythm

Every size comes from `ui_layer.h`. A size that is not on the ramp is a finding,
not a choice.

| step | px | use |
|---|---|---|
| `UI_T_MICRO` | 16 | tracked caps: kickers, keys, counts. Never the only carrier of meaning |
| `UI_T_LABEL` | 20 | a tag, a chip, a small secondary name |
| `UI_T_CAPTION` | 24 | the line under a title: source, format, page position |
| `UI_T_BODY` | 28 | list rows, values, the reading size. The published 10-foot floor |
| `UI_T_HEAD` | 34 | a section's own name inside the stage |
| `UI_T_H2` | 44 | a block heading |
| `UI_T_H1` | 60 | the one title a screen is allowed |
| `UI_T_DISPLAY` | 92 | the encyclopedia's chapter numeral |

Rhythm, so two screens cannot drift apart:

- Gaps are the spacing scale only: 4, 8, 12, 16, 24, 32, 48, 64, 96.
- A paragraph leads at 1.4 x its type size (`ui_type_px(step) * 7 / 5`). Take
  the leading from **pixels**, not from the ramp index — the Archive shipped
  four paragraphs on one line because it did `step * 3 / 2`.
- A kicker sits 8 below the stage top, the H1 36 below the kicker, the caption
  84 below the H1, and the content block starts 176 below the stage top.
- Rows are 84 high with a 14 corner radius wash, and a focused row carries a
  wash at alpha ~26 of the palette's dim plus the section accent on its value.
- A tab strip of n pages is `(stage.w - 8 * (n - 1)) / n` wide and 56 high.

## 4. Focus, always

Every screen answers three questions and shows the answer:

1. **Where am I?** The focused row is visibly different: a wash, an accent on
   the value, a chevron, a seam. Not a one-pixel outline.
2. **Where did I start?** A defined default focus on entry, and re-entry returns
   to it. A screen that starts on nothing cannot be operated without guessing.
3. **How do I get out?** Circle backs out one level — a folder, then the screen,
   then Home (hard rule 3). Circle never quits the app. Any new page key must be
   drawn as a `ui_token`, and the focus must never leave the screen.

Rows walk within their page and wrap inside it; a page key (L1/R1) moves between
pages and lands on that page's first row. A focus model that can reach a row the
screen does not show is a bug, and so is a page with no reachable row.

## 5. The minimum that must be rendered

A screen is not judged until all of these exist **from one binary, in fresh
processes**, at **1920x1080, 1280x720 and 960x540**:

- the empty state (zero items, and the strings the code really falls back to);
- the full state (the most rows the screen will ever hold);
- the longest text state (a 63-character track name, a path, a folder name);
- focus on the first item and on the last;
- each page of a paged screen, at least once.

`docs/skills/ps4-state-matrix.md` owns the list of states; this section owns the
sizes. A render the code cannot reach is decoration, and saying so is part of
the report.

## 6. Judgement checklist

Answer these from the frames, not from the code:

- **Can it be read from a sofa?** Body at 28 px design, nothing meaningful at
  16 px, no line of more than ~90 characters.
- **Is it one of the family?** The header, the rail, the foot and the corner
  emblem are identical to the other screens; the section's accent is the only
  colour that changed.
- **Does the content lead?** The stage opens with what the place holds, not with
  a title page and not with a logo.
- **Is every action drawn where it acts?** Keys sit `ui_token`s under the thing
  they change; a prompt for a key that does nothing on this screen is a lie.
- **Does it still work at 960x540?** Geometry halves; the 16 px micro step is
  rendered at 10 device px minimum, and long strings clip at a measured width
  (`ui_text_clip`), never wrap into a second line by accident.
- **Is the empty state honest?** It names the state ("NO PICTURES"), offers the
  one action that changes it, and contains no sample data.

## 7. Theme awareness

A screen takes its colours from `begin()` → `palette_for()`, and adds no hex of
its own: ink, dim, faint, surface, lip, accent, sunken and the corner radius come
from the palette. A literal `(UiPaint){ 6, 8, 10, 255 }` in a screen is a hard
coded colour and will not follow a custom theme.

**Known debt, stated so a new screen does not copy it:** `palette_for()` in
`ui_app.c` is currently built from app constants (`p_ink`, `p_dim`, `p_faint`,
`place_color`) rather than from the live skin in `ui.c`. A screen that goes
through the palette is ready for the theme system; the palette itself is the
thing that still has to be connected (`ui_theme_ink`, `ui_theme_room`,
`ui_theme_accent` and `ui_theme_contrast_x10` are the accessors this round added
for that work). The contract that closes it — role by role, with five
acceptance checks — is `docs/THEME-RECIPE.md` §3. Do not claim custom themes
work until the palette reads the skin.

## 8. Where this hands off

1. Render and judge: `ps4-screen-render` (the commands) then
   `ps4-screen-critique` (the verdict), and `ui-set-consistency` for the set.
2. A memory bug risk after the change: `ps4-host-sanitize`.
3. Anything that could only be seen on a television — frame time, legibility on
   the panel, the present path — becomes a **pending row** in
   `docs/HARDWARE-TESTS.md` and is reported at the level
   `hardware-test-log` allows: built, or verified in build. Never higher.
4. A screen that fails on hardware: `ps4-fault-triage`, one probe per run.

## Evidence boundary

A clean set of renders proves the layout, the ramp and the focus drawing on this
host at these canvases. It proves nothing about frame time, the panel, or a key
that changes state, because the preview draws a model and presses nothing. Those
are console rows, and they are only true once they are in the log.
