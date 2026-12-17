# Standalone GPU Visualizer — app brief

**Date:** 2026-12-06
**Status:** final build is complete and host-validated: `GPUVIS00001.pkg`, `CATEGORY gde`,
MD5 `23c0e3471ce3d63b54451f82618e5ca8`, SHA-256
`f2f63791d416be50822244bd76b15f9abb8f0e02af0c18208c36465c1f092740`, with the EOP select
`02` (write-confirm plus interrupt) baked into the packet. The earlier `da20...` build's
GFX7 PSBC shaders and 23-packet PM4 decode remain valid for the shaders and the draws;
the final build was not re-decoded on the host, and its one new packet-level artefact is
the EOP instruction in the linked ELF. No console was used and no GPU frame has been
rendered; this is a package and command-stream result.
**Scope:** a separate OpenGNM application, built beside the CPU media player. The player's
eight accepted looks and its one shipped package are not changed by this app.
**Evidence:** `gpu-proof/opengnm-probe/REPORT.md`, the upstream `freegnm-examples`
triangle/cube, and `opengnm-psbc`. Upstream hardware claims are marked as upstream, not
ours.

## 1. Decision

Build a **standalone GPU visualizer app**: one package, one title id, one VideoOut owner,
one GNM renderer. It is not a `look.c` integration, not a Piglet/GLES2 app, and not the
withdrawn `GPU-Visualizers-BREW00202.pkg` experiment.

The first scene is **SYNTHWAVE**, ported from the CPU look accepted as the eighth baseline
accept (renderer style 23). The GPU app reproduces the composition with a shader; it does
not call or link `rebuild/look.c`. The CPU frame remains the visual reference, and the
eight accepted CPU looks remain regression gates.

The first build is a **60-second graphics proof**, not a media player:

- full-bleed 1920x1080 (720p fallback from the reported mode), 60 Hz VideoOut;
- no menus, text, cover art, video or audio device;
- 24 bars driven by a deterministic in-app 24-band envelope;
- clean exit after 60 seconds, plus a fatal-screen path for a failed GNM setup.

Audio transport and live FFT are **stage 2**. Putting audio playback in the first build
would add a decoder, an AudioOut clock and a second source of failure before the GPU frame
has ever run on the console. The first question is whether this app can own GNM and
VideoOut and draw the look; answer that first.

### Ownership and the second package

