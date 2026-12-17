# shadPS4 host simulation of GPUVIS00001.pkg

Date: 2026-12-16
Result: **CLEAN for the requested emulator check.** The package boots, all four
shaders compile, both graphics pipelines compile, the constant buffer table is
read without a fault, both draws submit, the EOP label signals, the frame flips,
and the app runs all 3600 frames. The only trap is shadPS4's own `exit()` stub,
after the guest has returned 0 (see "Exit status").

## What was tested

Package under test: `gpu-proof/packages/GPUVIS00001.pkg`

- Size 6,619,136 bytes, MD5 `e803a6fd3865c0821db52ba3a01b1a84`,
  SHA256 `f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`.
- Packaged `eboot.bin` MD5 `5b90ae8c51b2992322e3fd591ccf5e81`.
- Supersedes MD5 `f18592b15f0b38098cb2265ee012ce07` (2026-12-08) and MD5
  `fd9bf882f4425f17bf546495172f404a` (first 2026-12-16 build). Same copy as
  `gpu-proof/gpuvis/GPUVIS00001.pkg`, built by `gpu-proof/gpuvis/Makefile`.

shadPS4 cannot mount the fake-signed OpenOrbis `.pkg` directly
(`run-pkg-direct.log`). This simulation boots `/app0` extracted from the same
package with `PkgTool.Core pkg_extract gpu-proof/packages/GPUVIS00001.pkg /tmp/pkgx3`
(`/tmp/pkgx3/uroot`).

## Emulator build

- Source `scratch/shadps4-build`, git HEAD `6e1902d9fd6176739b22c131e49d5584014f6fac`,
  version 0.21.1 WIP.
- Binary `scratch/shadps4-build/build/shadps4`, SHA256
  `0ab1a675b3efe31bfbc898b9d126b1f245fff69ff87d1ed903e13b3d79907515`
  (`shadps4.sha256`).
- Functional patches in this binary:
  - `pm4-irq.patch`: `InterruptSelect::IrqUndocumented = 3` falls through to
    write-confirm in both fence paths (the required change).
  - `flatten-zero-hi.patch`: the flatten pass accepts an immediate zero high
    word as the ReadConst base (`address32_hi = 0` shaders).
  - `opengnm-hle-detect.patch`: `opengnm_is_hle_runtime()` counts a GnmDriver
    module as firmware only if it has a mapped text segment. shadPS4 0.21.1
    lists its HLE `libSceGnmDriver.sprx` in the module list with empty segments.
- Build-only patches: `externals/CMakeLists.txt`, `src/common/logging/log.cpp`,
  `src/core/libraries/font/fontft_internal.h`.
- Host graphics: Mesa lavapipe 25.2.8 (CPU Vulkan), Xvfb `:99` 1280x720x24.

## App changes in this package (2026-12-16)

- `gpu-proof/gpuvis/src/main.c`: PS descriptor table `static SynthDescSet
  psdescset;` in `.bss`, check that it is below 4 GiB, write its pointer with
  `gnmDrawCmdSetPointerUserData(&cmdbuf, GNM_STAGE_PS, 2, &psdescset)`. The
  uniform buffer stays in garlic memory.
- `gpu-proof/opengnm-probe/freegnm-examples/shared/src/misc.c`:
  `clearcolortarget` and `cleardepthtarget` put their 16-byte `ClearDescSet` in
  function-local static `.bss`, with the same slot 2 pointer.
- Cause: psbc-built PS shaders read a 32-bit descriptor-table address from PS
  user SGPR 2 (`address32_hi = 0`), so the table must be below 4 GiB. Guest
  addresses: `clearcolortarget.descset` 0x454388, `cleardepthtarget.descset`
  0x454398, `psdescset` 0x4543a8 (eboot loaded at 0x400000).

## What passed (run-app0-fix2.log)

- L5: `shadps4 emulator v0.21.1 WIP`, revision `6e1902d9...`.
- L133: `Loading module eboot.bin to 0x400000`.
- L205/217/225: `gpuvis: start`, `video 1280x720`,
  `shaders vs_inputs=0 vs_exports=1 ps_inputs=1`.
