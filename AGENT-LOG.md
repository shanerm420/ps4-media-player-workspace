# Agent log

This file is the running log of the project. Every agent who updates this
repository appends one dated entry at the bottom, in the same change that carries
the work.

**Evidence labels used everywhere:** **host** = PC or cloud host (builds, gates,
host validation); **emulator** = shadPS4 simulation on the host; **console** = a real
PS4 run. A simulation is not a console run.

## How to update this log — note for future agents (read and follow)

1. Do the work. Read or measure the evidence.
2. Append a new `### YYYY-MM-DD — <short title>` section at the bottom of the log
   (after the last entry). Each entry states:
   - **What changed**: files and behaviour.
   - **Why**: the reason, and the rejected alternative if there was one.
   - **Evidence**: label it host, emulator or console. Give exact numbers, hashes,
     log names and line numbers where they exist.
   - **Verified / not verified**: what the evidence supports, and what is still
     unproven. Never write a console result without a console run.
   - **Files**: paths in this repository.
3. Update `README.md` status when the top-level state changes.
4. Do not delete or rewrite old entries. If a fact changes, add a new entry and mark
   the old one "superseded by <date>".
5. Commit message says what changed, for example
   `log: record the console run of GPUVIS00001` or `fix: ...`.
6. This rule also applies to the owner, ChatGPT, Buffy and any later agent. If you
   make a change here, you write the entry here.

Keep entries short. Point to the evidence file instead of copying it.

---

## Log (oldest first)

### 2026-11-23 to 2026-11-26 — Player foundation, first console runs, first public push

- Native PS4 media player built with the OpenOrbis toolchain: SDL2 UI, own CPU
  rasterizer, MP3 + AvPlayer video, 18 visualizer looks at that time. Builds,
  packages, and runs on the console (jailbroken PS4, GoldHEN). Last console-verified
  player build from this period: **v138, 2026-11-25**.
- Public repository `shanerm420/ps4-media-player` pushed; its `main` is commit
  `fe9776a` (2026-11-26). That repository is a November snapshot and does not hold
  the December work.
- Evidence: host and console (v138).

### 2026-11-27 to 2026-12-04 — Player rebuild to v226

- Renderer rebuild under `player/rebuild/` (`look.c`, `app.c`, `screens.c`, ...).
  The look register grows from 18 to **22** looks (the four new looks arrive with
  v203). Cost work follows the 50 ms line at 640x360 (MIRROR, DANCE, DANCE 2,
  DANCE 3, TESSERACT, RAVE DJ and others).
- v224: MIRROR 50–54 → 43 ms; v225: the music pill fades after 2.6 s of quiet and is
  gone by 3.3 s; v226: **RAVE DJ 75.8 → 48.2 ms** at 640x360, frame byte-identical at
  640x360 and 960x540, seven channel values differ by 1/255 at 1920x1080.
- Shipped package: `files/Ultimate-Media-Player-v226.pkg` (in the Freebuff
  workspace), MD5 `6a1d947f90faa0c46f1450e28b1b910e`, build id
  `v2.26-56ac1de0c635`. The same file is now at `releases/Ultimate-Media-Player-v226.pkg`
  (see 2026-12-17 entry below).
- Host gates at v226's source, 8/8 (`tools/session.py prove all`): check-pkg 27/27
  from the build and from the root, prove-guards 22 looks / 0 differ, check-visuals
  22 registered / 20 rebuilt / 0 problems, aaa-bar 0 problems, check-manifest 30/30,
  gate-extra drift and scale PASS, check-warnings clean. Register: 20 of 22 looks
  rebuilt; ORBIT and LIQUID are the approved references.
- CPU baseline locked 2026-12-06: `player/files/design/baseline.json`, **8 accepted
  looks** (SPECTRUM, MIRROR, SCOPE, LIQUID, NEON, WORM, RAIN, SYNTHWAVE) / 15 captured
  / 0 not baselined.
- Not verified: any console run since v138.
- Evidence: host. Row-by-row history: `player/docs/LEDGER.md`; summary:
  `player/docs/PROGRESS.md`; baseline caveat: `player/docs/MORNING-BRIEFING.md` §6.

### 2026-12-02 — PS4GL GPU lab packages (a lab, not the player renderer)

- `PS4GL_GNM` experiments produced `PS4GL-Cube.pkg`, `PS4GL-Selftest.pkg`,
  `PS4GL-Bloom.pkg` and `PS4GL-Vis.pkg` (all 22 looks as a lab). The directive rejects
  this direct-GNM driver as the player's renderer. The lab stays a lab and is not in
  this repository.
