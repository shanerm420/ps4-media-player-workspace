# GPU Visualizers (`gpuvis/`) — **WITHDRAWN, do not install**

> **Withdrawn 2026-12-03.** This was a second package, and the project ships
> exactly one: `Ultimate-Media-Player-vNNN.pkg`, with every visualization inside
> it. The owner's instruction of 2026-12-03 is recorded in
> `docs/WORKING-PROCESS.md` §1 and §6. `files/GPU-Visualizers-BREW00202.pkg` is
> **not a deliverable**: it is not part of the player, it is not to be installed,
> and it does not ship. The code and the facts below stay in the tree as
> knowledge for the next project — retail Piglet runs one generic precompiled
> shader and cannot compile authored GLSL, which is the finding that matters.
> The rest of this file is kept as the record of how the package was built and
> what it would have measured.

The player's visualizers are drawn by a CPU rasterizer. At 1080p that is the one
thing no amount of tuning turns into a 60 fps budget, and the tree has carried a
Piglet renderer (`src/gpu_vis.c`) that **nothing ever called**: the player
packages `CATEGORY = gd`, and Piglet only starts in a `gde` package. This
package is the experiment, built the way this project's own GPU rule requires —
one effect, its own package, its own title id, so a crash cannot touch the app
that has to work.

- Title id **BREW00202**, content id `IV0000-BREW00202_00-GPUVIS0000000000`,
  `CATEGORY = gde`.
- Package: `files/GPU-Visualizers-BREW00202.pkg`, 6,619,136 bytes,
  MD5 `0bfea4e97e3c1383e3b987fe462eff81`, build `v1.00-19d5872db178`,
  **26/26** package checks.
- Source: `gpuvis/main.c` (timing and log), `gpuvis/Makefile`,
  `gpuvis/make-icon.py` (the tile, with its digest sidecar), and the renderer
  itself, `../src/gpu_vis.c` — compiled from the player's own tree so the
  experiment and the player cannot drift.

## What it does

Initialises Piglet the way the working sample does (`scePigletSetConfigurationVSH`
before `eglGetDisplay`), then runs all 18 look parameter sets for 30 warm-up
frames and 24 timed blocks of 8 frames each, with one `glFinish` per block:

    median / mean / min / max ms, and the implied fps, per look

Eight frames per `glFinish` is the sweep's rule, not a preference: a per-pass
`glFinish` measures the round trip here (13–14 ms) and not the work.

Log: `/data/Alpha PS4 test kit/gpu-vis.log`, falling back to
`/data/gpu-vis.log` and then the working directory. It is line-buffered and the
first line is written before any module loads, so a crash still leaves the last
look that ran.

## What it does not do — and this is the honest part

**It cannot draw authored art.** Retail Piglet has no GLSL compiler
(`docs/GPU-PIVOT.md` §1, verified on hardware by two other projects), so the only
shaders available are the precompiled PSSL blobs Sony ships. Every one of the 18
looks is the *same* generic warp/glow shader driven by four uniforms. That makes
this a proof of the pipeline — a frame budget and a present path on real
hardware — and **not** a replacement for the hand-drawn CPU looks. Anyone who
says the GPU makes the looks better today is selling something: it makes them
faster and plainer.

The route that would put authored shaders in the player is PS4GL_GNM (MIT, GLSL
compiled to GCN offline, runs as `gd`). It is ranked first in `GPU-PIVOT.md` §4
and costs 1–2 days for a triangle plus our canvas as a quad. Nothing of it is
built here.

## Install and run

1. FTP `GPU-Visualizers-BREW00202.pkg` to `/data/pkg/` (port 2121).
2. On the console: Settings → Debug Settings → Package Installer → Hdd.
3. Launch **GPU Visualizers** from the home screen. It starts alone.
4. It runs ~4 minutes: 18 looks, about 3.3 s of timed frames each.
5. Read `/data/Alpha PS4 test kit/gpu-vis.log`. If the screen stays black, the
   log's `init FAILED` line is the answer, and it names which step failed.

## What is verified where

Verified here, at build: the package passes `tools/check-pkg.py` **26/26** (SFO
keys and values, content id and title id, the `gde` category, the tile and its
digest, the CNT container, every hash and signature the packager wrote, and the
source hash inside `eboot.bin`). Both objects compile warning-free with
`-Wall -Wextra` against the real toolchain headers.

**Not verifiable without the console**: whether Piglet comes up at all in this
package, what a look costs in milliseconds, whether the present path works with
this window id, and whether the blobs named `texmap/v_2.vert` and
`texmap/f_2.frag` exist in this firmware's `libScePrecompiledShaders`. The log
answers all five, in that order.
