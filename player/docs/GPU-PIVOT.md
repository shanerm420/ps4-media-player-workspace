# The pivot question, answered — 2026-11-27

**Question:** can we compile our own GLSL through Piglet on retail firmware, and
via which module?

**Answer: no.** Not on retail firmware, not with any module we are allowed to
ship. Claim level: **verified on hardware — twice, by projects that are not
ours**, and quoted from their own failure logs. We have not reproduced it and do
not need to: the failure is upstream of us.

---

## 1. The evidence

Two independent first-hand sources, eight years apart, agree.

### flatz, 2018 (`ps4_gl_test`, the write-up that made Piglet usable at all)

He got a context, then hit this the moment he compiled a shader:

```
[PIG]I-_OrbisCheckSystemRuntimeCompile:63 - Runtime shader compilation disabled in Target Manager
[PIG]E-pglPlatformShaderCompile:221 - Shader compiler not supported!
[PIG]E-glCompileShader:1301 - Failed to compile shader!
```

His diagnosis, verbatim: *"on retail consoles a shader compiler code in
libScePigletv2VSH.sprx and module that does compilation (libSceShaccVSH.sprx)
were removed entirely."*

And what it takes to get compilation back: two modules lifted from a **4.74
devkit .pup**, decrypted, placed in `sce_module/`, loaded by the app, **plus
three in-memory patches to the Piglet module** — a five-byte `mov eax,1` over the
"is runtime compilation allowed" check at `0x5451F`, a rewritten flag block at
`0xB2DEC`–`0xB2E21`, and the loaded compiler's module id written into Piglet at
`0xB2E24`. Then: *"compiling vertex shader... compiling fragment shader...
Bingo!"*

### LÖVE for PS4 (2025–26, retail PS4 + GoldHEN, three apps tested)

Its PS4 documentation opens its graphics section with: *"OpenGL ES 2.0 via
Piglet. **Needs the shader compiler modules**."* And then: *"Retail PS4 firmware
ships Piglet (the OpenGL ES implementation) **without** its runtime shader
compiler, so two modules from the **4.74 devkit** firmware are needed"* —
`libScePigletv2VSH.sprx` (744,208 bytes) and `libSceShaccVSH.sprx` (10,394,272
bytes) — *"These are Sony files and are not included here. Obtain them
yourself."*

So in 2026 the answer has not changed: every project that wants runtime GLSL on
retail takes Sony's devkit modules and ships or sideloads them.

### The module lead, settled

`libSceShaccVSH.sprx` **is** the runtime shader compiler, and it is **absent on
retail**. Loading it alone does nothing; Piglet has to be told it exists, by
patch. That closes A5.

## 2. What this does not mean

It does not mean the GPU is closed to us. It means **shaders are compiled
elsewhere** — at build time on this machine — and the console only ever receives
shader binaries. That is exactly how our five working blobs behave, and it is
how two MIT-licensed projects do it today, with their own compilers.

## 3. The second finding, and the one that changes the plan: app category

flatz, on getting a context at all: *"Just need to set CATEGORY to gde."*
PS4GL_GNM's README says the same in one line: *"Piglet only starts in
system-category apps (`gde`), which get about 768 MiB of memory... A normal game
package (`gd`) gets about 4.5 GiB."*

Two consequences, both ours to act on:

