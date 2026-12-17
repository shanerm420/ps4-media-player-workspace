# GPU capability sweep (`gputest/`)

A separate package that measures what the console's graphics hardware will
actually do, so a GPU claim costs one run instead of an argument.

- Title id **BREW00201**, its own content id, its own icon. The media player is
  not involved and cannot be broken by it.
- Package: `files/GPU-Capability-Sweep-BREW00201.pkg`, 6,619,136 bytes,
  MD5 `4a85c3a536d36bf10775d921715a02d9`, build id `v1.00-725ee5438285`,
  16/16 package checks.
- Source: `gputest/sweep.c` (one file), `gputest/Makefile`, `gputest/font8x8_basic.h`.
- **It is packaged `CATEGORY = gde`, on purpose.** Piglet, the console's OpenGL
  ES, only initialises in a system-application package; from a normal game
  package (`gd`) it dies at `eglGetDisplay` with `Out of memory!`. Two sources:
  flatz's write-up ("just need to set CATEGORY to gde") and the PS4GL_GNM README.
  The first build of this tool was `gd` and would have failed on the console.
  The packaged `param.sfo` is read back out of the `.pkg` and checked for this.
  **The media player is `gd`, so it can never host Piglet as it stands** — see
  `docs/GPU-PIVOT.md` §3.

## It failed once, and why

**v1 of this package installed and the console refused it at launch:** *"Cannot
continue using the application. The data for the following application is
corrupted."* The tool was never run; the packaging was wrong.

The cause was found by comparing this Makefile with `_scratch/gpu-test/bloom102`,
a GPU package the console has actually launched (BREW00102). Three differences,
any one of which is enough:

| | v1 (refused) | v2 and the launched packages |
|---|---|---|
| SELF PAID | `0x3800000000000011` | `0x3800000000000035` (the browser's) |
| authinfo | none | the fixed 0x100-byte `AUTHINFO` blob |
| `sce_sys/about/right.sprx` | absent | present in the gp4 |

Also aligned to the launched recipe: `ATTRIBUTE` 18/0, `FORMAT obs`,
`SYSTEM_VER 1020`. The icon is now the sweep's own - v1 wore the player's icon,
which is why the corrupted tile showed the player's artwork.

**v2 fixed that and was then refused by the program, not the package:** installed, launched, crash `CE-34878-0`, log empty. Ranked causes and the Round 10 repair: `APPENDIX-PROBLEMS.md`.

**v3 is the Round 10 repair:** no SDL at all (the screen is an EGL window surface, the UI canvas a textured quad), `scePigletSetConfigurationVSH` called before `eglGetDisplay` the way the working sample does, and the log unbuffered with a first line written before any module loads. It lives at **`/data/Alpha PS4 test kit/gpu-sweep.log`**, the folder the GPU probes already use. **Built and host-walked; not yet run on the console.** `check-pkg` passes 16/16 on both v1 and v2, so the gate
cannot see this class of fault: it reads structure, not signature.

## Install and run

1. FTP `GPU-Capability-Sweep-BREW00201.pkg` to `/data/pkg/` (port 2121).
2. On the console: Settings → Debug Settings → Package Installer → Hdd.
3. Launch **GPU Capability Sweep** from the home screen. It starts by itself.
4. Wait. The progress screen names the test and the step; it moves on alone.
   Expect roughly 3–6 minutes. Do not close it.
5. It ends on a two-page results table (auto-advancing, 7 s a page), then stays
   on page 2. Take a photo or read it on screen.
6. The log is written to `/data/gpu-sweep.log` and `/data/gpu-sweep.json`,
   one line per step, flushed as it goes — a crash or a power cut still leaves
   every step that ran.

## What it measures, in order

Easy first, so a crash late still leaves useful numbers.

| # | test | what the number means |
|---|---|---|
| 1 | own GLSL shader | can the driver compile GLSL at runtime? the driver's own message is logged verbatim |
| A1 | empty frame | clear-only cost at 1280/1600/1920 |
| A3 | output resolution | 960…2560 wide, one textured quad |
| B1 | layers at 1080p | 1…32 stacked full-screen quads (overdraw) |
| B2 | texture taps | same ramp, read as fetches per pixel |
| B3 | target 8-bit / half-float | 256…2048 target plus one quad, in both formats |
| B4 | banding by precision | the same gradient through 8-bit and half-float |
| D1 | feedback 8-bit / half-float | ping-pong between two targets at 480/960/1920 |
| D2 | pass chain | 1…8 full-screen passes a frame |
| D3 | bloom levels | 2…5 downsample/upsample levels |
| E1 | triangles | 1,000…1,000,000 in one draw |
| E2 | textured sprites | 100…50,000 in one draw |
| F1 | upload per frame | 480/960/1920 RGBA upload each frame |
| F2 | readback to CPU | `glReadPixels` at the same three sizes, and whether it comes back black |
| G2 | composite scene | feedback + noise passes + downsampled bloom + sprites, dialled 10…200% |
| H1 | texture memory | allocate 1…64 × 1 MB targets |
| H2 | EGL window present | last: a real window surface and `eglSwapBuffers`, the only stage that takes the picture |

Each step: 30 warm-up frames, then 120 measured frames. A step already over
25 ms is measured over 40 instead, so the watchdog never eats a good answer.
The step batch is 8 frames with one `glFinish`, because a per-frame `glFinish`
measures the round trip (13–14 ms here) and not the work.

Breaking point: median over 33.3 ms, or the 1% worst over 50 ms, or an error, or
12 s inside one step. The headline per test is the **largest load that held
60 fps** and the **largest that held 30 fps**.

## Reading it

- `comfortable` — held 60 fps at the largest step tried
- `usable` — held 30 fps
- `marginal` — never reached 30 fps
- `blocked: <reason>` — could not run; the reason word is the code
  (compile, modules, display, config, context, link, target, readback, timeout,
  memory, black)

A number is evidence for **the model in the header line only**. Base and Pro
runs produce two rows, never a ratio.

## What is verified where

Verified here, on the host (`make -C gputest host-run`): the stepping logic,
the breaking points, the watchdog, the adaptive frame count, every failure path
and reason code, the JSON and the log format, and the report and progress
screens rendered at 1280×720, 1920×1080 and 2560×1440 and looked at.

Verified at build: the package passes `tools/check-pkg.py` 16/16 (SFO keys,
content id, CNT magic, the source hash inside `eboot.bin`).

**Not verifiable without the console**: whether the driver compiles GLSL at all
(test 1), what a pass costs through Piglet, whether a pbuffer context comes up,
what readback costs, and whether the report's own frame cost differs from the
player's present path. Those are the five things the run is for.
