---
name: ps4-look-review
description: Accept or reject a remastered visualizer look against its design and its frame budget. Use when a bundle of new looks arrives from another agent, or when deciding whether a rebuilt look ships.
---

# Judging a visualizer look

A look is accepted on two things and nothing else: it is the design, and it fits
the budget. Neither is decided by reading the diff, and neither is decided by the
author's own numbers.

## 1. Never take the bundle on trust

The author reports a bench figure and a frame. Both are checked here, in this
tree, from the bytes they sent:

1. Fetch the bundle, apply `src/vis_art.c` (it is usually a wholesale
   replacement, ~11,000 lines), and build the host preview.
2. Build: `make -C preview build/preview CFLAGS="-O2 -std=c11 -Wall -Wextra"`.
3. Render each look on its own, in a fresh process, at 1920x1080. The project
   has used `one 13 <style> 1280 720` for this; mode 12 is the same look in the
   music screen's box, mode 13 full screen.

If a frame does not reproduce, the look is not reviewed - it is reported.

## 2. Compare against the design, not against the last version

The references are `files/round9/designs/<nn>-<name>.jpg`. Put the render beside
the design and name what is missing in the picture's own terms: material, light,
composition, scale. "Sparse", "flat" and "reads as X instead of Y" are usable
findings; "could be better" is not.

The three defects that rejected PULSE are the model, and each names a thing you
can point at: ribs floating as detached hoops instead of a bore in concrete; a
tangle of white threads where the design has a hot core; a plain vertical beam
where the design has a banded reflection.

A look that fixes the three named symptoms but still has no light in the room has
learned the list, not the standard. Say so.

## 3. Measure it, three runs

- The bar is the console's ceiling: **33.3 ms a frame** at 1080p, of which the present
  path spends 21.6-24.5 ms, so the work has 8.8 ms (`docs/AAA-BAR-2026-11-30.md` §2).
  G8's 50 ms host line is the floor a look must clear to be worth reviewing, not the
  target; `tools/aaa-bar.py` holds each look's recorded cost and only lets it fall.
- Run the bench three times; report the spread, not one number. A first read
  over the bar and two under it is a look at the edge, not a pass.
- Host numbers **rank** looks; they do not predict the console. The host is
  several times faster and has no flip wait. Never carry a host millisecond into
  a claim about the console.
- `make bench-vis` writes the bench line, and `check-visuals` fails when
  `src/vis_art.c` is newer than that line - so re-run the bench after every
  change, or the gate is measuring code that no longer exists.

## 4. Gate, then record

```sh
make bench-vis
make status          # if STATUS.html is older than the rules files
make check           # must exit 0
```

`make check` reports the visualizer gate as "18 registered, N rebuilt, 0
problems". A rebuilt look with no bench line is a failure, not a pass.

One ledger row per look, in this repository's format, written the turn the
verdict is reached. If the bundle ships its own `docs/LEDGER.md`, **absorb its
rows into this one** - it was created because the published tree has never
carried that file, and applying it over this copy would replace the project's
history. That happened once; do not let it happen twice.

## 5. What the verdict may claim

- Accepted: the frame reproduces here, it matches the design on the named
  elements, and three bench runs sit under the bar.
- Not yet: everything about the console - the present path, the real frame time,
  thermals, how it looks on a television.

## 6. Where this hands off

- **From:** `ps4-screen-render` — same dimension, same frame number, or the comparison is between two different things.
- **To:** `quality-bar` for the level and `hardware-test-log` for what may be claimed about it.
- **The join:** a look that measures well and reads wrong, because pixel statistics pass a frame the eye rejects (the `vis-art-layers` failure).
- **Stop:** two rounds of review. A third means the design comp is wrong, not the render.