- Evidence: host (packages built; no console run recorded here).

### 2026-12-06 — GPU path proven on the host: opengnm, PSBC, triangle, GPU Synthwave app

- Host build pipeline repaired: the vendored `opengnm-psbc` Makefile was missing
  Mesa custom targets and source lists; they are restored (see `HOST-BUILD.md`).
  `gpu-proof/bin/glslc` is a shim over Khronos glslang 16.7; `gpu-proof/bin/psbc`
  wraps `opengnm-psbc -4` for GFX7.
- Built and host-checked: opengnm hardware smoke, GFX7 triangle package, host
  `OPENGNM_GENERIC` PM4 captures. Triangle PM4: 55 packets, `DRAW_INDEX_AUTO`
  header `0xc0012d00`, index count 3, `VGT_PRIMITIVE_TYPE` 4 (`GNM_PT_TRILIST`),
  no predication packet, EOP last.
- Fixed in opengnm: `sceGnmCmdInit` left `GnmCommandBuffer.flags` uninitialized,
  so the draw header was `0xc0012d01` (predication bit set with no predication
  packet). Now zero-initialized; a test asserts the bit is zero.
- Standalone GPU Synthwave app (`gpuvis/`): EOP select `INT_SEL 2` (write-confirm +
  interrupt), category `gde` (Video Service Native App), build order SFO → GP4 →
  CATEGORY `gde` → package. Host PM4 capture with the packaged shaders: 109 dwords,
  23 packets, clear `GNM_PT_RECTLIST` (0x11) at dword 72, Synthwave
  `GNM_PT_TRILIST` (0x4) at dword 96, no predication packet, EOP last.
  `validate_synthwave_pm4.py` passes.
- First package MD5 `23c0e3471ce3d63b54451f82618e5ca8` — **superseded**.
- Not verified: no console run; no rendered frame yet.
- Evidence: host. Reports: `gpu-visualizer/opengnm-probe/REPORT.md`,
  `gpu-visualizer/opengnm-probe/HOST-BUILD.md`, `player/docs/MORNING-BRIEFING.md`.

### 2026-12-08 — GPU Synthwave rebuilt with the Kaleidoscope/Water shader

- MD5 `f18592b15f0b38098cb2265ee012ce07`, SHA-256 `ed63753c...` — **superseded by
  2026-12-16**.
- Evidence: host (`PkgTool.Core pkg_validate --verbose`: 28 `[OK]`, 0 `[ERROR]`).

### 2026-12-09 — First shadPS4 boot attempts

- shadPS4 0.21.1 cannot mount a fake-signed OpenOrbis `.pkg` directly
  (`run-pkg-direct.log`).
- Extracted `/app0` from the package and booted it. The run aborted in the flatten
  pass: the psbc-built PS shaders read a 32-bit descriptor-table address from PS user
  SGPR 2 (`PTR_INDIRECTRESOURCETABLE startregister=2`, `address32_hi=0`). The app had
  put the descriptor table in garlic memory above 4 GiB (`run-app0.log`).
- `pm4-irq.patch` / `irq-undocumented.patch`: `InterruptSelect::IrqUndocumented = 3`
  falls through to write-confirm in both fence paths.
- Evidence: emulator (failed boot).

### 2026-12-16 — Emulator verification passes; final package e803a6fd...

Changes:
- **Descriptor table below 4 GiB.** `gpuvis/src/main.c`: the PS descriptor table is
  `static SynthDescSet psdescset;` in `.bss`, checked to be below `0x100000000`, and
  its pointer is written at `GNM_STAGE_PS` slot 2 with
  `gnmDrawCmdSetPointerUserData(&cmdbuf, GNM_STAGE_PS, 2, &psdescset)`. Uniforms stay
  in garlic memory. `freegnm-examples/shared/src/misc.c`: `clearcolortarget` and
  `cleardepthtarget` use a function-local static `ClearDescSet` and the same slot 2
  pointer. Guest addresses: clear `0x454388`, depth `0x454398`, synth `0x4543a8`
  (eboot loaded at `0x400000`).
- **opengnm HLE detection.** `opengnm/src/driver_orbis.c` (`opengnm-hle-detect.patch`):
  `opengnm_is_hle_runtime()` counts a GnmDriver module as firmware only if it has a
  mapped text segment (`segmentCount > 0`, `segmentInfo[0].address != NULL`,
  `segmentInfo[0].size != 0`). shadPS4 0.21.1 lists an HLE `libSceGnmDriver.sprx`
  with empty segments; that had wrongly selected the firmware embedded-VS path at
  `0xfe000f100`.
