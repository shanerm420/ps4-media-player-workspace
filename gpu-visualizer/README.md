# GPU visualizer and its proof

Standalone GPU Synthwave visualizer for the PS4 (OpenOrbis + opengnm), plus the
evidence that it compiles, uploads its constants and draws. Read `AGENT-LOG.md` at the
repository root for the history and the current hashes.

| Path | What it is |
|---|---|
| `gpuvis/` | The app: `src/main.c`, `Makefile`, shaders (`assets/shaders/synth.vert.glsl`, `synth.frag.glsl`; `assets/misc/clear.frag.glsl`), built shader binaries (`.sb`), `sce_sys/` metadata, and the final package `GPUVIS00001.pkg`. |
| `shadps4-sim/` | Emulator proof. Start with `REPORT.md`. `run-app0-fix2.log` is the passing run; `run-app0.log`, `run-app0-fix1.log`, `run-pkg-direct.log` are earlier failures. `emulator-frame.png` is one captured frame. The `.patch` files at the top level: `flatten-zero-hi.patch`, `pm4-irq.patch` and `irq-undocumented.patch` (shadPS4; `pm4-irq.patch` is the active form), and `opengnm-hle-detect.patch` (opengnm). `shadps4.sha256`, `source-head.txt`. `shader-dumps-fix2/` has the 42 IR/SRT/ASL/SPIR-V dumps from the passing run. |
| `opengnm-probe/` | `REPORT.md`, `HOST-BUILD.md`, `host-validation/` (OPENGNM_GENERIC PM4 captures and validators), and the patched sources: `opengnm/` (`driver_orbis.c` HLE check; EOP `INT_SEL 2` in `include/pm4/sid.h` and `src/drawcommandbuffer.c`) and `freegnm-examples/` (`shared/src/misc.c` descriptor tables in `.bss`; `triangle/` example). |
| `build/` | Host build kit: `shadps4-build-only.patch`, `freegnm-examples-descset.patch`, `opengnm-local-changes.patch`, `opengnm-psbc-host-build.patch`, `config.host.mak`, `env.workspace.sh`, and `bin/` wrappers (`glslc`, `psbc`, `clang++`). `build/README.md` names the upstream commits and the apply order. |
| `history/` | Earlier EOP evidence logs from 2026-12-06 to 2026-12-09. |

## Package

`gpuvis/GPUVIS00001.pkg` — title **GPU Visualizer**, title id `GVIS00001`, content id
`IV0000-GVIS00001_00-GPUVISUALIZER000`, category `gde`, EOP select `INT_SEL 2`.

- Size 6,619,136 bytes
- MD5 `e803a6fd3865c0821db52ba3a01b1a84`
- SHA-256 `f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`

Older MD5s are superseded; see the table in `AGENT-LOG.md`.

## What is not committed here

- Build leftovers (`eboot.bin`, `gpuvis`, `gpuvis.oelf`, `pkg.gp4`, `.o`), regenerable
  by `make`.
- Sony runtime modules (`sce_module/libc.prx`, `libSceFios2.prx`,
  `sce_sys/about/right.sprx`) — they are not ours to publish. Supply them from your
  toolchain or an existing package (`RUNTIME_MODULE_DIR=...`).
- The upstream trees `opengnm-psbc` (the host PSBC shader compiler tree, 414 MB),
  `Vulkan-Headers`, `SPIRV-Headers`, the shared glslang toolchain, and the shadPS4
  source tree. `HOST-BUILD.md` and `build/README.md` name the commits and the patches
  that go on them.
- The older lab packages (`PS4GL-Cube/Selftest/Bloom/Vis.pkg`) and the opengnm
  hardware-smoke package.

## Build (short form)

```sh
# from the repository root, with OpenOrbis toolchain and host tools set up
# (see opengnm-probe/HOST-BUILD.md for the full prerequisites and env)
make -C gpu-visualizer/gpuvis \
  USE_OPENGNM=1 \
  OPENGNM_PATH=../opengnm-probe/opengnm \
  FREEGNM_PATH=../opengnm-probe/opengnm \
  RUNTIME_MODULE_DIR=<dir with libc.prx and libSceFios2.prx> -j4
```

The workspace build used the `env.sh` helper (clang 18, ld.lld, glslang 16.7,
`opengnm-psbc`, `gpu-proof/bin/glslc` and `gpu-proof/bin/psbc` shims). Copies are in
`build/` as `env.workspace.sh` and `build/bin/`. The package container hash changes
on every build; compare extracted contents when it matters.
