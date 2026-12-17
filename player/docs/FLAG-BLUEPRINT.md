# FLAG — architectural blueprint (approval required)

**Date:** 2026-12-06
**Status:** blueprint only. No FLAG code has been written.
**Style:** FLAG, renderer style 10, current register row in `docs/visualizers.csv`.
**Comp:** `files/design/comps/10-flag.jpg`, 1392x752.
**Existing targets:** `files/design/targets/10-FLAG-1920.png` and `10-FLAG-960.png`.

The current FLAG target is a pale, vertical white sheet with edge glow and star-like dust.
The comp is a deep red silk drape on a black stage: a hard beam from above, a catenary top
edge, heavy folds, a cool blue rim on the right, and a floor pool. The current frame reads
as a rectangle, not cloth. This blueprint replaces the cloth, not the style number or the
look name.

The current renderer measures 123.73 ms at 1920x1080 and 30.83 ms at 960x540 (fastest of
three, renderer only). The mood table puts FLAG at **mean +32.3, peak +20.8** against the
comp: too bright and too hot. The comp proxy measures mean 17.0, dark 90.8%, light 1.8%;
the current target measures mean 49.2, dark 66.9%, light 7.3%. The redesign must darken the
stage and concentrate the hot value in the silk, not spread it across the frame.

## 1. What the look is

A performance of light on cloth, not a national flag.

- A single sheet of dyed silk hangs from a high batten, its top edge a broad catenary.
- The sheet falls in deep vertical/diagonal folds, with the left side lifted by the beam
  and the right side turning away into a cool blue edge.
- One hard key from above left; the beam is visible in the air; dust turns in it.
- The fabric is backlit where it is thin: the transmitted light is hottest at the top
  ridge and the hem, and the folds go to near-black between them.
- A black stage floor takes a broken red reflection under the hem. No stars, no wall
  texture, no flagpole.
- Motion is a slow sway. The beat lifts the transmitted light briefly; the level opens the
  beam. There is no scrolling grid and no per-pixel noise animation.

Composition:

| element | placement |
|---|---|
| cloth | x 0.20–0.80, top edge y 0.10–0.22, hem y 0.84–0.88 |
| beam | from x 0.50 at the top, widening downward; peak on the upper-left fold |
| blue rim | right edge, x 0.76–0.84, below y 0.35 |
| floor | y 0.86–1.0, red reflection under the hem |
| focal mass | one lit fold at x 0.42–0.55, y 0.20–0.40 |

The current frame's white rectangle and star field are removed. The comp's red is the
identity of the look; a white silk version would be a different look.

## 2. Functions and dependencies

### Public entry

```c
uint32_t *look_flag_render(int w, int h, const LookAudio *a);
```

Keep the existing name and signature. The `s_looks[]` entry stays `{ "FLAG",
look_flag_render }`. No other look is touched.

### New internal functions

```c
#define FG_MAX_W 1920
#define FG_MAX_H 1080

static void flag_build_tables(int w, int h, const LookAudio *a);
static inline float flag_fold(int x, int y);
static inline float flag_weave(int x, int y);
static void scene_flag(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b);
```

`look_flag_render()` builds the tables, then calls the shared shell:

```c
flag_build_tables(w, h, a);
return scene_render(scene_flag, w, h, a, 0.50f, 1.05f);
```

This keeps the existing grade, vignette and dither. It deliberately removes `kit_frame()`
from FLAG: the full bloom pass is a large part of the current cost and the comp's glow can
be carried by the beam, the hem and the silk's transmitted light.

### Dependencies reused

| dependency | use |
|---|---|
| `SceneFn` | type of `scene_flag` for `scene_render` |
| `scene_render` | pixel loop, gain, rolloff, vignette, dither |
| `buf_get` | the output buffer; no new framebuffer allocation |
| `lut_build`, `kit_build` | existing process-level setup called by `scene_render` |
| `soft2`, `sstep`, `rim2` | beam, hem, edge and glow falloffs |
| `clamp01`, `rolloff`, `RGB` | output conversion |
| `sinf`, `cosf` | table build only, O(w+h), never in the pixel loop |
| `LookAudio` | `a->t`, `a->level`, `a->beat` |
| `docs/...` | no new external library, no GPU, no SDL |

No `sinf` in the pixel loop. No `mote()` called three times per pixel. No bilinear `ntex()`
per pixel. No `kit_frame()` bloom.

## 3. Memory layout

All storage is static; the pixel loop performs no allocation.

```c
static float s_fg_u1s[FG_MAX_W], s_fg_u1c[FG_MAX_W];
static float s_fg_u2s[FG_MAX_W], s_fg_u2c[FG_MAX_W];
static float s_fg_v1s[FG_MAX_H], s_fg_v1c[FG_MAX_H];
static float s_fg_v2s[FG_MAX_H], s_fg_v2c[FG_MAX_H];
static float s_fg_weave[256];
static float s_fg_dust[64 * 64];
```

Approximate static footprint:

