---
name: ps4-screen-critique
description: Critique a rendered app screen the same way every time — hierarchy, type ramp, spacing, accent, materials, actions and the 960 floor — and report findings as location, severity and smallest fix. Use after building a screen and before saying it looks right.
---

# Critiquing a screen

A critique is worth something only if the second one is shaped like the first.
This runs in a fixed order, and an earlier level failing is not offset by later
levels being tidy.

Render first (`ps4-screen-render`): 1920x1080 and 960x540, fresh process, one
frame each. You cannot critique what you have not looked at.

## The order, and why

1. **Where am I.** The section's name, its colour and its one number should
   answer that before the eye reads a single row.
2. **What does the eye land on first.** It should be the thing the screen is for:
   the running track, the preview, the selected row. If it lands on a label, a
   heading or a bright rectangle, hierarchy is wrong.
3. **Type.** Every size comes from the ramp - 14, 18, 22, 26, 34, 44, 60, 92.
   A size that is not on it is a finding even when it looks fine, because the
   next screen will pick a different off-ramp number.
4. **Spacing.** Multiples of 4; gaps that group, not gaps that merely separate.
   Uneven gutters between the same kind of thing is the most common tell.
5. **Accent.** One accent per section, from that section's own colour, used for
   the thing you are on and the one number that matters. A second saturated
   colour competing with it is a finding.
6. **Materials.** Translucent slabs with a lit lip, soft shadow, hairline rules.
   A 1 px box drawn around anything, or a plate that reads as opaque black, is a
   finding - sample the pixels down a panel rather than trusting the eye.
7. **Actions.** Each action sits on the thing it acts on; nothing appears twice;
   no screen shows a prompt for a button that does nothing there.
8. **The floor.** At 960x540: nothing collides, nothing clips, nothing overlaps
   its own value or its own plate. The layout must hold; if the small type mushes
   at 7 px, say that too - it is a limit, not a pass.

## Evidence boundaries, stated before the findings

A frame proves layout, hierarchy, type, colour and the states it happens to show.
It does not prove that a key does anything. Every action drawn on a screen has to
be checked against `main.c`'s key handling before it can be called correct - the
project has already shipped a prompt bar full of keys that were inert on half the
screens, and that is the failure this line exists to stop.

A frame also does not prove the console: no frame time, no present path, no
television.

And this playbook does not grade. It finds defects; `quality-bar` turns them
into a level, and the two are separate on purpose — a screen can have three
minor findings and still be `good`, and one blocker and not be `acceptable`
at all, however tidy the rest is.

## The findings

Each one is a location, a severity and the smallest fix that resolves it. Never a
score, never "could be better", never a taste judgment dressed as a defect.

| severity | means |
|---|---|
| blocker | unreadable, colliding, clipped, or a prompt for a key that does nothing |
| major | the eye lands wrong, or the same action appears twice |
| minor | off-ramp size, uneven gutter, accent used twice |
| polish | smaller than the above, and still worth the line |

## Tells this project has already produced

- Panels painted near-opaque black by a shading loop whose alphas summed to full
  - it reads as "dark theme" until the pixels are sampled.
- Shoulder-button tokens drawn as four empty rings: the glyph set has no shape
  for L1, R1, L2, R2, L3 or R3, so the token has to name the button.
- An adjust affordance jammed against the value it changes, because the arrow was
  placed relative to the value's width instead of beside it.
- A section tag repeated on every row of a list that is entirely that kind of
  thing ("VIDEO" on a videos list) - redundancy the charter asks to be named.
- A picture or a visualizer drawn at design units on a canvas that is not 1920
  wide, landing up and left of its own frame.

## What the critique may conclude

Either "no findings at these sizes, except the stated limits", or the table
above. "Looks good" is not a conclusion, and neither is a list of findings
without a fix beside each one.

## Where this hands off

- **From:** `ps4-screen-render` — the frames to critique, at both canvases.
- **To:** `quality-bar` — a critique produces a level, and the lowest unsatisfied cell sets it.
- **The join:** a grade with no defect list: "good, except…" and nobody owns the except.
- **Stop:** every finding as location, severity and the smallest fix. Stop when the fixes are smaller than the findings.
