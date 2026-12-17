# Look brief — everything a look-building agent needs, in one place

Written 2026-11-27 for the agent building visualizer looks, and for the person
accepting them. Read `docs/VISUALIZERS.md` first: it owns the art direction, the
approved references, the technique menu and the eighteen per-look briefs. This
file owns the *transfer* — the inputs, the skills, the budget, the commands, and
what may be claimed at the end.

If this file and `AGENTS.md` or `MANIFEST.md` disagree, those two win.

## 1. What you are being asked to make

Eighteen looks live in `src/vis_art.c` (`vis_style_name()`, `src/spectrum.c:398`).
The owner's standing standard, quoted in `VISUALIZERS.md` §1, is the bar:

> Every visualizer must have the best graphics the PS4 can produce for what it
> is: modern real-time graphics quality… native output resolution, steady frame
> rate, smooth motion, and effects such as bloom, glow, depth, particles,
> lighting and shader-based rendering wherever the hardware allows.

Three concepts were approved as the taste reference and sit in `design/`:
`look-liquid.jpg`, `look-particles.jpg`, `look-neon.jpg`. **No look is done until
it stands beside them without apologising for itself** — and no look is claimed
to match them, because it cannot (see §5).

A remake is a **new scene from the name**, not a tuned old one: the old function
body is deleted. `VISUALIZERS.md` §5 names the world each name buys and which
element in it is allowed to react to the music.

## 2. The inputs, with what they currently are

| input | what it is | current state |
|---|---|---|
| `src/vis_art.c` | the rasterizer, the quality ladder's drawing side, all eighteen looks | 11,653 lines; md5 `0a5e0d8d2542b1b74a2a74986817cd41` on 2026-11-27. Take your own reading — this hash is a starting point, not a promise |
| `docs/visualizers.csv` | the register: one row per look — style, world, status, budget, the render that proves it was looked at, and a `retired` reason where that comp never reached this archive | 18 looks, 19 lines with the header |
| `docs/VISUALIZERS.md` | art direction: brief quotes, references, technique menu, per-look briefs, the remake rule | the source of truth for *what the look is* |
| `design/look-*.jpg` | the three approved references | concept quality; the taste bar, not a screenshot |
| `src/spectrum.c` | FFT, band energies, beat/tempo — what a look may react to | `ps4-visualizer-music` is the contract; do not add analysis without it |
| `docs/DESIGN-SYSTEM.md` | tokens: colour roles, spacing, type ramp | a look declares its own palette through `art_col()`; the *chrome* tokens are not yours |
| `docs/LEDGER.md` | every attempt and what it proved | append by absorption — never replace this file (§7) |

## 3. The nine skills, in load order

These are the account tier — registered in `docs/ACCOUNT-SKILLS.md`, eight of
them with no playbook in this tree. Load them in this order; each one answers a
different question and skipping one produces a specific, familiar failure.

| skill | what it decides for a look | the first question it asks |
|---|---|---|
| `art-fundamentals` | composition: notan, five values, focal mass, edges | where is the one thing the eye lands on, and what are the five values? |
| `vis-art-layers` | how to read the design comp — as layers, not as an image | what is the front layer, and what is behind it? |
| `look-lighting` | key, fill, back; one motivated source; warm/cool separation | what is the light source in this world, and what does it justify? |
| `exposure-values` | black point, clipping budget, gamma, contrast ratio | what is black here, and what is allowed to clip? |
| `motion-phrasing` | phrases and accents instead of frame-by-frame reactivity | what happens once every four bars, and where is the stillness? |
| `ps4-visualizer-music` | the analysis contract: bands, beats, refraction limits | which measured band drives this element, and what is its decay? |
| `photosensitive-safe` | flash, area, saturated red and stripe thresholds | how many full-screen flashes per second, and over what area? |
| `fullscreen-osd` | the transient overlay over full-bleed art | does the chrome survive the brightest frame? |
| `ps4-look-review` | acceptance: design match and frame budget, measured here | does the frame reproduce, and does it sit under the bar three times? |

`build-proof` (assurance) is not in that list because it is not about the look:
it is how you prove the frame you measured came from the code you just wrote.
Use it every time you quote a number.

## 4. The budget, and the two numbers that are not negotiable

- **The ceiling is a 1080p frame holding 30 fps — 33.3 ms — and 8.8 ms of it is
  all this project draws**, because the present path spends 21.6-24.5 ms
  (`docs/AAA-BAR-2026-11-30.md` §2). That is the bar now; the old 50 ms host
  proxy is the floor a look must clear to be worth reviewing at all, not the
  target. `tools/aaa-bar.py` holds each look's recorded cost and only lets it
  fall.
- **Chrome and menus hold ≤ 33.4 ms (2 vsyncs)** — already measured on the music
  list. A look does not get to spend the chrome's budget.
- Host numbers **rank** looks; the console **decides**. No look fits 60 Hz at step
  1 even on the host (27.8–75.4 ms, R6), and the console multiplies host cost by
  2.2–4 (R6), with a 21.6–24.5 ms present floor on every screen (R5). A host
  millisecond is never quoted as a console millisecond, and a CPU window is an
  upper bound on GPU cost, not a measurement of it (R24).

