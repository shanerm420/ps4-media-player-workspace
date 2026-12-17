# Build checklist — every graphic the project needs

The owner's instruction (2026-11-25): *make a checklist of everything that goes
through the AI to generate images, and a full checklist of everything the build
needs graphically — visualizations, backgrounds, lighting, effects — so the parts
can be assembled like a puzzle and ticked off as they are done.*

Target: **PS4, PS4 Pro and every PS4 variant.** They share one firmware baseline,
so firmware is the common denominator and nothing is written for a single model.
The *measurement* console is the one in `MANIFEST.md` §7 — a PS4 Pro on 12.52 with
GoldHEN v2.4b18.14 — so numbers are reported for that machine and the code stays
variant-neutral. Both readings are true and neither replaces the other.
This console carries real graphics work: native 1920×1080, bloom, glow, depth,
particles, lighting. Software-only, low-resolution output is not acceptable where
the hardware can do better (`AGENTS.md`, graphics standard).

Work down this list top to bottom. Tick an item only when the file exists and has
been looked at. Anything unticked is not done, whatever else is true.

**Paths:** `assets/...` in this document means the archive's `assets/` folder
(`files/assets/`), which holds the generated plates — the project's own `assets/`
holds the rendered screen mockups. `design/...` is project-relative.

---

## A. The generation recipe (applies to every plate)

Every image asset in this project is made the same way. It is the method that
produced the approved icon (`design/icon-v7-1024.png`), and it is not optional.

1. **Write the plate, not the screen.** Never ask the model for a finished
   interface. It garbles type (`MUS1G`, `NJSG` were real outputs) and invents
   buttons. Ask for one piece of *material or light* on a plain field.
