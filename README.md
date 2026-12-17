# Ultimate PS4 Media Player — workspace snapshot

Public working snapshot of the project as of **2026-12-17**. It is written for the
owner and for any AI agent who works on the project (ChatGPT, Buffy, or a later
session).

**Read order:** this file → [AGENT-LOG.md](AGENT-LOG.md) → [AGENTS.md](AGENTS.md) →
`player/AGENTS.md` and `player/MANIFEST.md` before changing player code.

**Keep the log current.** Every update to this repository adds a dated entry to
`AGENT-LOG.md` in the same commit. The rule is in `AGENTS.md`.

## Where the project is (2026-12-17)

| Part | State | Evidence kind |
|---|---|---|
| Media player v226 (CPU renderer) | Built and host-gated. Package `Ultimate-Media-Player-v226.pkg`, MD5 `6a1d947f90faa0c46f1450e28b1b910e`. Not run on a PS4 console since v138 (2026-11-25). | host |
| GPU visualizer `GPUVIS00001.pkg` | Boots in shadPS4 0.21.1 on the host: 4 shaders compile, 2 pipelines compile, the constant buffer table reads without a fault, both draws submit, the EOP label signals, every frame flips, 3600 frames in about 60 s. | emulator |
| GPU visualizer on a PS4 console | Not run. No console install, flip, frame or frame time yet. | — |

The valid GPU visualizer package is `gpu-visualizer/gpuvis/GPUVIS00001.pkg`:
6,619,136 bytes, MD5 `e803a6fd3865c0821db52ba3a01b1a84`, SHA-256
`f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`, packaged
`eboot.bin` MD5 `5b90ae8c51b2992322e3fd591ccf5e81`. All older MD5s are superseded
(the list is in `AGENT-LOG.md`).

## What is in this repository

| Path | What it is |
|---|---|
| `AGENT-LOG.md` | The log of everything done: date, change, evidence, what is verified and what is not. **Read this second.** |
| `AGENTS.md` | Rules for agents, and the rule that keeps the log current. |
| `releases/` | Current player package for the console: `Ultimate-Media-Player-v226.pkg` (6,619,136 bytes, MD5 `6a1d947f90faa0c46f1450e28b1b910e`). The GPU visualizer package is in `gpu-visualizer/gpuvis/`. |
| `player/` | Current media player project: `rebuild/` (v226 renderer), `src/`, `docs/` (including `PROGRESS.md`, `LEDGER.md`, `MORNING-BRIEFING.md`, `GPU-VISUALIZER-APP-BRIEF.md`, `BUILDER-DIRECTIVES.md`), `tools/`, `files/bench/`, `files/gates/`, `files/design/baseline.json`, `Makefile`. |
| `gpu-visualizer/gpuvis/` | Standalone GPU Synthwave visualizer: `src/main.c`, shaders (`.glsl` + built `.sb`), `Makefile`, package metadata, final package. |
| `gpu-visualizer/shadps4-sim/` | Emulator proof: `REPORT.md`, passing and failing run logs, patches, shader dumps, frame capture, emulator hash. |
| `gpu-visualizer/opengnm-probe/` | GNM probe: `REPORT.md`, `HOST-BUILD.md`, host PM4 validation, and the patched `opengnm` and `freegnm-examples` sources used to build the app. |
| `gpu-visualizer/build/` | Host build kit: local-change patches (`shadps4-build-only.patch`, `freegnm-examples-descset.patch`, `opengnm-local-changes.patch`, `opengnm-psbc-host-build.patch`), `config.host.mak`, `env.workspace.sh`, and the `bin/` wrappers (`glslc`, `psbc`, `clang++`). `build/README.md` names the upstream commits. |
| `gpu-visualizer/history/` | Earlier EOP evidence logs (2026-12-06 to 2026-12-09). |

## What is NOT in this repository

These stay in the Freebuff cloud workspace (`/workspace/chats/...`):

- Older player packages (v194 to v225) and the GPU lab packages
  (`PS4GL-Cube/Selftest/Bloom/Vis.pkg`).
- The 45 MB design comps and target renders under `player/files/design/`
  (the lock file `baseline.json` is here).
- `_scratch/`, preview renders, and host-only build outputs (`eboot.bin`, ELF files,
  `.o` objects).
- Sony runtime modules (`libc.prx`, `libSceFios2.prx`, `right.sprx`). They are not
  ours to publish. A builder gets them from the OpenOrbis toolchain or an existing
  package, as `gpu-visualizer/opengnm-probe/HOST-BUILD.md` says.
- The full upstream trees: `opengnm-psbc` (the 414 MB Mesa/PSBC host compiler), the
  shadPS4 source/build tree under `scratch/`, and the shared glslang, Vulkan-Headers
  and SPIRV-Headers trees. `gpu-visualizer/build/README.md` names the upstream
  commits, and every local change is kept here as a patch.

All source, documents, patches and the current packages are in this repository.
The Freebuff workspace copy is not needed to continue.

## Other repositories

- `https://github.com/shanerm420/ps4-media-player` — the older public player
  repository. Its `main` is commit `fe9776a` from 2026-11-26 (v194 era) and does not
  hold the December work. Its description points here.
- Upstream sources: `PS4-OpenGNM/opengnm`, `PS4-OpenGNM/freegnm-examples`,
  `PS4-OpenGNM/opengnm-psbc`, and `shadPS4-emu/shadPS4`. This repository carries the
  local changes as patched source and as `.patch` files.

## Next steps

1. **One console run of `GPUVIS00001.pkg`** — the owner's call, not a routine step.
   Install from `/data/pkg/`, launch the GPU Visualizer tile, pull the logs. Steps
   and the good-run lines: `player/docs/MORNING-BRIEFING.md` §4 and §5 (use the
   package hash above, not the older hash in that file).
2. After a good frame and flip: run the 5-minute drift check, then decide whether
   the GPU path goes into the player. That is a new stage.
3. Host work can continue without a console. Open host items are at the end of
   `AGENT-LOG.md`.

## Keeping this repository current

Read the "How to update this log" section in `AGENT-LOG.md` and the note at the top
of `AGENTS.md`. One dated log entry per change. Old entries are superseded, never
erased.