Consequence you must design inside, not around: `R10` no custom shaders (only
precompiled blobs exist on this console) and `R12` no per-pixel shader at all —
no raymarch, no fluid solve, no true bright-pass. The canvas can composite, blur
and grade. It cannot invent a look. A proposal that needs a shader is a proposal
for a different console.

## 5. The commands

```sh
# build the host preview
make -C preview build/preview CFLAGS="-O2 -std=c11 -Wall -Wextra"

# render one look full screen, fresh process, 1920x1080-class canvas
LD_LIBRARY_PATH=$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu:$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu/pulseaudio \
SDL_VIDEODRIVER=dummy ./preview/build/preview one 13 <style> 1280 720

# mode 12 is the same look inside the music screen's box; 13 is full screen
# measure every rebuilt look and write the bench line
make bench-vis

# the gate: register complete, renders present (or retired with a reason), every
# look measured on the shipping
# renderer, and the total inside its recorded cost (tools/aaa-bar.py)
make check
```

`<style>` is 0–17 in the order of `VISUALIZERS.md` §5. A frame that does not
reproduce here is not reviewed — it is reported.

## 6. What done means, in numbers

A look is finished when all six are true, and not before:

1. Rendered at 1920x1080 and **looked at**, at least twice, at different scales.
2. At least four techniques from `VISUALIZERS.md` §4, including one light source
   the world justifies.
3. `make bench-looks`: measured on the shipping renderer at both canvases, inside its
   recorded cost in `files/bench/aaa-bar-baseline.txt`, spread reported rather than one
   figure. G8's 50 ms host line is the review floor; the ceiling is 8.8 ms of work.
4. A named element reacts to a measured band, with the mapping stated in one line.
5. A register row in `docs/visualizers.csv` and a render path that exists. A
   `retired` reason is the honest record of a comp that is not in this archive;
   it is never done, and the gate fails the row the moment the render returns.
6. Its **target image** is chosen and recorded — one frame per look, at both
   canvases, the frame the look is judged by (gate B in `docs/AAA-BAR-2026-11-30.md`).
7. Its cost is recorded in `files/bench/aaa-bar-baseline.txt` and `make check`
   exits 0 with the visualizer and AAA-bar gates reporting it.

Anything short of that is `not yet`, which is a legitimate state and the only
honest one for a look nobody has seen on a television.

## 7. What you must not do

- **Do not change any look that was not named in the request** (hard rule 11).
  Eighteen looks share one rasterizer; a helper tuned for yours is a change to
  all of them.
- **Do not replace `docs/LEDGER.md`.** If your bundle carries its own, its rows
  are absorbed into the project's, because this tree has never carried that file
  from a bundle and applying it over the copy would erase the history. This has
  happened once.
- **Do not quote a console figure.** No look has been run on hardware since v138;
  every number in this tree today is host-only.
- **Do not rename a look, its world, or its style number.** The register and the
  owner's brief are keyed on all three.
- **Do not map SHARE** (hard rule 6) and do not touch the app icon or chrome
  (hard rule 5).
- **Do not report a look as accepted.** Acceptance is `ps4-look-review`'s, run in
  this tree, on your bytes; a maker's own verdict is evidence about the maker's
  machine (G16).

## 8. The evidence boundary, and the stop rule

Everything here is a **host ranking**. The console has not run a look since v138;
fourteen packages were built without a hardware row, and v154 is built and gated
but has never run. So the strongest sentence available to you is "it renders, it
reproduces here, it is under the bar on the host, and it reads as the design" —
nothing about frame rate on hardware, thermals, or how it looks on a television.

**Stop at two review rounds.** A third round on the same look means the design
comp is wrong, not the render: take it back to `intent-to-concept` and re-derive
what the name is supposed to buy.

## Where this hands off

- **From:** `docs/VISUALIZERS.md` — the art direction and the per-look briefs.
- **To:** `docs/skills/ps4-look-review.md` for acceptance, then `quality-bar` for
  the level and `hardware-test-log` for what may be claimed.
- **The join:** a bundle whose frames reproduce here but whose design match is
  argued from pixel statistics — the `vis-art-layers` failure, where a look
  measures well and reads wrong.
- **Stop:** two review rounds, or the budget, whichever comes first.

## Fourth round — four new looks, from the beauty bar (2026-12-02)

The owner asked for the PULSE quality on every look, and for new looks that fit
the same package. These four are written first, because a look without a brief is
a pattern. Each is judged against its comp in `files/design/comps/18..21-*.png`
and must bench under 30 ms at 960x540, the way PULSE does after its tables.

| look | world | what makes it this and not a pattern |
|---|---|---|
| AURORA | curtains of light over a frozen lake | two or three vertical curtains, each a fold in depth; a sharp star field; the shuffle order is the curtain's drift, the beat is its brightness |
| RAIN | a city window at night | rain running down glass in real streaks (gravity, not noise), bokeh of the lights beyond, one lightning pulse on a strong hit |
| SOLAR | the surface of a star | granulation cells that convect, a dark spot group, a coronal loop off the limb; the low band heats the loop |
| CIRCUIT | a board at night | traces as real routes with corners and vias, a signal travelling along them, solder points catching the light |

Not in scope: emblems, text, or anything borrowed from a product's identity.