2. **No text in the prompt's output.** Say it three ways: `NO TEXT`, `no
   letters`, `no logos`. If a word must appear, code sets it in the type ramp.
3. **No emblem, ever.** The PS4 mark comes from `src/emblem.png`. It is never
   redrawn, never re-lettered, never "cleaned up" by a model.
4. **One sheet, many frames.** For anything used as a grid or a row of thumbs,
   generate a single 3×3 contact sheet with a consistent key light, then cut it in
   code (`_cell()` in `tools/mockups.py`). Nine frames per plate, never reused in
   one screen.
5. **Chain the passes.** Keep the previous render as the input and change **one
   thing** per pass, naming in the prompt both the change and the details that
   must not move. Photoreal → density → light → motion-detail → balance.
6. **Check the corners of every render.** Two plates came back with a small blue
   glyph watermark in the upper left, and one contact sheet merged two frames
   into a single cell. Name "no watermark, no glyph in any corner" in the prompt,
   then look at all four corners and every cell before accepting.
7. **Light with a direction.** Cold blue key upper-left, faint warm amber fill
   lower-right, deep clean blacks, bloom only from emissive sources. Every plate
   in the set obeys this, which is why they read as one product.
7. **Save the source render, not just the output.** `files/assets/<name>.jpg` is
   the input for the next pass; `design/<name>-vN.png` is the deliverable.
8. **Look at it before ticking it.** A file on disk is not a finished asset.

---

## B. Identity and shell

| # | Item | File | Status |
|---|------|------|--------|
| B1 | Icon, approved (5-pass chain) | `design/icon-v7-1024.png`, `icon-v7-512.png`, `icon-v7-160.png` | **done** |
| B2 | Icon installed into the build | `sce_sys/icon0.png` (v7, 512 px) | **done** |
| B3 | Wordmark lockup (ULTIMATE / MEDIA PLAYER) | drawn in code | done |
| B4 | Emblem asset, untouched source | `src/emblem.png` | done |
| B5 | Home room plate (wet floor, machined seams) | `assets/room-floor.jpg` | done |
| B6 | Haze plate for the air above the floor | `assets/haze.jpg` | **done** |
| B7 | Chrome frame / focus-ring bevel material | `assets/chrome.jpg` | **done** |
| B8 | Panel noise + brushed-metal tile texture | `assets/noise.jpg` | **done** |
| B9 | Glass diffuser overlay for neon seams | `assets/glass.jpg` | **done** |

## C. Section doors (six)

| # | Door | File | Status |
|---|------|------|--------|
| C1 | Pictures — prints on a glass shelf | `assets/door-pictures.jpg` | done |
| C2 | Music — warmed vinyl, gold waveform | `assets/door-music.jpg` | done |
| C3 | Videos — film reel in its beam | `assets/door-videos.jpg` | done |
| C4 | Files — drive bay | `assets/door-files.jpg` | done |
| C5 | Settings — meshing gears | `assets/door-settings.jpg` | done |
| C6 | Dedication — sealed envelope on plinth | `assets/door-dedication.jpg` | done |

## D. Content plates (contact sheets, nine frames each)

| # | Sheet | Feeds | Status |
|---|-------|-------|--------|
| D7 | Performer pose sheet A — nine dance poses, photoreal body on black | `assets/dancers-a.jpg` | **done** |
| D8 | Performer pose sheet B — a second body, different build | `assets/dancers-b.jpg` | **done** |
| D9 | Theatre soloist pose sheet (chroma) | `assets/dancers-c-chroma.jpg` | **done** |
| D10 | Soloist, single frame, headroom | `assets/soloist-solo.jpg` | **done** |
| D11 | DJ, single frame from behind, headroom | `assets/dj-solo.jpg` | **done** |


| # | Sheet | Feeds | Status |
|---|-------|-------|--------|
| D1 | Photographs | Pictures grid, 15 tiles | done |
| D2 | Album artwork | Music wells, Videos thumbs | done |
| D3 | Film stills | Videos rows + continue cards | **done** |
| D4 | File glyph tiles (steel, 9 symbols) | Files list | **done** (two cells repeat) |
| D5 | Control tiles (knob, lever, grille…) | Settings rows | **done** (two cells repeat) |
| D6 | Dedication plinth and light | Dedication screen | **done** (`assets/dedication-plinth.jpg`) |

---

## E. Visualizers — all eighteen, reimagined

Every style keeps its **world**, its name and its existing motion code. What
changes is how the world is *made*: the environment becomes a generated backdrop
plate with real light and depth, and the code draws the motion, particles and
bloom over it. Nothing is scrapped; nothing is renamed.

For each style the plate is: the world, empty of the moving element, lit with the
house key (cold blue upper-left, amber lower-right), 16:9, `NO TEXT`.

| # | Style | World | Plate to generate | Status |
|---|-------|-------|-------------------|--------|
| E1 | SPECTRUM | prism on a night sea | night sea, low horizon, wet reflections, empty centre | **done** |
| E2 | WAVEFORM | lake at night | still lake, far shore, mist, mirror surface | **done** |
| E3 | RADIAL | lighthouse lamp room | glass lamp room interior, iron ribs, sea beyond | **done** |
| E4 | PULSE | flooded tunnel | flooded service tunnel, receding arches, water line | **done** |
| E5 | MIRROR | flooded colonnade | colonnade standing in shallow water, reflections | **done** |
| E6 | BLOCKS | cube shell over black mirror | dark mirror void with a faint shell horizon | **done** |
| E7 | SCOPE | phosphor tube | CRT face, phosphor glass, room darkness behind | **done** |
| E8 | ORBIT | ringed planet over neon grid | gas giant over an infinite grid plain | **done** |
| E9 | LIQUID | splash crown and ripples | dark pool surface, still, ready to be broken | **done** |
| E10 | NEON | wet brick alley with tube sign | wet alley, brick, empty sign housings | **done** |
| E11 | FLAG | backlit silk in a spotlight | empty backlit stage, hard spotlight cone | **done** |
| E12 | DANCE | club stage | club stage from the floor, haze, empty deck | **done** |
| E13 | WORM | deep trench animal | abyssal trench wall, particulate water | **done** |
| E14 | WINDMILL | field at dusk | dusk field, ridge line, empty sky | **done** |
| E15 | DANCE 2 | basement lab dancer | concrete basement, strip lights, empty floor | **done** |
| E16 | DANCE 3 | theatre proscenium solo | proscenium arch, empty boards, red drapes | **done** |
| E17 | RAVE DJ | booth from behind with lasers | empty booth, crowd silhouette, laser haze | **done** |
| E18 | TESSERACT | centred hypercube | black chamber with a faint grid floor | **done** |

Motion that stays in code for every one of these: log-spaced spectrum bands,
per-band beats with a ~150 ms refractory and geometric decay, interpolation
between audio packets, automatic gain, the existing bloom pass, and the
MilkDrop-style warp-feedback once the GPU path is verified.

## F. Lighting and effects passes (code, not plates)

| # | Effect | Where | Status |
|---|--------|-------|--------|
| F1 | Bloom on emissive sources only | renderer | exists, tune per world |
| F2 | Soft volumetric cone for spotlights | `fx_cone()` in FLAG | **done, wired in C** |
| F3 | Water reflection pass (vertical flip + ripple) | `fx_reflection()` in MIRROR | **done, wired in C** |
| F4 | Particle field with depth sorting | `fx_particles()` in FLAG + WORM | **done, wired in C** |
| F5 | Parallax on backdrop plates (2 layers) | `vis_motion.parallax()` | **done, one defect** |
| F6 | Plasma/arc detail on emissive seams | `fx_plasma()` on both rails | **done, wired in C** |
| F7 | Vignette + grain, matched to the plates | `fx_grain()`, every look | **done, wired in C** |

## G. Build and ship gates

| # | Gate | Command | Status |
|---|------|---------|--------|
| G1 | Toolchain bootstrapped | `bash ~/bootstrap-toolchain.sh` | per machine |
| G2 | All checks green | `make check` | **green 2026-11-25** |
| G3 | Icon written to `sce_sys/icon0.png` | copied at 512 px, rebuilt into v127 | **done** |
| G4 | Plates packaged as textures | no asset step exists in the `Makefile`; `assets/` is copied as-is | **outstanding** |
| G5 | Handover package | `files/Ultimate-Media-Player-v138.pkg` | **built, gated, not run** |
| G6 | Identity unchanged | `TITLE_ID := BREM00001`, `CONTENT_ID := IV0000-BREM00001_00-ULTIMATEMEDIA000` | **holding** |
| G7 | Console run + log pulled | one-trip rule | per round |

---

## H. Progress log

- **2026-11-25 (evening)** — Stage 3 built: effects behind the flag, package
  `v126`, MD5 `cda8dc6aea73c6b844c7dae53800a456`. Trap recorded: `make handover`
  names the file from `PKGVER`, which is a separate variable from `VERSION`, so a
  version bump must change both or the package is delivered under the old name.
- **2026-11-25** — checklist created. Icon approved (B1). All six doors (C1–C6),
  the room plate (B5) and two content sheets (D1, D2) are done and composited
  into the seven screens. Visualizer plates E1–E18 are the current run; F and G
  follow, in order.

**Batch 1 (2026-11-25):** E1 SPECTRUM, E2 WAVEFORM, E10 NEON generated, viewed and
ticked. E1 composited into `files/mockups/07-visualizer-spectrum.png` by
`tools/vis_preview.py` — plate underneath, bars and HUD drawn in code — which is
the pattern every other world follows.

**Batches 2–6 (2026-11-25):** all eighteen worlds generated, viewed and ticked —
E3 RADIAL, E4 PULSE, E5 MIRROR, E6 BLOCKS, E7 SCOPE, E8 ORBIT, E9 LIQUID,
E11 FLAG, E12 DANCE, E13 WORM, E14 WINDMILL, E15 DANCE 2, E16 DANCE 3,
E17 RAVE DJ, E18 TESSERACT. Contact sheet: `files/mockups/worlds-18.png`.

Three plates came back with defects and are re-opened, not accepted:

- **E8 ORBIT** — a small blue glyph watermark sits in the upper left.
- **E18 TESSERACT** — same watermark, and the chamber is too empty to carry a
  hypercube: needs wall seams and a lit grid floor.
- **E9 LIQUID** — the framing reads as a bucket rim rather than an open pool;
  needs a lower, wider surface with no rim in shot.

**Fixed (2026-11-25):** E8 ORBIT re-rendered clean; E9 LIQUID re-rendered as an open
surface with no rim in shot, then exposure-lifted 2.1x in code because the render
came back underexposed; E18 TESSERACT re-rendered with a lit grid floor and wall
seams, and its corner watermark patched out with a blurred crop of clean wall.
All eighteen are accepted. Proof: `files/mockups/worlds-fixed.png`., viewing each before ticking it,
and wire the first batch into a preview composite so the look can be judged
before any of it is written into the C renderer.


---

## I. The build run, in order — the step chain

This is the whole remaining build as a dependency chain. Each step names what
unblocks it, so a halt is always a known wait on a named thing and never a pause
to decide. Work runs top to bottom; nothing skips ahead of its dependency.

**Progress:** B6–B9 shell materials generated and wired into the screens (haze veil
under everything, chrome strip along every tile's top edge, glass halo on the
focused tile). Stage 2 started: F2, F3 and F7 exist as reviewed reference code in
`tools/vis_preview.py` and produce `files/mockups/08-vis-*.png`; F4, F5, F6 remain.

**Stage 2 complete (2026-11-25):** F4 particles, F5 parallax and F6 plasma are
built and rendered over DANCE, WORM and PULSE (`files/mockups/09-*.png`). Tuning
that came out of looking at them: particles were halved in count and size because
they read as snow; plasma arcs are clamped to the two chrome rails (±5 px) instead
of wandering across the frame; the dancer needed three width passes plus a lit
core instead of one thin stroke.

**Dancers are people (2026-11-25):** the stick-figure performer is gone. DANCE and
DANCE 2 now composite a real body from a generated pose sheet — `dancers-a.jpg`
(woman, nine dance poses) and `dancers-b.jpg` (heavier build, nine poses), both
shot on pure black with a blue rim so an additive composite keys the background
out without a mask. `performer()` in `tools/vis_motion.py` cuts a cell, scales it
to the stage, and re-applies a halo so the body is lit by its world. Previews:
`files/mockups/09-dance*.png`. Rule recorded in `docs/DESIGN-PROCESS.md` and
`docs/ASSET-PIPELINE.md`: no stick figures, wireframes or mannequins, ever.

**Chroma matte (2026-11-25, after two failed attempts):** the first performer pass
keyed on luminance — additive over black. Looking at the result proved that wrong:
dark clothing vanishes (DANCE 3 lost the skirt, RAVE DJ lost his jacket), and on a
bright floor the body turns into a ghost. The sheets are now generated on flat
chroma green (#00B140) and keyed properly: green excess becomes the alpha,
`MinFilter(5)` erodes the spill halo, the green channel is clamped to the other
two (despill), and the body composites solid over the plate. Proven on DANCE 3 and
RAVE DJ. Luminance keying is struck from the method.

**Both fixed at the source (2026-11-25):** the DJ and the soloist are now single
frames — `assets/dj-solo.jpg` and `assets/soloist-solo.jpg` — shot on flat chroma
with headroom above the raised arms and space on both sides. No grid, no cells, so
no boxing and no clipped fists. `performer()` takes either a sheet cell or a whole
single frame, and both go through the same chroma key, despill, erosion and
contact shadow. DANCE 3 and RAVE DJ now hold a full standing body.

**One lesson worth keeping:** the keying branch was gated on the filename
containing "chroma", so the new solo files silently fell through to luminance
keying and came back as green boxes with a see-through figure. Gate masking on
*what the asset is*, never on what it is called.

Two defects found by looking at the result and not yet fixed: the performer has no
contact shadow, so DANCE 2 reads as hovering above the floor — the port needs an
elliptical shadow under the feet, sized by stance; and the figure has to be scaled
per world (DANCE 0.44 of frame height on the stage, DANCE 2 0.46 in the basement),
because one scale does not fit both rooms.

**Known defect to fix at the port:** the two-layer parallax leaves a faint
horizontal transition where the near layer is feathered in. The ramp needs more
than one stop, or the seam band has to be blurred after compositing.

Two bugs found and fixed in the reference code, worth remembering when it is
ported: grain applied as a raw noise add floods the frame (it must be scaled and
added around mid-grey, offset -128), and the reflection pass needs the source
cropped before the flip or it samples the wrong half.

**Stage 1 — shell materials (no dependency).**
1. B6 haze plate, B7 chrome bevel, B8 panel noise, B9 glass diffuser, generated as
   tiles not frames. Unblocks: F7 composite, and the chrome weight on every screen.
2. Write them into `tools/mockups.py` as the tile bevel, the veil above the floor
   and the seam overlay. Unblocks: final screens.

**Stage 2 — effects, code side, on the host (depends on Stage 1 only for F7).**
3. F3 water reflection: vertical flip plus a ripple warp, as a function over a
   plate. First consumer: MIRROR, then PULSE, SPECTRUM, WAVEFORM.
4. F2 volumetric cone: additive gradient with noise, for FLAG, DANCE 3, RAVE DJ.
5. F4 particles: depth-sorted points with per-depth size and blur.
6. F5 parallax: two plate layers, near and far, offset by focus.
7. F6 plasma on UI seams: the icon's arc language, small and sparse.
8. F7 vignette plus grain, matched to the plates.
   Each of these lands in `tools/vis_preview.py` first, which is the reference
   implementation and costs nothing to change.

**Stage 3 — into the C renderer behind a flag (depends on 2–8 being settled).**

*Status 2026-11-25:* the effects are ported into `src/vis_art.c` inside
`#ifdef VIS_PLATE_FX` (`fx_rand`, `fx_add`, `fx_reflection`, `fx_particles`,
`fx_cone`, `fx_plasma`, `fx_grain`), and `make VIS_PLATE_FX=1` is the only way to
compile them — a plain `make` is byte-for-byte the build that shipped. The block
passes `gcc -fsyntax-only -Wall -Wextra` against stubs. `fx_reflection` is wired
into the MIRROR scene; `fx_grain`, `fx_cone`, `fx_particles` and `fx_plasma` are
written but **not yet called** — the call sites are art_finish (grain), art_flag
(cone), art_dance/art_worm (particles) and the frame rails (plasma). **Built 2026-11-25:** `make VIS_PLATE_FX=1 handover` compiles and packages, producing
`files/Ultimate-Media-Player-v127.pkg`, 6,619,136 B,
MD5 `bee5723a020bb945540ff1ad812e13cb` (v126, MD5 `cda8dc6a…`, is the same build
without the icon swapped in). Verified that the define reaches the
compiler (`make -n VIS_PLATE_FX=1` shows `-DVIS_PLATE_FX`, a plain `make` does
not), and that a plain `make clean && make` still builds and packages — the flag
off path is intact. Warning still outstanding: `fx_plasma` is defined but unused,
which the compiler reports as an unused function; it gets its call site when the
frame rails are textured.

