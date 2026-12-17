---
name: ps4-gpu-piglet
description: Put work on the PS4's GPU through Piglet's OpenGL ES 2 path, with the module, capability, shader and timing facts this console established - and the four traps that have already cost this project console runs. Use before proposing any GPU path or porting a look onto one.
---

# Piglet, and what it will and will not do here

Everything in this file was measured on this console (PS4 Pro, 12.52, GoldHEN
v2.4b18.14) or is marked as researched only. Nothing here is a guess about the
hardware, and nothing here may be quoted for a different firmware without saying
so.

## The proof is a package of its own

The toolchain's Piglet sample was built as its own package (`BREW00093`, its own
content id) and ran. That is the pattern: a GPU experiment never lands in the
player. A crash is then unambiguous, and an unproven driver path is not inside
the app that has to work.

## What is true on this console

- Modules load from **system copies** in `/<sandbox>/common/lib/`:
  `Piglet module_start() = 0`, handle 21; `PrecompiledShaders` handle 22.
  `libSceShaccVSH.sprx` was never requested, and no devkit file or patch step
  was involved.
- Strings: `EGL_VERSION 1.4`, `EGL_VENDOR Sony Interactive Entertainment Inc.`,
  `GL_VERSION OpenGL ES 2.0 Piglet`, `GL_SHADING_LANGUAGE_VERSION OpenGL ES
  GLSL ES 2.0`.
- Limits: max texture 4096, max renderbuffer 4096, viewport 4096x4096.
- Present: 3,300 frames in 27.5 s ≈ **8.3 ms** on a textured quad, and the
  sample does **not** wait for vsync — so that number is not a budget for a real
  look.
- Present capabilities: float textures and float/half-float linear filtering
  present; `EXT_color_buffer_half_float` present (half-float targets work);
  `EXT_color_buffer_float` **absent** (no 32-bit float targets);
  `EXT_float_blend` **absent**; framebuffer fetch absent under both names (a
  warp-feedback effect is ping-pong FBOs, not fetch); `EXT_sRGB` absent;
  `OES_standard_derivatives`, `EXT_shader_texture_lod` and
  `EXT_disjoint_timer_query` present.
- **There is no `libGLESv2.sprx` on this console.** The app's boot line reads
  `libGLESv2 rc=0x80020002`, the same code an unmounted USB stick gets, and SDL
  then reports no dynamic GL. GL work links Piglet by name and swaps its own
  surface; SDL keeps the window, the chrome and the flip until a proof of
  concept says otherwise.

## Shaders: precompiled, not compiled

`glCompileShader` is not the path on retail: the driver takes precompiled shader
binaries through `glShaderBinary`, and the toolchain's sample loads them that
way. Offline-compiling GLSL ES into Piglet-native binaries is what shipping
ports do (ioquake3-PS4 reports exactly this). *Researched only — not measured
here.* Treat "compile at runtime" as unavailable until a test on this console
says otherwise.

## Four traps that have already cost runs

1. **A uniform setter acts on the bound program.** Nothing bound → every `SET`
   answers `Invalid program!` and the uniform keeps its default. `glUseProgram`
   first, always.
2. **`u_blurRadius` is `GL_FLOAT_VEC2`.** `glUniform4f` is rejected
   (`illegal to set uniform data with different types`) and the kernel stays at
   its default; the pair is `(1/w, 0)` horizontally and `(0, 1/h)` vertically.
3. **Per-pass `glFinish` measures the round trip, not the work.** It costs
   13–14 ms regardless of pass size (a 480x270 pass measured 14.6 ms against
   18.3 ms for 1920x1080).
4. **Differencing configurations cannot see work smaller than the present
   floor.** An empty frame measured 8.19 ms and a 1080p ramp plus 2,000 sprites
   measured 8.32 ms. Measure cost by **repetition slope**: N passes per frame at
   N = 1, 4, 16, fit the line, read the slope, report the intercept separately.

## How a GPU claim is accepted

One effect, in its own package, measured in milliseconds **and** vsyncs at the
step the console actually runs, with a screenshot at both steps and a
`files/bench` line. A host number ranks approaches and decides nothing. The
budget it must beat is the ceiling in `docs/AAA-BAR-2026-11-30.md`: 33.3 ms a frame, 8.8 ms of it ours (G8's 50 ms line is the review floor, not the target);
chrome ≤ 33.4 ms.

## Ideas already rejected — do not re-propose without a new reason

32-bit float render targets, float blending, framebuffer fetch, sRGB
framebuffers, and per-pass `glFinish` as a timing method. Each has a measured
reason recorded in the manifest; a new proposal carries a new measurement.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — what the driver actually exports on this firmware.
- **To:** `ps4-console-loop` — the sample is proven on the console or it is not proven.
- **The join:** there is no `libGLESv2.sprx` on this console, so any plan that assumes SDL will find a GL driver is planning around a library that does not exist.
- **Stop:** two failed sample runs means this path is not the one; report it and stop rather than adding module-loading guesses.
