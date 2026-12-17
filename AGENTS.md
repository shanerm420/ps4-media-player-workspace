# Working rules for this repository

Read `README.md`, then `AGENT-LOG.md`, then this file. Before you change anything
under `player/`, also read `player/AGENTS.md` (hard rules, G1–G17) and the current
state in `player/MANIFEST.md` and `player/docs/PROGRESS.md`.

## Note for future agents — keep the log current

**Every change to this repository adds a dated entry to `AGENT-LOG.md` in the same
commit.** The entry says what changed, why, the evidence (label it host, emulator or
console), what is verified and what is not, and the files touched. Old entries are
never deleted or rewritten; a fact that changes is marked "superseded by <date>" in a
new entry. Update `README.md` status when the top-level state changes.

This rule applies to every agent and every person: ChatGPT, Buffy, a later model,
the owner. If you make a change here, you write the entry here. The format is at the
top of `AGENT-LOG.md`.

## Evidence rules

- Label every claim with where it came from: **host** (PC / cloud host), **emulator**
  (shadPS4 simulation on a host), **console** (a real PS4). A simulation is not a
  console run.
- Never claim a console result that was not measured on a console.
- Give numbers with unit and conditions. No speedup claim without a measurement.
- Say what is verified, what is assumed and what is unknown. Do not repeat an
  upstream claim as our result.
- Keep superseded hashes and facts visible as superseded.

## Owner decisions that bind the work (standing)

- **No console trip unless the owner asks for one.** Owner, 2026-12: "Stop. We are
  not going to the console. The Architect is not a QA tester." A console run is the
  owner's choice, not a routine step.
- **The CPU baseline and its 8 accepted looks are locked**: SPECTRUM, MIRROR, SCOPE,
  LIQUID, NEON, WORM, RAIN, SYNTHWAVE (`player/files/design/baseline.json`). Do not
  change them.
- **Two GPU-shader deviations are accepted**: the six `vec4` pairs and the `aspect`
  multiply in the synth fragment shader. Do not reopen them.
- **The standalone GPU visualizer is a proof app**, not yet the player's renderer.
  Do not integrate it into the player before the owner decides, after a console
  result.
- **Package truth**: the only valid GPU visualizer package is
  `gpu-visualizer/gpuvis/GPUVIS00001.pkg` (MD5
  `e803a6fd3865c0821db52ba3a01b1a84`). Copies with other hashes are older and must not
  be installed.
- **Player rules apply** under `player/`: hard rules 1–11 (never change the kernel
  version string; no leaked Sony material; Circle never quits; US spelling; keep the
  UI chrome and pad scheme; SHARE is never mapped; labels under emblems; L2/R2 page;
  folder back-out returns to the same place; up/down is volume in full-screen; do not
  change an unnamed look), delivery rules, workspace rules, measurement rules and
  G1–G17 in `player/AGENTS.md`.
- **No Sony SDK material, keys or files.** OpenOrbis and open sources only. Do not
  add Sony runtime modules (`.prx`, `.sprx`) to this repository.
- Write short, plain sentences. US spelling in code and docs.

## Repository layout

- `player/` — media player project (v226): `rebuild/` (renderer), `src/`, `docs/`,
  `tools/`, `files/bench/`, `files/gates/`, `files/design/baseline.json`, `Makefile`.
- `gpu-visualizer/gpuvis/` — GPU visualizer app: `src/main.c`, shaders, `Makefile`,
  `sce_sys/` metadata, `GPUVIS00001.pkg`.
- `gpu-visualizer/shadps4-sim/` — emulator report, logs, patches, shader dumps,
  `emulator-frame.png`, emulator hash.
- `gpu-visualizer/opengnm-probe/` — GNM probe reports, host build notes, PM4 host
  validation, and the patched `opengnm` + `freegnm-examples` sources.
- `gpu-visualizer/history/` — earlier EOP logs.
- The Freebuff cloud workspace holds the full tree (all older packages, `_scratch/`,
  `opengnm-psbc`, the shadPS4 source and build tree, design PNGs).
- `shanerm420/ps4-media-player` is the older public player repository (2026-11-26
  snapshot).

## How to verify the GPU visualizer on a host

1. Build: read `gpu-visualizer/opengnm-probe/HOST-BUILD.md`. Toolchain: OpenOrbis
   PS4Toolchain, LLVM/Clang 18 + ld.lld 18, glslang 16.7, `opengnm-psbc`. The two
   Sony runtime modules (`libc.prx`, `libSceFios2.prx`) are supplied from your own
   toolchain or package.
2. shadPS4 0.21.1 built from source at `6e1902d9...`, with two patches from
   `gpu-visualizer/shadps4-sim/`: `pm4-irq.patch` (same end state as
   `irq-undocumented.patch`) and `flatten-zero-hi.patch`. The fourth patch file,
   `opengnm-hle-detect.patch`, is the opengnm change already present in
   `gpu-visualizer/opengnm-probe/opengnm/src/driver_orbis.c`. Extract `/app0`:
   `PkgTool.Core pkg_extract GPUVIS00001.pkg /tmp/pkgx3`, then run
   `shadps4 -g /tmp/pkgx3/uroot` with Mesa lavapipe (CPU Vulkan) and a 1280x720 X
   display.
3. Pass = `gpu-visualizer/shadps4-sim/run-app0-fix2.log`: 4 shaders compile, 2
   pipelines compile, `first frame done`, `done frames=3600`, no fault, no
   `submit failed`, no `flip failed`.
4. Player host gates: in `player/`, `python3 tools/session.py prove all` (needs the
   Freebuff workspace for archive-tier evidence). A gate result is valid only for the
   source hash it ran on.