**Trip sheet:** `docs/CONSOLE-TRIP-2026-11-25.md` — the exact FTP path, install
source, the five styles to sit on and for how long, the exact log lines to send
back, and what each outcome decides.

**Nothing here is a console result.** The package is built, not installed and not
run; the frame-time measurement that decides promotion has not happened.
9. Port the settled effects into `src/vis_art.c` / `src/gpu_vis.c` behind a build
   flag, defaults unchanged so a regression cannot reach a shipped package.
10. `make check` green, then `make handover` for a test package.

**Stage 4 — the console trip (needs the owner; one trip, batched).**
11. One package carries: the flagged effects, the plates as textures, and the
    frame-time probe. One install, one log pull. This is the single measurement
    gate; host numbers rank, console numbers decide.
12. Read the log: per-style ms/frame at 1920×1080, step=3. Under 16.6 ms holds,
    over budget is cut by detail, not by resolution.

**Stage 5 — promote what measured well (depends on 12).**
13. Flip the flag for the styles that held their budget; leave the rest on canvas.
    Record each decision and its number in `MANIFEST.md` §9.

**Stage 6 — identity and ship (depends on 13 for the icon's timing only).**
14. Write `design/icon-v7-1024.png` to `sce_sys/icon0.png`, rebuild, verify the
    icon in the package, then `make handover`.
15. Identity gate: `TITLE_ID := BREM00001`,
    `CONTENT_ID := IV0000-BREM00001_00-ULTIMATEMEDIA000`, file named
    `Ultimate-Media-Player-vNNN.pkg`.
16. The package ships only after `make check` passes (R23). No exceptions.

**The only two waits in the chain:** the console trip at step 11, and the owner's
verdict at 13. Everything else is work with no decision in it.
