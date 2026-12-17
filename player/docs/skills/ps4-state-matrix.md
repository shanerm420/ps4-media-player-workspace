---
name: ps4-state-matrix
description: Render and judge the states a screen is never seen in - the longest name, the empty list, the missing file, one row, the error - instead of only the demo's happy path. Use before a screen ships, and whenever a list, a card or a title can carry user data.
---

# The states nobody renders

The host preview renders each screen once, with fixture data chosen to look
good. Every defect below lived through that: the frame that ships is the frame
nobody checks.

## The failure it prevents

A screen is judged on one fixture. The real console gets a 63-character track
name, a folder with one file, an empty USB stick, a drive that was unplugged
between the scan and the open, and a picture whose file has been deleted. Each of
those is a different layout, and only one of them was ever looked at.

## The matrix

For every screen that carries user data, the states are these five. Not all
apply to every screen - write down which do and which are impossible:

| state | what it stresses |
|---|---|
| longest plausible name | ellipsis, clipping into the next column, the note line under it |
| empty | a blank rectangle is a bug; the screen must say what is missing |
| one item | a list of one should not look like a title bar |
| many | the window scrolls and the count is honest |
| gone / failed | the file no longer exists, the drive is unplugged, the decode refused |

Plus one per screen that has an action: **the destructive confirm**, rendered
with the panel over the real rows rather than over a blank stage.

## How to render them here

The preview takes a mode and, for some screens, an argument (`one 17 <chapter>`
for Archive's four chapters). Where a state has no mode, add one to
`preview/preview.c` rather than editing the app: set the model field the app
already reads (`m.entries = NULL; m.entry_count = 0;` for empty,
`m.confirm_delete = 1` for the prompt). A state that needs new model fields is
telling you the app cannot represent it, which is a finding of its own.

Render at both canvases. The long-name state at 540 is where the ellipsis math
actually breaks.

## What to judge, in order

1. Does it name what is missing, or is it blank? Blank is a blocker.
2. Does the long name truncate with an ellipsis inside its own column, or does it
   run under the note or into the next card?
3. Does an empty list keep the header, the count and the key tokens, so the
   screen still answers "where am I"?
4. Does the error state name the thing that failed, in the user's terms, and
   offer one way out?
5. Does the confirm land over content, with the filename visible behind it?

## Evidence boundary

A state matrix proves layout under those states. It does not prove the app can
reach them: for each state, name the input or file condition that produces it,
and if that path has never been run on the console, say so. A rendered empty
state that the code cannot actually produce is decoration.

## Where this hands off

- **From:** `ui-screen-authoring` — the screen exists before its states do.
- **To:** `quality-bar` — the grade is for the matrix, not for the demo fixture.
- **The join:** a screen judged on the fixture that looks good, which is how a `SUNSET AT THE PIER` sample string shipped as an empty state.
- **Stop:** every state row has a screen word a person would say out loud. A row with no word is a state nobody designed.