- Clear pipeline: L227 `Compiling fs shader 0x2be43b26df8bd693` (clear.frag),
  L230 `Compiling vs shader 0x9b2da5cf47f8c29f` (embedded fullscreen VS via
  shadPS4 HLE), L231 `Compiling graphics pipeline 0x78d32f144513b257`.
- Synth pipeline: L233 `Compiling fs shader 0x45e6d63c520a6026` (synth.frag),
  L235 `Compiling vs shader 0xcafdb279e34f615b` (synth.vert), L238
  `Compiling graphics pipeline 0x4181677c67b3602a`.
- L226 `gpuvis: first frame`, L239 `gpuvis: first frame done`.
- L240..L299 frame log 0..3540; L300 `gpuvis: done frames=3600` (~60 s).
- No `Assertion Failed`, no fault/signal, no `submit failed`, no `flip failed`.

Each frame (main.c loop) fills the uniforms, submits the command buffer (clear
draw, synth draw, EOP event write), waits for `*label == 1`, then flips. The
loop reaching 3600 frames means the GPU command processor completed both draws
and wrote the EOP label in every frame; a fault in either draw would stall the
label wait.

## Constant buffer uploads (emulator evidence)

- `shader-dumps-fix2/fs_0x2be43b26df8bd693.srtprogram.txt` and
  `fs_0x45e6d63c520a6026.srtprogram.txt`: both SRT walker programs do
  `mov rdi, [rdi+0x08]` (pointer from PS user data slot 2, dwords 8..15), mask
  to 48 bits, then copy 4 dwords from `[rdi]` to flat buffer `[rsi+0x40..0x4c]`
  (the 16-byte V# sharp from the static table).
- Synth FS IR (`fs_0x45e6d63c520a6026.pre-res-patch.irprogram.txt`): `ReadConst
  (flags=0x10..0x13)` from SGPR2, then `ReadConstBuffer (sharp_source=false,
  flatbuf_off_dw=0x0)` at offsets #24..#28 (SynthUniforms). The uniforms are
  read through the sharp the walker copied from the table.
- No SRT walker fault in the run.
- `emulator-frame.png`: X11 grab of the Xvfb root at ~9 s into a separate run
  (~frame 420), 1280x720, shows the full synth frame (Kaleidoscope look,
  magenta/cyan blobs on lavender). The 2D fold is aspect-corrected and colored;
  with zero uniforms (`aspect = 0`) the fold collapses to horizontal bands.
  This is one captured frame checked by eye, not a pixel comparison against the
  CPU baseline.

## Exit status

After `gpuvis: done frames=3600` the guest returns 0 and calls `exit()`.
shadPS4 0.21.1 `process.cpp:474` implements `exit()` as
`UNREACHABLE_MSG("Exiting with status code {}", status)`, so the emulator traps
after printing `Exiting with status code 0`; the shell reports exit code 133
from that trap. This happens after the app finished and is a shadPS4 HLE limit,
not an app fault.

## Not verified / limits

- No PS4 console run (not planned).
- Vulkan is lavapipe (CPU), not a real GPU; ~60 fps is flip-capped, not a
  performance measurement.
- Frame content was checked by eye on one frame, not compared pixel for pixel
  with the CPU baseline.
- The earlier "non-GCN shader bytes" hypothesis in this report was wrong and is
  superseded: the psbc GCN code is valid. The flatten assert came from the
  32-bit descriptor-table address model (above).

## Files

- `run-app0-fix2.log`: full emulator log of the passing run.
- `emulator-frame.png`: X11 frame grab from the emulator run.
- `shader-dumps-fix2/`: shader IR, SRT walker, SPIR-V and binary dumps of the
  run (`dump_shaders=true` was restored to `false` in
  `~/.local/share/shadPS4/config.json` after the run).
- `dumps/`: old pre-fix IR dump (kept for history).
- `shadps4.sha256`: SHA256 of the emulator binary.
- `source-head.txt`: shadPS4 source revision and diff stat.
- `pm4-irq.patch`, `irq-undocumented.patch`: IrqUndocumented change.
- `flatten-zero-hi.patch`: flatten pass change.
- `opengnm-hle-detect.patch`: opengnm HLE runtime detection change.
- `run-app0.log`, `run-app0-fix1.log`: earlier failed runs.
- `run-pkg-direct.log`: direct `.pkg` boot fails.
