# Visualizers — the brief, the references, and what this hardware can actually do

This file sits next to `src/vis_art.c`. It exists so no session has to guess what
the owner asked for, what the approved look is, or which techniques are ruled
out. Where this file and `AGENTS.md` or `MANIFEST.md` touch the same subject,
those two own the rule and this one owns the art direction.

## 1. The owner's words — the brief, quoted

**The graphics standard** (`MANIFEST.md` §1, added 2026-11-23, applies to every
look, not only Liquid):

> Every visualizer must have the best graphics the PS4 can produce for what it
> is: modern real-time graphics quality, matched to the console's real
> capabilities. Native output resolution, steady frame rate, smooth motion, and
> effects such as bloom, glow, depth, particles, lighting and shader-based
> rendering wherever the hardware allows. No software-rendered, low-resolution
> or low-frame-rate result if a better method exists on this hardware.

**On motion and variety:**

> Every visualizer must be dynamic and diverse… lots of on-screen action with
> lots of different elements that tie into the music in different ways.

**On the world each one lives in:**

> They should all be different in their own worlds.

**On remakes (2026-11-25):**

> I want every single visualization to be a whole new creation based on the
> prompt that was given originally for them… they should be a whole new creation
> just like those three pictures are.

**The bar (2026-11-25):**

> They should all be as visually stunning as the three that you already made that
> I approved.

## 2. The three approved references

In `design/` next to this project:

| File | What it is | What the player learned from it |
|---|---|---|
| `design/look-liquid.jpg` | a splash caught mid-crown, droplets, ripples, caustics | Liquid's water body, spray and glint |
| `design/look-particles.jpg` | a dense particle vortex, golden on teal, deep falloff | the density and glow a particle field needs |
| `design/look-neon.jpg` | a ringed planet over a neon grid, atmospheric rim light | depth, rim light, and a horizon that recedes |

These are the taste reference, not screenshots of the player. They were made at
concept quality. **No look is "done" until it stands beside them without
apologising for itself.**

## 3. What the hardware actually allows — measured, not assumed

Read these before promising a technique (full rows in `MANIFEST.md` §9):

- **R10 — no custom shaders.** Piglet ES2 on this console can only use programs
  that already exist as blobs in `libScePrecompiledShaders.sprx`. OpenOrbis ships
  no GLSL compiler and the console has no runtime compiler.
- **R12 — no per-pixel shader at all.** No raymarch, no fluid solve, no
  refraction, no true bright-pass. The GPU path can composite, blur and grade;
  it cannot invent a look.
- **R5 — the SDL present path costs 21.6–24.5 ms a frame** on every screen,
  including one that draws nothing. **R6 — no look fits 60 Hz at step 1 even on
  the host** (27.8–75.4 ms); the console multiplies host cost by 2.2–4.
- **R24 — GPU cost comes from the GPU clock**; a CPU window is only an upper
  bound. Every number names its instrument.

**The consequence, stated plainly:** the three reference images cannot be
reproduced by this player either way. Not on the GPU (no custom shaders), and not
by the software canvas at 60 fps at native resolution. What the canvas *can* do
is far better than what it currently does — layered light, real falloff, volume,
reflection, grain and grade — and that is what a remake means here. Anything that
claims more than that is a claim without a measurement behind it.

## 4. The technique menu — what actually works in this canvas

These are the primitives that make a frame look photographic. Every rebuilt look
should use several of them, not one.

| Technique | Call | Notes |
|---|---|---|
| Vertical gradient sky/water | `cv_vgrad` | 2–3 stacked gradients beat one flat fill |
| Broad atmosphere / glow | `cv_soft` | falls back to a coarse grid above radius 170 — cheap |
| Elliptical pool of light | `cv_ell_soft` | floor light, lamp pools, caustics |
| Shaded sphere | `cv_ball` | proper lambert + specular; the cheapest realism here |
| Ring / tube | `cv_ring` | haloes, glass edges, orbit paths |
| Tapered beam | `cv_taper` | shafts, rays, motion streaks |
| Polygon volume | `cv_poly` | shafts of light, drapes, silhouettes |
| Mirror | `fx_reflect` | needs the subject above the horizon line |
| Stars / dust | `fx_stars`, `art_sparks` | the difference between empty and inhabited |
| Bloom + grade + vignette + dither | `art_finish` | runs free on every look; already applied |
| Palette | `art_col(u,&r,&g,&b)` | one palette family across a look |