| table | bytes |
|---|---:|
| four `u` tables at 1920 | 30,720 |
| four `v` tables at 1080 | 17,280 |
| weave table | 1,024 |
| dust table | 16,384 |
| **total** | **~65 KB** |

The existing output buffer is `w * h * 4` bytes (8.3 MB at 1080p), owned by `buf_get`; this
design adds no second framebuffer. `w > FG_MAX_W` or `h > FG_MAX_H` is a logged refusal,
not a silent overrun.

## 4. Fold tables

The current cloth evaluates two `sinf()` expressions per pixel. The replacement is a
table-built sum of sines:

```
fold1 = sin(u*25 + 0.55*sin(v*3.4 + sway) + sway)
fold2 = sin(u*39 - v*2.2 + sway*1.7)
fold  = 0.70*fold1 + 0.46*fold2
```

Use angle addition:

```
sin(A + B) = sin(A)cos(B) + cos(A)sin(B)
```

`sin(A)`, `cos(A)` are per-column tables; `sin(B)`, `cos(B)` are per-row tables. The two
components give four u/sin-cos arrays and four v/sin-cos arrays. The pixel loop becomes:

```
fold = 0.70*(u1s[x]*v1c[y] + u1c[x]*v1s[y])
     + 0.46*(u2s[x]*v2c[y] + u2c[x]*v2s[y]);
```

The table build is O(w+h) and runs once per frame because `sway` changes. The pixel loop
has no trigonometric call.

## 5. Frame path

```
look_flag_render(w,h,a)
  guard w/h
  flag_build_tables(w,h,a)          // O(w+h), once
  scene_render(scene_flag,w,h,a)    // existing shell
    for y in 0..h-1
      for x in 0..w-1
        scene_flag(fx,fy,a,&r,&g,&b)
        grade/vignette/dither/store
```

`scene_flag` order:

1. black stage and floor pool;
2. beam cone and its air glow;
3. silk mask (`u`,`v` inside the cloth);
4. table fold, shade, key, weave, edge, hem glow;
5. floor reflection under the hem;
6. write RGB.

The current `look_flag_render` direct loop is replaced; `kit_frame()` is not called.

## 6. Cost model and the 16.6 ms gate

Per-pixel mandatory work in the proposed design:

| block | conservative scalar operations |
|---|---:|
| fx/fy, u/v, table indices | 10 |
| fold from four table pairs | 12 |
| shade/key/weave | 10 |
| silk mask, edge, hem glow | 10 |
| beam/stage/floor | 12 |
| three channels | 12 |
| `scene_render` post | 30 |
| **total** | **~96** |

At 1920x1080:

```
2,073,600 × 96 = 199,065,600 scalar ops
1.6 GHz × 16.6 ms = 26,560,000 cycles
at 4 IPC = 106,240,000 ops
199.1 M / 106.24 M = 1.87× the budget
optimistic bound = 31.1 ms
```

The 1080p design therefore **fails the 16.6 ms rule** before any branch or memory effect.
It cannot be approved as a 1080p 60 fps CPU look. The old 50 ms G8 line is a different
promise and does not satisfy the A-Team's new rule.

At 960x540:

```
518,400 × 96 = 49,766,400 scalar ops
/ 6.4 Gops = 7.8 ms optimistic lower bound
```

This is the only CPU canvas with a plausible 16.6 ms static bound. It is still a lower
bound, not a console proof.

## 7. Approval gate

The A-Team must choose one branch before any FLAG code is written:

**A — recommended: 960x540 internal canvas, 60 fps target.** Use the existing
`10-FLAG-960.png` as the native target. The 1920 target would be a presentation upscale,
or the register row would need an explicit resolution note. This is the smallest change
that can approach 16.6 ms on this renderer. The look must be judged at 960.

**B — 1920x1080, 30 fps.** The static bound at 1080p is over 16.6 ms; this branch is
honest only if the target is 33.3 ms (30 fps), which is the old G8 line, not the new rule.
Do not call it 60 fps.

**C — 1920x1080, 60 fps, GPU.** The GPU path is paused until a console is available. No
shader or GPU app work is done now. This is the only branch that can promise 1080p 60 fps
in principle; it is not a CPU look.

If the A-Team wants native 1080p and the 16.6 ms rule simultaneously, the CPU raster path
is not the right vehicle. The blueprint does not pretend otherwise.

## 8. Acceptance checks after approval

1. For branch A, the selected canvas has a static bound at or below 16.6 ms with the table
   and post costs included; for B, the bound is at or below 33.3 ms and is labelled 30 fps;
   C needs its own GPU proof. The bound is written down before code.
2. The cloth reads as red silk, not a white rectangle: catenary top, deep folds, hard beam,
   blue rim, floor pool; no star field.
3. The fold loop has no `sinf`, `mote` or `ntex` per pixel; table build is O(w+h).
4. No new allocation in the frame loop; static tables fit the footprint above.
5. The frame is looked at at the selected canvas and at 1920/960 witnesses if required.
6. The accepted baseline remains 8 accepted / 15 captured; FLAG's own status changes only
   after the A-Team accepts the new frame.
7. No other visualizer changes.

No code has been started. Waiting for branch A, B or C.