- **shadPS4 flatten pass.** `flatten-zero-hi.patch`: accept an immediate zero high
  word as the ReadConst base (`address32_hi = 0` shaders).
- Two earlier shadPS4 build changes stay build-only and are not in this repository:
  `externals/CMakeLists.txt`, `src/common/logging/log.cpp`, `fontft_internal.h`.
  (Later added as `gpu-visualizer/build/shadps4-build-only.patch` — see the last
  2026-12-17 entry.)

Final package (same file as the workspace copy `gpu-proof/gpuvis/GPUVIS00001.pkg`):
`gpu-visualizer/gpuvis/GPUVIS00001.pkg` — 6,619,136 bytes, MD5
`e803a6fd3865c0821db52ba3a01b1a84`, SHA-256
`f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`, packaged eboot
MD5 `5b90ae8c51b2992322e3fd591ccf5e81`.
Supersedes `fd9bf882f4425f17bf546495172f404a` (first 2026-12-16 build),
`f18592b15f0b38098cb2265ee012ce07` (2026-12-08),
`23c0e3471ce3d63b54451f82618e5ca8` (2026-12-06) and
`da20ab5a984388f743b8a5d3ff6c39d6` (pre-EOP-fix).

Emulator run (`run-app0-fix2.log`, shadPS4 0.21.1 WIP built from source at HEAD
`6e1902d9fd6176739b22c131e49d5584014f6fac`, binary SHA-256
`0ab1a675b3efe31bfbc898b9d126b1f245fff69ff87d1ed903e13b3d79907515`, Mesa lavapipe
25.2.8 CPU Vulkan, Xvfb `:99` 1280x720x24):
- Shaders: clear fs `0x2be43b26df8bd693` + embedded vs `0x9b2da5cf47f8c29f` → pipeline
  `0x78d32f144513b257`; synth fs `0x45e6d63c520a6026` + vs `0xcafdb279e34f615b` →
  pipeline `0x4181677c67b3602a`.
- `gpuvis: first frame done`, then 3600 frames in about 60 s, no fault, no
  `submit failed`, no `flip failed`, no assertion.
- Constant buffer: `shader-dumps-fix2/` (42 IR/SRT/ASL/SPIR-V dumps from this run)
  shows both SRT walkers copy 4 dwords from the static sharp table into the flat
  buffer; the synth FS IR reads `ReadConstBuffer (flatbuf_off_dw=0x0)` at offsets
  #24..#28 (`SynthUniforms`).
- `emulator-frame.png`: X11 grab at about frame 420, 1280x720, full 2D aspect-corrected
  fold (Kaleidoscope look, magenta/cyan blobs on lavender). Checked by eye; not
  pixel-compared to the CPU baseline.
- Exit code 133 after `Exiting with status code 0` is shadPS4's `exit()` stub
  (`process.cpp:474 UNREACHABLE_MSG`). It is not an app fault.
- Not verified: a console run; real GPU performance (lavapipe is CPU Vulkan; about
  60 fps is the flip cap, not a frame-time measurement).
- Evidence: emulator. Report: `gpu-visualizer/shadps4-sim/REPORT.md`.

### 2026-12-17 — Public workspace repository created

- Created `shanerm420/ps4-media-player-workspace` (public) with the current snapshot:
  `player/` (v226 source, docs, tools, gates), `gpu-visualizer/` (gpuvis source, final
  package, shadPS4 evidence, opengnm probe and patched sources), and the root
  `README.md`, `AGENTS.md`, `AGENT-LOG.md`.
- Not uploaded: older player packages v194–v225, 45 MB design PNGs, `_scratch/`,
  `opengnm-psbc` (414 MB), the shadPS4 source/build tree, Sony runtime modules
  (`.prx`/`.sprx`), host-only binaries. They stay in the Freebuff workspace.
- The old `shanerm420/ps4-media-player` repository keeps its 2026-11-26 state; its
  description now points here.
- Evidence: none (repository work).

### 2026-12-17 — Build kit and the v226 package added to the repository

- Added `gpu-visualizer/build/` — the local edits that were not yet kept as patches:
  `shadps4-build-only.patch` (3 build-only shadPS4 files),
  `freegnm-examples-descset.patch` (`shared/src/misc.c` descriptor tables in `.bss`),
  `opengnm-local-changes.patch` (EOP `INT_SEL 2`, zero-init, HLE detection, test),
  `opengnm-psbc-host-build.patch` and `config.host.mak` (host PSBC Makefile repair),
  plus `env.workspace.sh` and the `bin/` wrappers (`glslc`, `psbc`, `clang++`).
  `build/README.md` names the upstream commits and the apply order.