The project's normal delivery rule is one package, the media player. This app is a
deliberate amendment for the GPU proof: a second package, installed separately, never
inside the player. The player still ships one package. Record the amendment in
`MANIFEST.md` §5 before the first app build, under G10 (a new project gets its own project
files and inherits this project's evidence standard).

VideoOut and GNM are single-owner resources. **The GPU app and the CPU player must not run
at the same time.** "Side by side" means two packages in the product line, one launch at a
time, not two presenters on one console. The app must fail cleanly if VideoOut cannot be
opened rather than fight the player for the display.

## 2. What the app looks like

The screen is the CPU SYNTHWAVE frame, full-bleed, with no player chrome:

- deep violet sky, a purple horizon glow and a faint horizon line;
- a striped sun centered at x `0.500`, y `0.500`, radius `0.155`, with warm center,
  magenta limb and 23 horizontal cut bands;
- a perspective grid below y `0.580`, receding to the horizon, cool blue lines warming
  toward the camera;
- 24 vertical bars standing on the horizon, in front of the sun, translucent enough that
  the cut sun reads through them; heights from the 24-band envelope; a small nonzero floor
  so the row still reads in silence;
- a finish vignette and gain, but no separate bloom pass in the first shader. The sun halo
  is analytic; screen-space bloom is a later decision, not a hidden requirement.

The app starts to a black frame, loads shaders and targets, then draws. On a fatal error it
clears red, holds for five seconds, writes the reason to the log and exits. It does not
show a black screen forever.

Target resolution is the mode reported by VideoOut. The app accepts 1920x1080 and
1280x720; it does not upscale a smaller target and does not invent a mode. It requires a
16:9 mode; anything else is logged and refused rather than stretched.

Motion is deterministic in the proof: a built-in eight-second phrase, with the sun pulse and
bar heights repeating. That makes a captured frame comparable between runs. Live audio in
stage 2 replaces the envelope source without changing the renderer.

## 3. Package and naming

| field | value |
|---|---|
| Title | `GPU Visualizer` |
| Title ID | `GVIS00001` |
| Content ID | `IV0000-GVIS00001_00-GPUVISUALIZER000` |
| Version | `1.00` |
| Category | `gde` |
| Package | `GPUVIS00001.pkg` |
| Test log | `/data/Alpha PS4 test kit/gpuvis.log`, then `/data/gpuvis.log` |
| App root | `/app0/` |
| Shaders | `/app0/assets/shaders/synth.vert.sb`, `/app0/assets/shaders/synth.frag.sb`, `/app0/assets/misc/clear.frag.sb` |

`gde` is the category, not `gd`: this is a Video Service Native App, and the package is
signed with the recipe already proven by a package that launched on this console (PAID
`0x3800000000000035`, the 0x100-byte authinfo blob, `sce_sys/about/right.sprx`,
`ATTRIBUTE` 0, `FORMAT obs`, `SYSTEM_VER` 1020). The earlier reasoning that `gde` was
unnecessary for OpenGNM was a guess about Piglet, not a measurement; the record is that a
`gde` package built with the `gd` recipe was refused by the console as corrupted data.

The build order is part of the recipe: the identity SFO is written with `gd`, `create-gp4`
runs, and only then is `CATEGORY` set to `gde` in the SFO the packager reads. On this
toolchain `create-gp4` was measured to leave the SFO byte-identical, so it cannot revert
the category here; the order is kept because a generator that rewrites `param.sfo` would,
and because the SFO the packager reads must be the last write. The player's eight accepted
CPU looks and its runtime modules are not modified.

The package contains `eboot.bin`, `sce_sys/param.sfo`, `sce_sys/icon0.png`,
`sce_sys/about/right.sprx`, the two runtime modules `sce_module/libc.prx` and
`sce_module/libSceFios2.prx`, and the three `.sb` files. Use the same fake-signing recipe
as the working opengnm hardware smoke (`create-fself --paid 0x3800000000000011`), not the
player's PAID value copied blindly. Use `PkgTool.Core` and the same `pkg.gp4` layout as the
smoke; run the package checker before handing it over.

## 4. GNM context and frame loop

The app follows the working triangle/cube path, reduced to one color target and one
full-screen draw. The smoke's zero-count draw is the submission probe; this app adds the
raster path.

### 4.1 Startup, in order

1. Write `gpuvis: start` to stdout, `sceKernelDebugOutText` and the log before loading
   anything that can fail.
2. Allocate **64 MiB** of direct memory with
   `sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), 64 << 20, 2 << 20,
   ORBIS_KERNEL_WC_GARLIC, &offset)`, then map it with
   `sceKernelMapDirectMemory(&base, size, ORBIS_KERNEL_PROT_CPU_READ |
   ORBIS_KERNEL_PROT_CPU_RW | ORBIS_KERNEL_PROT_GPU_READ |
   ORBIS_KERNEL_PROT_GPU_WRITE, 0, offset, 2 << 20)`.
   The 64 MiB is a ceiling, not a target: two 1080p color targets, command buffer, shader
   code, uniform buffer and labels fit with headroom. No per-frame allocation.
3. `sceVideoOutOpen(0, ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL)`.
4. `sceVideoOutGetResolutionStatus`; require a 16:9 width/height. Log both.
5. Create the flip equeue, `sceVideoOutSetFlipRate(handle, ORBIS_VIDEO_OUT_FLIP_60HZ)`,
   and `sceVideoOutAddFlipEvent(queue, handle, NULL)`.
6. Create **two** color render targets at the reported size with
   `GNM_FMT_R8G8B8A8_SRGB` and `gnmGpuMode()`, following `initcolortarget()`:
   `gpaFindOptimalSurface(GPA_SURFACE_COLORDISPLAY, ...)`, `gnmCreateRenderTarget`,
   `gnmRtCalcByteSize`, allocate from the mapped block, `gnmRtSetBaseAddr`.
7. Register both targets with VideoOut as tiled buffers, following
   `displayctx_setrts()`: `sceVideoOutSetBufferAttribute(&attr,
   ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB, ORBIS_VIDEO_OUT_TILING_MODE_TILE,
   ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9, w, h, gnmRtGetPitch(rt))`; assign
   `rtaddr = gnmRtGetBaseAddr(rt)` first, then
   `sceVideoOutRegisterBuffers(handle, i, &rtaddr, 1, &attr)`.
   The render target and scan-out format must agree; do not register a linear CPU buffer
   for a tiled GPU target.
8. Allocate one command buffer of `GNM_INDIRECT_BUFFER_MAX_BYTESIZE`, aligned to
   `GNM_ALIGNMENT_BUFFER_BYTES`, from the mapped block. Call
   `sceGnmCmdInit(cmdmem, cmdsize, NULL, NULL)`; `gnmCmdInit` is the same call under the
   opengnm compat alias.
9. Load the three `.sb` files through the same parser used by `loadvshader()` /
   `loadpshader()`: read the file, parse the GNM shader header, copy the code into
   `GNM_ALIGNMENT_SHADER_BYTES`-aligned garlic memory, and set the shader register code
   address. Failure is fatal and goes to the red screen; never continue to a draw with a
   null shader.
10. Allocate the per-frame uniform block and create its PS descriptor set:
    `GnmBuffer buf = gnmCreateConstBuffer(uniform_mem, sizeof(SynthUniforms))` in a
    `struct { GnmBuffer buf; }` of size `0x10`. `SynthUniforms` is described in §5.
11. Initialize a 64-bit EOP label in mapped memory to 0.

### 4.2 Per-frame, in order

```
gnmCmdReset(&cmd);
*label = 9;

set render target 0 = color[cur];
set render target mask 0xf;
set viewport 0,0,w,h (the shared setupviewport shape);
set primitive setup: cull none, fill solid, CCW, first provoking vertex;
set VS shader and PS shader;
set PS input usage from the VS export / PS input semantic tables;
set pointer user data GNM_STAGE_PS, slot 0 = &psdescset;
draw GNM_PT_TRILIST, 3 vertices;
write EOP label = 1;
submit one DCB with sceGnmSubmitCommandBuffers(1, &dcbaddr, &dcbsize, NULL, 0);
wait until label == 1;
sceVideoOutSubmitFlip(handle, cur, ORBIS_VIDEO_OUT_FLIP_VSYNC, frame);
wait the flip equeue;
sceGnmSubmitDone();
cur ^= 1;
```

The order matters: submit, wait for the GPU's EOP, then flip the finished target, then tell
GNM the frame is done. Do not flip before the EOP label; do not submit the next frame over
a command buffer still in flight.

The full-screen triangle has **no vertex buffer and no fetch shader**. The vertex shader
builds its positions from `gl_VertexIndex` exactly as the triangle sample does. That avoids
a second descriptor path in the first build.

The PS constant buffer is written in place after the previous frame's EOP has been observed.
That is safe with the one-frame-in-flight loop above. If the loop is later changed to allow
two frames in flight, use two uniform blocks and alternate them; do not race one block.

### 4.3 What not to use

- No SDL, no Piglet, no `libScePiglet`, no EGL/GLES, no `src/gpu_vis.c`.
- No runtime GLSL compiler; no `libSceShaccVSH` or devkit modules.
- No `sceGnmSet*Shader` with a `.spv`; GNM consumes the PSBC `.sb`, not SPIR-V.
- No CPU framebuffer, no CPU upload of the canvas, no `memcpy` of a 1080p frame.
- No simultaneous launch with the media player; one VideoOut owner.

## 5. Shaders

### 5.1 Vertex shader: full-screen triangle

`assets/shaders/synth.vert.glsl`:

```glsl
#version 450
layout(location = 0) out vec2 vUV;

void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
```

Three vertices cover the viewport. No inputs, no fetch shader, no index buffer.

### 5.2 Pixel shader: the whole scene

`assets/shaders/synth.frag.glsl` receives `vUV` and one PS constant buffer:

```glsl
layout(binding = 0) uniform SynthUniforms {
    vec4 bars[6];   // 24 heights packed four per vec4
    vec4 params;    // x=time; yzw are reserved
};
```

The shader reconstructs the CPU scene analytically:

- sky gradient and horizon glow;
- sun disc, rim, halo and 23 horizontal cuts, using the same center/radius as the CPU look;
- grid with inverse depth `z = 0.34 / max(vUV.y - 0.580, 0.0008)`, two line fields, a
  near-horizon fade that starts at `0.050` so the grid does not alias into a dotted band;
- bars at `floor(vUV.x * 24)`, the packed height, a soft edge and 0.82 alpha;
- a vignette and gain matching the CPU finish's role, but not a separate bloom pass.

The CPU publishes only the 24 bar heights and time: 24 floats plus one float in the same
112-byte constant buffer. The shader derives the beat and level shaping from `params.x`
and reads `bars[i >> 2][i & 3]`; it prepares no per-pixel values on the CPU.

Dynamic indexing of a uniform array was the one shader feature to verify on the PSBC
target. It compiled for GFX7: `synth.frag.sb` is 2,908 bytes and retains the packed
`vec4 bars[6]` buffer, so the texture fallback was not needed.

Use `fwidth` only for grid and bar edge anti-aliasing if the target accepts it; otherwise
use the CPU look's fixed smoothstep widths. Do not use `gl_FragCoord`; the interpolated UV
is the contract and avoids a shader-compiler dependency the examples have not exercised.

The GPU frame is a port, not a byte-for-byte copy. The acceptance question is whether the
composition, palette and motion read as the CPU SYNTHWAVE, not whether the MD5 matches.

## 6. Shader compilation

All shader compilation is **host-side and build-time**. The console receives only `.sb`
files.

```
glslc -fshader-stage=vertex   assets/shaders/synth.vert.glsl -o build/synth.vert.spv
glslc -fshader-stage=fragment assets/shaders/synth.frag.glsl -o build/synth.frag.spv
glslc -fshader-stage=fragment assets/shaders/clear.frag.glsl -o build/clear.frag.spv

opengnm-psbc -s vertex   -f build/synth.vert.spv -o assets/shaders/synth.vert.sb -4
opengnm-psbc -s fragment -f build/synth.frag.spv -o assets/shaders/synth.frag.sb -4
opengnm-psbc -s fragment -f build/clear.frag.spv -o assets/misc/clear.frag.sb -4
```

- `-4` targets the base PS4 (GFX7). The upstream `psbc` default is PS5/GFX10.3; a
  default-target shader is the wrong binary for this console. `-n` is PS4 Pro/GFX8 only;
  use it only for a separately measured Pro variant, never as the default.
- `clear.frag.sb` is the known-good clear used for the fatal screen and for a defined first
  frame. Keep it compiled with the same pipeline.
- The shader build is a prerequisite of the package target. If `glslc` or
  `opengnm-psbc` is missing, `make shaders` must fail before `eboot.bin`; do not ship a
  package with `.spv` or with a stale `.sb`.
- Verify the `.sb` outputs with `opengnm-psbc`'s `tests/verify_sb.py` or an equivalent
  header/CRC check. The `.sb` contains the GNM shader header and code the loader parses;
  a zero-byte or SPIR-V file must be a build failure.

The cloud workspace now has the glslc-compatible wrapper in `gpu-proof/bin/glslc` and a
working host `opengnm-psbc`; the repaired Mesa generated targets are part of that build.
The Synthwave shaders were compiled here, not taken from upstream.

## 7. Build and package

Directory shape when the app starts (its own project, G10):

```
gpuvis/
  AGENTS.md                 # inherits this project's rules and evidence standard
  MANIFEST.md               # app state, package hash, console log
  Makefile
  src/main.c                # setup, loop, log, timing
  src/display.c             # VideoOut + render targets (or one file initially)
  assets/shaders/*.glsl     # source, not packaged
  assets/shaders/*.sb       # build output, packaged
  sce_module/               # libc.prx, libSceFios2.prx
  sce_sys/                  # param.sfo, icon0.png, about/right.sprx
```

Build:

```sh
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh
make -C gpu-proof/opengnm-probe/opengnm lib CC=clang AR=llvm-ar
make -C gpuvis shaders                    # glslc + opengnm-psbc; fails if absent
make -C gpuvis package                    # link, create-fself, gp4, PkgTool
```

Link with `-m elf_x86_64 -pie --script $OO_PS4_TOOLCHAIN/link.x`, `-lc -lkernel
-lSceGnmDriver -lSceVideoOut` and `libopengnm.a`. `CC=clang`, `LD=ld.lld`,
`AR=llvm-ar`; the opengnm Makefile's built-in `CC=cc` does not accept the PS4 target.
Use the app's own icon and title metadata. Do not reuse the player's package name or
content id.

## 8. Logging and the 60-second test

One line before every fallible stage; stdout, `sceKernelDebugOutText`, and the log. The
log is line-buffered and flushed after each stage so a crash leaves the last stage.

Timing uses `sceKernelGetProcessTime()` (microseconds) at three points per frame:

- `t0` before `sceGnmSubmitCommandBuffers`;
- `t1` after the EOP label is observed;
- `t2` after the flip equeue returns.

Log `gpu_us = t1 - t0`, `present_us = t2 - t1`, and `frame_us` between successive `t0`s.
Report min/mean/max for the last 55 seconds. The flip is vsync-paced; **a 16.67 ms frame
interval is not a 16.67 ms GPU time**. Never report "60 fps" from the flip rate alone.

A 60-second run, not an indefinite demo:

- first frame: log `first frame`, resolution, shader sizes and target sizes;
- each second: `frame`, `gpu_us`, `present_us`, `label`, current buffer;
- at 60 s: `gpuvis: done frames=...`, destroy VideoOut, unmap, return 0;
- fatal: clear red, log `gpuvis: FAILED stage=... rc=0x...`, hold five seconds, exit
  nonzero.

No input is required. The app must be closable from the system UI; a clean return is
preferred. Do not add pad handling in the proof.

## 9. Hardware acceptance checklist

The A-team owns the console. The app is accepted only after all of these are seen on the
metal:

1. The existing `opengnm_hw_smoke` package still passes (EOP label written, green screen).
   This separates "GNM command submission works" from "my app works".
2. The GPU app installs and launches from its own tile; no corrupted-data message.
3. The screen is the full-bleed Synthwave frame, not black, not a red error screen.
4. The log has startup, shader sizes, first frame and 60-second completion; no
   `FAILED` line.
5. `gpu_us`, `present_us` and `frame_us` are present for 60 seconds; state the instrument
   and whether vsync is on. Do not infer GPU cost from the flip interval.
6. The app exits cleanly; VideoOut is released; relaunch works.
7. A second run reproduces the same composition and the same 60-second structure.
8. Only then: a 5-minute run for drift, with the first and last minute reported separately.

If it fails, the log's last stage is the answer. Expected failure points, in order:
VideoOut open, render-target registration/tiling, shader parse/load, PS descriptor binding,
EOP timeout, flip equeue. Do not debug by changing five things; change one stage and rerun
once.

## 10. Claim boundary

- Built and host-tested? This app: yes for package and command-stream validation. The
  final `GPUVIS00001.pkg` (`23c0e347...`, `gde`, EOP `02`) is package-validated; the clear
  plus Synthwave draws were decoded on `OPENGNM_GENERIC` for the earlier `da20ab5a...`
  build, and the final build's one new packet-level artefact is the EOP instruction in the
  linked ELF. It has not been rendered or run on a console; the separate minimal
  `FGNM00000` triangle probe remains the earlier GNM pipeline probe.
- Console? No console is available in this workspace. No frame time, no fps, no thermal
  result and no screenshot from hardware is claimed.
- The upstream triangle's 60 fps and the Xash3D 1-3 ms CPU / 1-2 ms GPU claims are upstream
  claims, not this project's measurements.
- The CPU SYNTHWAVE frame is host-rendered at 1920x1080 and 960x540 and looked at. It is
  accepted as the eighth baseline look (renderer style 23), but it is not a design-register
  look: no concept comp and no `docs/visualizers.csv` gate row.
- The GPU app is a new project; it inherits the evidence standard but not the player's
  accepted-look status. A GPU frame that looks close is not an accepted look until it has
  its own target, its own capture and its own review.

## 11. Build order

1. **Host tools:** get `glslc` and a working `opengnm-psbc`; build the clear shader and a
   trivial full-screen triangle `.sb`. Stop if the `.sb` target flags are not `-4`.
2. **GPU submission:** run the existing hardware smoke on the console. Do not start the
   app until the smoke passes.
3. **First raster:** draw the triangle sample or the app's full-screen triangle; confirm
   one frame, one flip, no EOP timeout.
4. **Synthwave shader:** port the scene; verify sun, cuts, grid and 24 bars at 1080p.
5. **60-second proof:** log the three timings and hand the package to the A-team.
6. **Audio:** stage 2 only after the GPU frame is stable; use the project's analysis
   contract, not a second FFT invented on the console.

The first console trip should answer one question: **does this app own GNM and VideoOut
and draw one correct Synthwave frame?** It should not also be asked to prove audio,
media playback or a frame budget.

## 12. First build result (2026-12-06)

The first standalone GPU Synthwave package is built:

| item | result |
|---|---|
| package | `gpu-proof/packages/GPUVIS00001.pkg`, 6,619,136 bytes |
| MD5 / SHA256 | `da20ab5a984388f743b8a5d3ff6c39d6` / `28bb4ced1c39a2fe2f5a804c00c4e6a09f1bcd690edae540d01e9c7fcc773e7e` |
| `PkgTool.Core pkg_validate --verbose` | exit 0, every checked hash and signature `[OK]` |
| packaged shaders | `synth.vert.sb` 244 B, `synth.frag.sb` 2,964 B, `clear.frag.sb` 240 B; packaged bytes match the built assets |
| shader structure | `verify_sb.py`: PSSL/GNM headers, shader types and PS4 CRC32 all pass |
| app imports | 44 undefined `sceGnm*`/`sceVideoOut*` imports in `gpuvis` |
| host PM4 | 436 bytes, 109 dwords, 23 packets, 2 draws |
| draw 1 (clear) | offset 72 dwords, `0xc0012d00`, count 1, size 3, predication 0, index count 3, initiator 2, `GNM_PT_RECTLIST` (`0x11`) |
| draw 2 (Synthwave) | offset 96 dwords, `0xc0012d00`, count 1, size 3, predication 0, index count 3, initiator 2, `GNM_PT_TRILIST` (`0x4`) |
| stream end | final packet `PKT3_EVENT_WRITE_EOP`; no `SET_PREDICATION` packet |

Evidence: `gpu-proof/opengnm-probe/host-validation/synthwave_generic.c`,
`validate_synthwave_pm4.py`, `synthwave-generic.pm4`, `synthwave-generic-pm4.txt` and
`synthwave-pm4-validation.json`. The harness uses the packaged `.sb` files and mirrors the
app's clear, graphics-write wait and full-screen draw. The CPU-side contract is checked
by source audit: the only per-frame writes are the 24 bar heights and `time`; there is no
CPU pixel loop. The raw PM4 MD5 is
`d13b02f8f4479667534158e6fd1ebb94`.

**Not claimed:** a rendered GPU frame, a boot on the console or shadPS4, a frame time, a
fps result, or that the GPU frame visually matches the accepted CPU SYNTHWAVE look. The host harness constructs and submits the command stream through the generic no-op backend;
it does not rasterize.

**Superseded:** the package in this section predates the EOP `02` bake and the `gde`
category. §13 records the final package.

## 13. Final build (2026-12-06): EOP `02` and `gde`

The package handed to the console is `gpu-proof/gpuvis/GPUVIS00001.pkg`. It supersedes the
`da20...` build recorded in §12; `gpu-proof/packages/GPUVIS00001.pkg` is still that earlier
build and must not be installed as this one.

| item | result |
|---|---|
| package | `gpu-proof/gpuvis/GPUVIS00001.pkg`, 6,619,136 bytes |
| MD5 / SHA256 | `23c0e3471ce3d63b54451f82618e5ca8` / `f2f63791d416be50822244bd76b15f9abb8f0e02af0c18208c36465c1f092740` |
| category | `gde`, read back from `PARAM_SFO` entry 9 inside the package: 13 keys, no duplicates |
| other sfo fields | `FORMAT obs`, `SYSTEM_VER 1020`, `ATTRIBUTE 0`, `APP_TYPE 1`, `CONTENT_ID IV0000-GVIS00001_00-GPUVISUALIZER000`, `TITLE_ID GVIS00001` |
| EOP select | `EOP_INT_SEL_SEND_DATA_AFTER_WR_CONFIRM_AND_INT` = 2 in `sid.h`; `sceGnmDrawCmdEventWriteEop` ORs it into the event control |
| build order | identity sfo (`gd`) -> `create-gp4` -> `sfo_setentry CATEGORY gde` -> `pkg_build` |

**The EOP fix, as a packet statement.** `INT_SEL 3` asks for write-confirm with no
interrupt; `INT_SEL 2` asks for write-confirm and interrupt. The flip path waits on the
interrupt, so `3` hangs it. The linked ELF carries the change in the EOP emitter itself:

```
2bcb0: 81 ca 00 00 00 02   orl $0x2000000,%edx
2bcb5: c7 00 00 47 04 c0      # EVENT_WRITE_EOP header write
```

The occlusion-query EOP emitter is deliberately untouched; only the draw-command EOP the
frame loop waits on carries `02`.

**The build order was measured, not assumed.** `create-gp4` was run against the base SFO
and left it byte-identical (same MD5), so on this toolchain it cannot revert the category.
The Makefile still enforces GP4-before-category because the order is the contract and a
future generator that rewrites `param.sfo` would break it silently.

**Boundary.** This package has not been installed or run on a console. No flip, frame
time, fps or visual result is claimed; the `02` above is a statement about the packet, and
the console run is what turns it into an observation.