1. **The media player is `CATEGORY = gd`.** Therefore **the player can never
   host Piglet as it is packaged today.** Every GPU figure we own (BREW00093,
   00102, 00103) was measured inside a `gde` package with a ~768 MiB budget —
   a different app category, a different memory class, and a different
   installer path than the app the looks live in. R4 ("a bare textured quad is
   not a budget") now has a mechanism behind it, not just a caution.
2. **The sweep was packaged `gd` and would have died at `eglGetDisplay`** —
   `[PIG]E-eglGetDisplay:684 - Out of memory!` — and burned the trip. Rebuilt
   today as `gde` (see §5). This is the single most valuable thing the research
   returned: it caught a wasted console run before it happened.

## 4. The fallbacks, ranked

| # | Route | Licence | Compiles our GLSL | Evidence it works | Runs as `gd` | Cost to a first frame | Main risk |
|---|---|---|---|---|---|---|---|
| 1 | **PS4GL_GNM** | MIT | Yes — `tools/shadersbC.py`, GLSL→GCN on the PC, stock LLVM | Cube sample at 60 fps on a **PS4 Pro** with GoldHEN; complex 3D scenes; supersampling 2× confirmed on Pro | **Yes** | 1–2 days for a triangle + our canvas as a quad + a 60 s log | Young (7 commits, Nov 2026), **untested on base PS4**, no `gl_FragCoord`, no cube/3D textures, no stencil/MSAA, it takes VideoOut (SDL cannot present at the same time) |
| 2 | **OpenGNM + opengnm-psbc** | MIT (Mesa NIR+ACO) | Yes — SPIR-V→GCN, and `libpsbc.orbis.a` can compile **on the console** at runtime | *"VS+PS shaders render correctly on a real PS4 (FW 9.00, GFX7) — 600 frames of triangle rendering at 60fps"* | **Yes** | 1–3 weeks (you write GNM command buffers; no GL front end) | Young; base-PS4 validated only on 9.00; no SDL; we would own the command-buffer layer |
| 3 | **Piglet + precompiled blobs only** | Sony modules, already on the console | **No** | We measured it (BREW00102, 00103) | **No — `gde` only** | Done | No custom shaders, ever; and it cannot run inside the player |
| 4 | Piglet + devkit modules + binary patches | Sony firmware files; **not redistributable** | Yes | flatz, 2018 | No — `gde` only | Blocked | We would be shipping Sony devkit firmware and patching a system module. Answer: no |

**Recommendation:** a **PS4GL_GNM proof** first. It is the only route that
keeps the player in `gd` (4.5 GiB, its own saves, its own installer path) and
still gives us custom shaders, with a compiler that runs on this machine. The
proof is deliberately small: one triangle, then our existing 1920×1080 canvas
uploaded as a texture and drawn as a quad, then 60 seconds logged at 1080p on a
base PS4 — with the Pro run kept separate, never assumed to carry over.

If that proof fails on base hardware, OpenGNM/psbc is the fallback, and its
compiler is already validated on a base PS4.

## 5. What changed today because of this

- `gputest/Makefile`: `CATEGORY` `gd` → **`gde`**, and the object now depends on
  the build stamp, so editing the Makefile can no longer leave a stale build id
  in `eboot.bin` (it did exactly that during this rebuild; `check-pkg` caught it).
- Rebuilt and re-verified: `files/GPU-Capability-Sweep-BREW00201.pkg`,
  6,619,136 bytes, MD5 **`7a0c7f20e351a1d725b4e420522c80bd`**, build id
  `v1.00-1af2a74f22a9`, **16/16** package checks, and the packaged `param.sfo`
  read back out of the pkg to confirm `CATEGORY = gde`.
- Older builds are superseded: `7af4f139…` (`gd`, would have died at `eglGetDisplay`) and `14b975…`/`58df54…` (`gde`, but signed with the wrong PAID and no authinfo — the console answered *"The data for the following application is corrupted"* on launch). **Install only `7a0c7f20e351a1d725b4e420522c80bd`.**

## 6. What the sweep still does not measure — specified, not built

You asked for the HYPNOTIC-class techniques to go into the sweep. They cannot:
every one of them is a **shader**, and the sweep has no compiler. Until a
compiler is in hand (§4), the honest ordering is: sweep the pipeline on blobs
now, and add the shader load ramps in stage two, compiled ahead of time.

Stage two, specified — each a ramp, same measurement contract as stage one:

| Test | Steps | What it answers |
|---|---|---|
| ALU | 8, 32, 128, 512, 1024 dependent multiply-adds per pixel at 1080p | the arithmetic ceiling per pixel budget |
| Noise | 1, 2, 4, 8, 16 octaves of 3D value/gradient noise | octaves affordable at 1080p and at 720p internal |
| Warp | 1–8 successive warp/re-sample passes on a 960×540 target | feedback-warp depth before 16.7 ms |
| Raymarch | 8, 16, 32, 64, 128 steps, 1 and 2 lights, at 1080p and 720p | volumetric/structure cost — the "space scene" class |
| Feedback warp (MilkDrop shape) | ping-pong FBO, decay 0.90/0.96/0.99, 480/960/1920 | what HYPNOTIC's core effect costs here |
| Bloom | 2/3/4/5 levels over the existing pass chain | light-bloom budget |
| Composite | 10–200% (already in stage one) | the readback/upscale path |

Also still owed, from the owner's original spec: a **60-second soak** at the
best setting found (thermal and clock-drift check), **present-path timing**
(SDL flip versus EGL swap, measured, not success/failure), and **memory to
failure** rather than 64 MB.

## 7. Claim levels for this document

| Statement | Level |
|---|---|
| Retail Piglet cannot compile GLSL; the two modules are missing; devkit modules plus patches are required | **verified on hardware by others** (flatz 2018; LÖVE-PS4 2025–26), quoted, not reproduced here |
| Piglet needs `CATEGORY = gde`; `gde` ≈ 768 MiB, `gd` ≈ 4.5 GiB | **verified on hardware by others** (flatz; PS4GL_GNM README) |
| Our GPU packages ran `gde`, the player is `gd` | **verified in build** (param.sfo read from the packages) |
| The sweep now packages `gde` | **verified in build** (16/16, sfo re-read from the pkg) |
| PS4GL_GNM renders at 60 fps on a Pro | **claimed by its author**, with a screenshot; not reproduced by us |
| psbc renders VS+PS on a base PS4 at FW 9.00 | **claimed by its author**, not reproduced by us |
| Stage-two shader ramps | **specified**, nothing built |
