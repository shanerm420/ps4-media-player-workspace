# GPU visualisers — morning brief (2026-12-02)

## The one-paragraph version

The GPU path is proven on your console (59.9 fps at 3840×2160 with bloom and 2×
supersampling, from your own log). All **22 visualisers** are now written as
per-pixel shaders in one kernel — no CPU frame is involved anywhere — and the
whole set compiles into a single 81.9 KB GCN shader that builds and packages
cleanly. Every look is rendered on the host from that same shader source, so the
pictures in `preview/looks-gpu-sheet-1.png` and `-2.png` are the shipping code.
Nothing has been run on the console yet, and the player still ships the CPU
renderer until you approve the look of the GPU set.

## What to do in the morning (5 minutes)

1. Install `gpu-proof/packages/PS4GL-Vis.pkg` (MD5 `af9331f04f316997013a9d983d5753cd`;
the two earlier builds that died are `d8ce4a5ebe37bda897becc56a4b2a0c1` and
`0d660813c320ba2818fd190284764a19`). The capture now runs after 120 presented
frames and no longer uses `malloc`, so the looks appear whatever the capture
does.
2. Launch it. Before the show starts it saves **one screenshot per look** to
   `/data/ps4gl/captures/` (22 PPMs, 960x540, at a fixed clock t=3.1 so they line
   up with the host frames). It then cycles as before: **Cross** next look,
   **Square** 2×/1× supersampling, **R1** capture again, **Options** quit.
3. FTP `/data/ps4gl/captures` off the console and send me that folder (or a zip).
   Then I compare what the GPU drew with what the host drew from the same shader
   (`tools/compare_captures.py`) and fix only what is actually different. After
   that, verifying a look no longer needs the console at all.
4. Also send `/data/ps4gl/log.txt`: each second it writes
   `vis: look=NAME ss=2 59.9 fps`, which is the per-look cost on real hardware.
5. Keep / kill / close-but-wrong is still your call, but with the captures I can
   at least see what you are seeing.

## The 22 looks, and where each one stands

| # | look | what it is now | state |
|---|------|----------------|-------|
| 0 | PULSE | ray-cylinder tunnel, water plane with reflection, embers | strong; wall could use finer texture |
| 1 | RAIN | window, brick reveal, running glass, two lamps, bolt on the beat | good; bolt is subtle |
| 2 | AURORA | three vertical curtains over a lake, stars, ridge | good; contrast could rise |
| 3 | SOLAR | granulation, limb darkening, spot with filaments, prominence arcs | strong |
| 4 | ORBIT | banded planet with atmosphere, neon survey grid to the horizon | good; grid thin at distance |
| 5 | NEON | wet alley in one-point perspective: shop window with a customer, pink tube, cyan blade, bulbs, drizzle | good |
| 6 | SPECTRUM | 40 bars from the low band, colour by height, floor reflection | strong |
| 7 | WAVEFORM | phosphor trace, graticule, ghost | strong |
| 8 | SCOPE | Lissajous drawn as 48 segments over a graticule | strong |
| 9 | WINDMILL | six silhouetted blades against a hot sky | good; simple |
| 10 | TESSERACT | 16-vertex 4-cube, 4D rotation, perspective divide | good |
| 11 | FLAG | backlit silk with real folds, weave, hem light | strong |
| 12 | BLOCKS | shell of cubes over a black mirror | good; cubes read as cubes now |
| 13 | MIRROR | colonnade of arches over a pool that reflects the same colonnade | strong |
| 14 | RADIAL | lamp drum, eight spokes, galleries, beam, wet floor | strong |
| 15 | LIQUID | crown splash, nine sheets, droplets, ripples | strong (stylised) |
| 16 | WORM | continuous segmented body on a sine path, silt | good |
| 17 | DANCE | three figures, two lamps, rim light, floor | good; figures are stylised |
| 18 | DANCE2 | one large figure, warm/cold rim | good |
| 19 | DANCE3 | three figures against a slat wall of light | good |
| 20 | RAVE | DJ behind a booth, four beams, a crowd of heads | good (stylised) |
| 21 | CIRCUIT | board macro: copper buses, gold pads, chip with pins and a die, running signal | good |

