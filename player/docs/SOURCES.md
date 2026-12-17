# Sources register — what we learned, and what we may not reuse

Every outside source this project learns from gets a row here. Columns are the
rule: **name · URL · licence as stated · what we learned · reused?** The default
and the current state of every row is **reused: none**.

**Rules in force** (owner's instruction, 2026-11-27):

1. A missing or unclear licence means we have no right to reuse. We ask.
2. Techniques are knowledge. Code, presets, textures and shaders are not.
3. If we ever link a library, we keep its notices, credit it in the About screen
   and the README, and keep our modifications publishable.
4. Neither the owner nor the agent is a lawyer; where it matters, it gets
   flagged rather than decided.
5. Read-only observation of a shipped program (running it, writing down what it
   did) is allowed and copies nothing.

---

## A. PS4 GPU samples and routes

| Source | URL | Licence as stated | What we learned | Reused |
|---|---|---|---|---|
| **flatz — OpenGL ES on the PS4 write-up** + `ps4_gl_test` | psx-place.com/threads/opengl-es-implementation-on-the-ps4-write-up-provided-by-flatz.21600 · github.com/flatz/ps4_gl_test | none stated in the post | Piglet needs `CATEGORY = gde`; retail has **no** runtime shader compiler (`Runtime shader compilation disabled in Target Manager`, `Shader compiler not supported!`); the fix is 4.74 devkit `libScePigletv2VSH`+`libSceShaccVSH` plus three byte-patches; `ScePglConfig` layout, EGL 1.4 config, `scePigletSetConfigurationVSH` | **no** — read only. We use the *knowledge* (set `gde`), not his code |
| **LÖVE for PS4** (ShiroKlein / iHaiDeeZ) | github.com/iHaiDeeZ/love-ps4 (platform/ps4/README.md) | repo licence unread (not needed: nothing taken) | Confirms retail ships Piglet without its compiler; names the two modules with exact sizes (744,208 / 10,394,272 bytes) and the `0x0000000d` load-refusal symptom; Piglet entry points available from a static table; SDL2 patch "configures Piglet like RetroArch does"; tested on retail + GoldHEN | **no** |
| **OpenOrbis toolchain Piglet sample** (Nikita Krapivin) | github.com/OpenOrbis/OpenOrbis-PS4-Toolchain | GPL-ish per repo; we already link the toolchain | The `texmap` blob contract (`a_vertex`, `u_modelViewMatrix`, `s_sampler`), EGL setup; ships precompiled shaders, not GLSL | **yes — already in use**: the toolchain itself, as a build dependency. No sample code copied |
| **orbisGlPerf** (A2) | github.com/orbisdev/orbisGlPerf | unread — not needed for this round | (lead only) the nearest existing GL perf sample | **no** |
| **masterzorag — OrbisDev Shader Player** (A4) | psxhax thread (search title) | none stated | (lead only) someone built GLSL-Sandbox-style scenes on PS4 — relevant only *after* we have our own compiler | **no** |
| **ShaderDumper** (theorywrong, A6) | GitHub (search title) | unread | (lead only) precompiled PSSL binary format | **no** |
| **SDL2 for OpenOrbis** (znullptr, A7) | GitHub (search title) | zlib per SDL2 | (lead) how SDL and GL coexist — the compositing question | **no** |

## B. Lower-level GPU routes

| Source | URL | Licence as stated | What we learned | Reused |
|---|---|---|---|---|
| **PS4GL_GNM** (B9) | github.com/markabrazuk336-maker/PS4GL_GNM | **MIT**, third-party notices in `THIRD_PARTY.md` | A GLES-style driver on GNM with its **own GLSL→GCN compiler run on the PC**; works in a **`gd`** package (4.5 GiB) where Piglet cannot run; 60 fps cube on a **Pro**; FBOs, float textures, triple buffering, `glReadPixels` (waits for the GPU — screenshots only); supersampling 2× on Pro; limits: no `gl_FragCoord`, PC-only shader compilation, no cube/3D textures, no stencil/MSAA, untested on base PS4; hard-won GNM traps (DMA clear ≈ 20 ms/frame, DXT hangs, `DRAW_INDEX_2` hangs) | **no** — candidate to link later under MIT with notices |
| **PS4-OpenGNM / opengnm-psbc** (B8) | github.com/PS4-OpenGNM/opengnm-psbc | **MIT** (Mesa NIR/ACO) | SPIR-V→PS4/PS5 shader binary for all 8 stages; PS4 base (GFX7) and Pro (GFX8) targets; `libpsbc.orbis.a` cross-compiled for **on-console runtime compilation**; *"hardware validated: VS+PS … real PS4 (FW 9.00, GFX7) … 600 frames at 60fps"* | **no** — ranked fallback #2 |
| **G-Diffuser PS4** (B10) | github.com/iHaiDeeZ/G-Diffuser-PS4 | GPL (per repo, unread in detail) | Vulkan/RADV + VideoOut on PS4 with FSR 1.0 upscaling at 77/67/59/50% — a working model for an internal-resolution setting | **no** |
| **Garlic LLM on PS4** (B11) | Tom's Hardware report | n/a (news) | The GPU can be driven directly with command buffers and compute kernels via OpenOrbis | **no** |

## C. Visualizer engines and the maths

| Source | URL | Licence as stated | What we learned | Reused |
|---|---|---|---|---|
| **projectM** | github.com/projectM-visualizer/projectm | **LGPL v2.1** (one listing: "or later") | MilkDrop preset model: per-frame and per-pixel equations, warp mesh, feedback and composite passes; described elsewhere as desktop immediate-mode GL, so not a drop-in for ES2 | **no** — maths understood, no code |
| **MilkDrop 3** | github.com/milkdrop2077/MilkDrop3 | own licence, not read | Shader cache; PS4-class AMD compatibility notes; preset format | **no** |
| **CaYatur/SoundVisualizer** | GitHub | unread | Per-frame/per-pixel equations → warp mesh + feedback, HLSL→GLSL translation — a readable model for translating MilkDrop shaders | **no** |
| **jbouder/music-visualizer** | GitHub | unread | Named GLSL scenes (warp tunnel, kaleidoscope bloom, nebula drift, black hole, hyperspace) — readable structure | **no** |
| **MilkDrop 1.04 source** | (2005 release) | **BSD** | The original preset engine's semantics | **no** |
| **Shadertoy / GLSL Sandbox shaders** | shadertoy.com, glslsandbox.com | **per-shader**, varies | Compact fragment shaders for nebulae, volumetric glow, warps — **each needs its own licence check before use**, and many use ES3 features Piglet lacks | **no** |
| **MilkDrop preset packs** | various | *"in almost all cases not released under any specific license"* (their own statement) | Each preset author holds copyright. An LGPL/GPL engine does **not** license its presets | **no, and never** — we write our own |

## D. The yardstick

| Source | URL | Licence as stated | What we learned | Reused |
|---|---|---|---|---|
| **HYPNOTIC** (viktor23423512), v0.84 | github.com/viktor23423512/HYPNOTIC | **GPL-3.0**, with `LICENSES/` third-party notices | 10 built-in visualizers + 130 curated MilkDrop presets, `.milk` import, 1080p default, *"complex effects can run below 60 FPS"*, firmware/GoldHEN compatibility unverified; source snapshot is not a validated build; `libjbc` omitted pending licence clarification | **no — observe only.** Running it and logging what it achieves copies nothing. Code, presets, textures, shaders: none. See `docs/HYPNOTIC.md` |

---

## Standing notes

- **Nothing in this project has ever incorporated third-party code.** The only
  outside code in the build is the OpenOrbis toolchain (a build dependency, not
  distributed inside our packages) and SDL2 (linked, zlib licence).
- If we adopt PS4GL_GNM or opengnm-psbc (both MIT), the About screen and README
  gain a credit line naming the project, its author and its licence, and the
  package gains the notice text — before any release, not after.
- Any row whose licence is "unread" stays unread until we intend to use it. The
  default is no.
