---
name: ui-set-consistency
description: Audit every screen of the app as one designed set, not screen by screen - measure the shell's fixed anchors across all renders, name which screens are deliberately overlays, and fail the set if two screens disagree. Use after adding a screen, after a redesign round, and before saying "the whole app matches".
---

# The set, not the screen

`ps4-screen-critique` judges one frame. This judges whether eight frames are the
same application.

## The failure it prevents, which has already shipped here

The redesign added a shell, a type ramp and a masthead in v147-v153. Archive and
Files kept their old plaque chrome until v153, because nothing in the loop ever
rendered all the screens and compared them: each round rendered the screen it had
changed. The owner ran it and saw two apps wearing one name. Six versions.

A screen is never "done" on its own. The unit of design here is the set.

## Procedure

1. **One binary, one pass.** Build once, then render every screen from that same
   binary in one command sequence. Two renders from two builds prove nothing -
   the set is only as consistent as its newest commit.
2. **Both canvases.** 1920x1080 and 960x540 for every screen. A shell that holds
   at 1080 and drifts at 540 is not a shell.
3. **Measure the anchors, do not eyeball them.** The shell is fixed geometry, so
   every screen must return the same numbers. At 1920 the current ones are:

   | anchor | value | where it comes from |
   |---|---|---|
   | side margin | `x = 96` | `SAFE_X`, `ui_shell()` |
   | spine | `x 96..488`, `y 152` | `ui_shell()`, width 392 |
   | gutter | 64 | `UI_S8` |
   | stage | `x 552`, `1272 x 776` | `ui_shell()` |
   | masthead brand left edge | `x = 96` on every header screen | `app_header()` |
   | band rule | `y = 140` | `app_header()` |
   | foot line | `y = 952`, `96..1824` | `ui_shell()` |

   Measure them out of the pixels, not out of the source. A quick scan of the
   brand's leftmost bright column and the rule row catches a screen whose header
   was drawn by a different function, which is exactly how Archive and Files
   survived six rounds.
4. **Name the overlays out loud.** Some screens are deliberately not shelled:
   the equalizer, the full-screen visualizer, the full-screen picture viewer, the
   delete prompt, the on-screen keyboard. Write the list in the report. An
   overlay that is not on the list is a defect, and a screen on the list that has
   grown a header is a different defect.
5. **One accent per place, and it is that place's.** The accent map is data, not
   taste: home near-white, MUSIC mint, VIDEOS blue, PICTURES amber, ARCHIVE
   violet, SETTINGS steel, FILES neutral. A screen borrowing a neighbour's accent
   is a finding even when it looks nice.
6. **The foot line is a contract.** Every key token drawn on a screen must do
   something on that screen. This is the same rule as `ps4-screen-critique`'s
   evidence boundary, applied across the set: collect the tokens from every
   frame, then check each one against the key handling.
7. **The set table is the deliverable.** One row per screen: shell yes/no,
   anchors matched, accent correct, tokens live, 540 clean. "Looks consistent" is
   not a result.

## What a pass looks like

At the time of writing, seven header screens measure `brand_x = 96` exactly, the
EQ and the two full-screen viewers carry no header by design, and the delete
prompt floats its own panel. That is a pass, and it is a pass because it was
measured - not because the screenshots looked alike side by side.

## Known tells

- A screen whose stage starts at a different `y` because it kept its own title
  block above the shell.
- A screen that draws the header but not the band rule, or the rule at a
  different height, from a second copy of the header code.
- The same list row drawn at a different height on two screens that share the
  list, because each derived its row height locally.
- A prompt line listing a key the screen does not handle - the failure that
  shipped a bar full of inert buttons on half the screens.

## Where this hands off

- **From:** `ui-screen-authoring` — each screen composed before the set is compared.
- **To:** `quality-bar` — consistency is part of the level, and it is graded across the set.
- **The join:** Archive and Files spent six versions on the old plaque chrome while the other four screens moved onto the shell, because each round rendered only the screen it changed.
- **Stop:** every screen in one render set at both canvases. A screen missing from that set is the defect.