## How it is built and checked

* Kernel: `gpu-proof/PS4GL_GNM/samples/vis/shaders/vis.frag` (one function per
  look, one dispatch on `u_look`; uniforms reach only the entry point and the
  builtin set is `shaders/lmvlib.h`, so `sin/cos/exp/smoothstep/mod/atan` are
  defined in the file).
* Host: `samples/vis/main.cpp` cycles looks and logs fps.
* Build gate: `python3 PS4GL_GNM/build.py vis` compiles the shader on every
  build; a driver limitation is a compile error, never a black screen.
* **Verification without hardware:** `tools/render_looks.py --all` translates
  the shader with the project's own `glsl2cl.py`, compiles that translation for
  x86 with the GPU's flags (`-cl-std=CL1.2 -cl-single-precision-constant`) and
  calls the same `lmv_main` per pixel (`tools/hostshot.c`). No look is
  reimplemented, so a host frame is a frame of the shipping shader.
* Environment: `source env.sh` at the repo root. The sandbox lost its LLVM
  after a restore, so clang 18 now lives in `$HOME/llvm18` (with the Debian
  bullseye `libtinfo5` unpacked in `/tmp/tinfo5`) — no root, and the Ubuntu
  18.04 build needs tinfo5 for terminal support.
  `export PATH="gpu-proof/bin:$HOME/llvm18/bin:$PATH"`,
  `OO_PS4_TOOLCHAIN="$HOME/openorbis/PS4Toolchain"`,
  `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`,
  `LD_LIBRARY_PATH="$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu"`.

## What looking at the frames caught (and no gate could)

1. AURORA rendered black: the ridge mask was an increasing smoothstep, so it
   painted everything *above* the horizon black.
2. PULSE read as a target: ribs were screen-space rings. Replaced with a real
   ray-cylinder intersection and a reflected water plane.
3. SOLAR's prominences were complete rings across the disc; now arcs.
4. ORBIT's rungs aliased into dots at the horizon; now faded by depth.
5. RAIN's facade windows were plates; now 44×26 at 4.5% brightness.
6. NEON's windows were ellipses and its blade floated; rebuilt with a wall.
7. The dancers and the DJ were invisible: `Figure` returned a near-black colour
   and was mixed by its own luminance. It returns a mask now, and the caller
   applies silhouette + rim light.
8. WORM was a string of beads; it is a distance-to-polyline body now.
9. FLAG had no folds (a cosine that never left its mid range); fold phase now
   drives displacement and shading together.

## Next work, in priority order

1. **Console run of the lab** (above) — the per-look fps and your keep/kill list.
2. **Integrate into the player**: replace `src/gpu_vis.c`'s dead Piglet path with
   this kernel; feed the four audio bands from the existing analysis; map
   `docs/visualizers.csv` order onto `u_look`; keep the CPU renderer as fallback
   and as the "no GPU" path; Settings gains nothing new.
3. **The last rough edges**: NEON's glow is clipped into a triangle by the
   converging walls at the vanishing point; BLOCKS still reads flatter than the
   cubes it draws; AURORA's water is a thin strip rather than a lake.
4. **PULSE's wall**: multi-scale grime and a proper waterline.
5. **Measure**: once the lab runs, the fps line per look is the budget for how
   much more each look can afford at 2× supersampling.

## Honest limits

* Nothing here has been seen on a television. The host renderer matches the
  shader's arithmetic, not the GPU's precision or the TV's tone mapping. The lab
  can now read the screen back (`glReadPixels`) and dump the frames it drew, so
  the GPU's own output can be compared - but the TV's tone mapping and the
  panel's gamma still only show up in a photograph of the screen.
* The player is untouched: `Ultimate-Media-Player-v203.pkg`
  (`08a16dfeb5ff765c467a10abf02c1fc0`) still renders on the CPU.
* The lab package is 6.3 MiB and holds the shader plus the driver; it is not the
  player's renderer yet.