- Added `releases/Ultimate-Media-Player-v226.pkg` (copied from
  `player/files/Ultimate-Media-Player-v226.pkg`, MD5
  `6a1d947f90faa0c46f1450e28b1b910e`, build id `v2.26-56ac1de0c635`).
- `README.md` and `gpu-visualizer/README.md` now say what is in the repository and
  what stays out (old packages, design PNGs, upstream trees, Sony modules).
- Why: the owner asked whether the repository holds everything a future agent
  needs. The answer was no until these files were added.
- Evidence: none (files and documentation). Files: `gpu-visualizer/build/`,
  `releases/`, `README.md`, `AGENT-LOG.md`, `gpu-visualizer/README.md`.

---

## Current verified facts (2026-12-17)

| Fact | Value | Kind | Source |
|---|---|---|---|
| shadPS4 boots the app's `/app0` and runs 3600 frames | no fault; all 4 shaders and 2 pipelines compile | emulator | `gpu-visualizer/shadps4-sim/run-app0-fix2.log` |
| Constant buffer reads pass | SRT walker copies sharp; synth FS reads `ReadConstBuffer` #24..#28 | emulator | `shader-dumps-fix2/` |
| Frame content | one frame checked by eye, aspect-correct 2D fold | emulator | `emulator-frame.png` |
| Valid GPU visualizer package | MD5 `e803a6fd3865c0821db52ba3a01b1a84` | host | `gpu-visualizer/gpuvis/GPUVIS00001.pkg` |
| GPU visualizer console run | not done | — | — |
| Player v226 package | MD5 `6a1d947f90faa0c46f1450e28b1b910e`, host gates 8/8 | host | `player/docs/PROGRESS.md` |
| Player on console | last verified v138, 2026-11-25 | console | `player/docs/PROGRESS.md` |
| CPU baseline | 8 accepted looks locked (SPECTRUM, MIRROR, SCOPE, LIQUID, NEON, WORM, RAIN, SYNTHWAVE) | host | `player/files/design/baseline.json` |

## Superseded values (do not use)

| Value | Old MD5 / hash | Superseded by |
|---|---|---|
| GPU Synthwave package 2026-12-06 | `23c0e3471ce3d63b54451f82618e5ca8` | `f18592b15f0b38098cb2265ee012ce07` (12-08), then `e803a6fd...` (12-16) |
| GPU Synthwave package 2026-12-08 | `f18592b15f0b38098cb2265ee012ce07` | `e803a6fd...` (12-16) |
| GPU Synthwave package 2026-12-16 first | `fd9bf882f4425f17bf546495172f404a` | `e803a6fd...` (12-16) |
| GPU Synthwave package pre-EOP-fix | `da20ab5a984388f743b8a5d3ff6c39d6` | `23c0e347...` (12-06) |
| `GPUVIS00001.pkg` in old `gpu-proof/packages/` copy | older builds | only `gpu-visualizer/gpuvis/GPUVIS00001.pkg` is valid |
| Triangle package pre-init fix | `7b23dae075e936081c1a111cb5bd5e61` | `c1fd733985c4944a8c2319a698aa3668` (12-06) |

Note: `player/docs/MORNING-BRIEFING.md` (2026-12-06) and older reports name earlier
package MD5s. The table above and the package in `gpu-visualizer/gpuvis/` are
current.

## Open items (next steps)

1. **Console:** one run of `gpu-visualizer/gpuvis/GPUVIS00001.pkg` on the PS4 —
   owner's call. Good run: `gpuvis: start`, `first frame`, per-second `frame` lines,
   `done frames=...`; bad run: `gpuvis: FAILED stage=... rc=...`. Then pull
   `/data/Alpha PS4 test kit/gpuvis.log` (or `/data/gpuvis.log`).
2. After a good console frame and flip: 5-minute drift check (first and last minute
   separately), then decide on GPU integration into the player — a new stage.
3. Host-side follow-ups: none open for the emulator check. Optional: compare
   `emulator-frame.png` pixel-for-pixel against the CPU SYNTHWAVE baseline
   (`player/files/design/baseline.json`), and run a longer frame-time test under a
   real GPU (lavapipe is CPU Vulkan and the 60 fps cap is the flip rate).
4. Player work: read `player/docs/PROGRESS.md`, `player/docs/WORKING-PROCESS.md` and
   `player/AGENTS.md`. The CPU baseline is locked; the open player item is the console
   run of v226-era builds.