Cost discipline, learned the hard way: a full-screen `cv_soft` per column is
most of a frame (the crowd cost 27 ms until it was cut to 7 heads × 3 shapes);
`cv_ell_soft` and `cv_poly` at full-screen scale are the next most expensive.
Budget roughly 30 large glows or fewer per frame at step 1.

## 5. The per-look brief

Each line is the world the name buys, and what in it reacts to the music. A
rebuild replaces the old scene outright — no inherited props.

| # | Look | World | Reacts through |
|---|---|---|---|
| 0 | SPECTRUM | prism on a rock in a night sea; one beam in, a fan out | ray reach and brightness per band |
| 1 | WAVEFORM | a dark lake at night; the waveform is a glowing ridge on the far shore, mirrored in still water | ridge height, rim brightness, reflection |
| 2 | RADIAL | a lighthouse lamp room; spokes of light sweeping fog | spoke length and speed per band |
| 3 | PULSE | a beating heart of light in a flooded tunnel; rings leave it and travel the water | ring radius, brightness, water ripple |
| 4 | MIRROR | a flooded hall; the look above and its perfect twin below, one ripple apart | symmetry offset, ripple amplitude |
| 5 | BLOCKS | a shell of cubes turning over a black mirror | cube size, brightness, orbit jitter |
| 6 | SCOPE | phosphor tube drawing a Lissajous figure | the figure itself, beam glow |
| 7 | ORBIT | ringed planet, moons, neon horizon (approved reference) | ring tilt, moon positions, rim light |
| 8 | LIQUID | splash crown, droplets, ripples, caustics (approved reference) | crown height, spray count, ripple |
| 9 | NEON | neon tube sign on a wet brick wall | tube segments, buzz, puddle reflection |
| 10 | FLAG | a huge dyed silk sheet in a spotlight, backlit | fold amplitude, translucency, hem shadow |
| 11 | DANCE | club stage, front row of heads, moving lights | figure poses, beam sweeps, crowd |
| 12 | WORM | deep trench; a segmented bioluminescent animal drifting | ring brightness, photophores, current |
| 13 | WINDMILL | a field at dusk; a great mill turning against the sky | blade speed and pitch, sky colour |
| 14 | DANCE 2 | basement lab; a machine dancer under shutters | machine joints, lamp cone, mist |
| 15 | DANCE 3 | theatre proscenium; a solo dancer in a lit skirt | skirt panels, ribbon, ghosts |
| 16 | RAVE DJ | booth from behind, crowd silhouettes, lasers | lasers, strobe, crowd arms |
| 17 | TESSERACT | a centred hypercube with mirrored satellites | rotation, halo, shard orbits |

## 6. The rule for a remake

1. New scene from the name — the old function body is deleted, not tuned.
2. Use at least four techniques from §4, including one light source that the
   world justifies.
3. Build with `-Wall -Wextra`, no new warnings from `vis_art.c`.
4. Render at 1920×1080, look at the result, and fix what is small, dim or empty
   before reporting it.
5. Never claim it matches the references. Say what it does and let the owner
   judge.

## The gate

These notes are not only read by a person any more. `docs/visualizers.csv` is the
register: one row per look, with its style number, its world, whether it is still
the legacy scene, rebuilt, or one of the approved references, its budget, and the
render that proves it was looked at.

    make bench-vis    measure every rebuilt look on the host, write files/bench/visualizers.txt
    make bench-looks  measure the SHIPPING renderer, all eighteen looks at both canvases
    make check        run the gate: register complete, renders present, every rebuilt look
                      measured, and the total inside the recorded cost (tools/aaa-bar.py)

A rebuilt look with no bench line fails the gate, and so does a bench older than
the renderer it measured (`tools/check-visuals.py`).
Host numbers rank approaches; the console decides (R6/R24).
