# SYNTHWAVE — motion proof and static frame bound

**Date:** 2026-12-06
**Subject:** the CPU SYNTHWAVE look, renderer style 23, accepted as the eighth baseline look.
**Scope:** renderer work only; no SDL flush, no present, no console. This is a static
analysis plus a host calibration, not a PS4 measurement.

## Verdict first

- **Animation state: PASS.** The only per-frame table is a 24-entry bar table (about
  432 scalar operations); the sun uses a scalar beat pulse. The grid has no time term
  (`a->t`), no scroll and no table rebuild; its brightness is multiplied by `a->level`
  once per pixel (~2.07M multiplies, ~0.32 ms at 6.4 Gops). There is no per-pixel loop
  over bands, no per-frame allocation, and no frame-to-frame state that can drift.
- **Full 1080p CPU frame at 60 fps: FAIL.** A conservative lower bound is **~166 million
  scalar operations per frame**. At 1.6 GHz with an optimistic 4 IPC that is **25.9 ms**,
  before the sky/grid branch and memory effects. The 16.6 ms budget buys only about
  **106 million** operations at the same assumptions.
- **960x540: not proven.** The same lower bound is ~41 million operations (~6.5 ms at the
  optimistic assumptions), but the host measured **22.35 ms** fastest of three and no PS4
  measurement exists. A lower bound below 16.6 ms is not a pass proof.
- Therefore the motion table cannot stutter, but the 1080p renderer cannot be claimed at
  60 fps. The baseline acceptance is a visual acceptance, not a 60 fps certification.

## 1. What moves

`scene_synthwave()` uses:

| element | per-frame motion | source |
|---|---|---|
| 24 bars | 24 heights from the 48 bands, interpolated and rebuilt once per frame | `synthwave_bars()` |
| sun | disc brightness follows `a->beat`; no position change | `scene_synthwave()` |
| grid | static geometry; `a->t` is not referenced; brightness gains by `a->level` | `scene_synthwave()` grid branch |
| finish | gain, vignette, dither; no time dependence of its own | `scene_render()` |

The grid is evaluated per pixel every frame, but its geometry is static: its inverse-depth
coordinate is a pure function of `fy`, with no scrolling and no time term. It is
audio-reactive only through one `a->level` multiply per pixel. The only per-frame motion
state is the bar table, the sun beat pulse and that single level gain.

`synthwave_bars()` is called at the top of `scene_synthwave()`, so it executes a serial
guard on every pixel. The 24-entry build happens once per frame; the other 2,073,599 calls
return after the guard. That guard is loop overhead, not motion work.

## 2. CPU loops

At 1920x1080:

| loop | iterations per frame | work |
|---|---:|---|
| `scene_render` outer y | 1,080 | one scene call and one post block per row |
| `scene_render` inner x | 1,920 | 2,073,600 pixel calls total |
| `synthwave_bars` table | 24 | rebuild once per frame |
| `scene_synthwave` | 0 loops | branch on sky/grid, then bars |
| `scene_render` post | 2,073,600 | gain, rolloff, vignette, dither, store |

The 24-bar table is the only loop that exists to animate the look. The `scene_synthwave`
function itself has no loop.

## 3. Per-pixel math

At `-O2`, the host compiler emits **837 x86 instructions** in `scene_synthwave` (static
count, both branches), **304** in `scene_render`, and **9** in the wrapper. Static count is
not a dynamic count, so the proof below uses a deliberately smaller lower bound made only
of operations that execute on every pixel:

| mandatory block | conservative scalar operations |
|---|---:|
| `fx`, `fy`, bar guard, beat/level | 13 |
| bar index/fraction/edge (two sstep) | 19 |
| bar top/depth condition (two sstep) | 20 |
| bar alpha, cap, three channels | 31 |
| gain, rolloff, vignette, dither, clamp, store | 37 |
| **common lower bound** | **120** |

The sky/sun branch and the grid branch are additional. The common block alone is already
above the 51 operations per pixel that 16.6 ms buys at 1.6 GHz and 4 IPC. This is why the
bound is conservative: it omits the expensive branch, not the other way around.

### Arithmetic

```
pixels        = 1,920 × 1,080              = 2,073,600
lower bound   = 2,073,600 × 120            = 248,832,000 scalar ops
16.6 ms       = 1.6 GHz × 0.0166 s         = 26,560,000 cycles
at 4 IPC      = 106,240,000 ops
248.8 M / 106.24 M                         = 2.34 × the entire 16.6 ms budget
lower-bound time = 248,832,000 / 6.4 Gops  = 38.9 ms
```

Using a deliberately smaller, still defensible 80-operation census gives 165.9 M
operations and **25.9 ms**; that is the smallest common-path bound in this note and it
already fails. The exact number is not flattering to the 60 fps claim.

The hot operations are not exotic: the grid branch has two `fmod1` line fields and
`rim2`/`soft2`; the sky branch has a `sqrtf` and a `fmod1` for the cut phase; every pixel
then passes through the bar block and the full post block. None of this is vectorized
across pixels because `scene_render` calls the scene through a function pointer inside the
loop.

## 4. Host calibration

`tools/bench-looks.c` measures the renderer only, not flush or present. Fastest of three
on this shared host, final accepted source:

| canvas | fastest ms | spread ms |
|---|---:|---|
| 1920x1080 | **96.56** | 96.56 / 112.76 / 137.88 |
| 960x540 | **22.35** | 22.35 / 23.03 / 23.26 |

The 1920 number is 5.8× the 16.6 ms target on the host alone. The 960 number is 1.35× the
target on the host, before the console's slower cores. The host is not the console; it is a calibration that agrees with the static bound, not a
substitute for it. No PS4 measurement exists, so the static bound above is the claim.

## 5. What the proof means

- **Motion table:** 24 iterations × roughly 18 scalar operations = **432 operations**, or
  under 0.001 ms at 1.6 GHz. It cannot cause a stutter by itself.
- **Grid:** zero time-term geometry animation; one `a->level` multiply per pixel
  (~2.07M multiplies, ~0.32 ms at 6.4 Gops). The grid's per-pixel raster cost is render
  cost, paid every frame.
- **Full frame:** the 1080p CPU renderer is bound above 16.6 ms; it will drop frames at
  60 fps. It may be acceptable at 30 fps under the project's old 33.3 ms line, but that is
  a different promise and must not be called 60 fps.
- **960x540:** the lower bound is below 16.6 ms, but the host measurement is above it and
  there is no console measurement. This is not a proven pass.

## 6. What could change the result

The smallest changes that could make a 60 fps proof possible are a smaller internal canvas,
a table-driven or cached background, and wider SIMD. All of them change the product
decision, not just the code:

1. render at 960x540 and present the result at the display size;
2. keep 1080p but accept 30 fps (33.3 ms), which is the old G8 line, not the new 16.6 ms rule;
3. move the look to the GPU. The host GPU build pipeline is now functional, but no GPU
   visualizer port exists and no triangle has run on the console yet.

No code change was made for this proof. The 23-look baseline remains intact: 23 compared,
23 identical, 0 changed.

## 7. GPU pipeline status (2026-12-06)

This CPU proof and its baseline acceptance are unchanged. The separate GPU host build
chain is now functional: `opengnm-psbc` builds from the repaired Mesa tree, GFX7 shaders
compile through the `glslc`/`glslang` front end, and `FGNM00000-triangle.pkg` passes
`PkgTool.Core pkg_validate` with the GNM and VideoOut imports present.

The host `OPENGNM_GENERIC` run adds a decoded PM4 check: the triangle emits
`DRAW_INDEX_AUTO` header `0xc0012d00`, index count 3, auto-index initiator 2, TRILIST
primitive type 4, and a trailing NOP, with no predication packet. The first host capture
found an uninitialized command-buffer predication flag; `sceGnmCmdInit` was fixed and the
package rebuilt. The first standalone GPU Synthwave app is now built as
`GPUVIS00001.pkg` (MD5 `da20ab5a984388f743b8a5d3ff6c39d6`) and its clear plus
full-screen draws decode cleanly in a 23-packet host PM4 stream. This is still a host
command-stream and package result: no frame was rendered and no console was used. The
eight accepted CPU looks remain the locked baseline; the 960p CPU compromise and Option
A/B/C remain cancelled.
