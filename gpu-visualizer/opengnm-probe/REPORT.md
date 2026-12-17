# GPU probe — opengnm on PS4, 2026-12-06

**Status (2026-12-06):** the host GPU build pipeline is functional; the GFX7 triangle
package is built and package-validated, and the triangle's PM4 draw packet passes an
independent host decode. No console was used.

## Verdict first

- **Build / link / package: PASS.** The OpenOrbis LLVM 18 toolchain, opengnm, a PS4 GNM
  hardware-smoke program, the host PSBC shader compiler, and a GFX7 triangle package all
  built here.
- **Hardware run and frame-time measurement: NOT RUN.** This cloud workspace has no PS4
  console and no reachable console host. No frame time at 1920x1080 or 960x540 was measured.
  The upstream claims are not our measurements.
- **Integration into `rebuild/look.c`: NO, not as a drop-in.** `look.c` is a CPU per-pixel
  renderer. opengnm is the PS4 GNM API library; the Xash3D OpenGL layer is its separate
  `ref/gl/gnm_shim`, tied to the Xash3D engine's device and swap chain. This is a renderer
  port, not a look-system edit. See “Why this is not a `look.c` change” below.

## What was built

Probe workspace: `gpu-proof/opengnm-probe/`

| artifact | size | what it is |
|---|---:|---|
| `opengnm/libopengnm.a` | 1.8 MB | opengnm built for Orbis/PS4 |
| `opengnm/opengnm_hw_smoke.elf` | 377 KB | PS4 ELF linked against opengnm |
| `opengnm/IV0000-OGNM00001_00-OPENGNMHWSMOKE00.pkg` | 6.4 MB | installable `gd` package, package checks passed |
| `opengnm-psbc/opengnm-psbc` | 46 MB | host SPIR-V → PS4 shader compiler; repaired Mesa host build |
| `freegnm-examples/triangle/IV0000-FGNM00000_00-TRIANGLESAMPLE00.pkg` | 6.4 MB | standalone GFX7 triangle package; package validation PASS |

Upstream commits used:

- `PS4-OpenGNM/opengnm` `4b295ca`
- `PS4-OpenGNM/freegnm-examples` `ffd0555`
- `PS4-OpenGNM/opengnm-psbc` `28697f0`

The built probe is the upstream **opengnm hardware smoke**, not a triangle. It allocates
garlic memory, initializes a GNM command buffer, emits default hardware state, submits a
zero-count draw, writes an EOP label, and waits for it. It proves the command-submission
path, not rasterization. Its source is
`opengnm/tests/hardware_smoke.c`.

The visual triangle source is
`freegnm-examples/triangle/src/main.c` with
`assets/misc/tri.vert.glsl` and `tri.frag.glsl`. It is now built as a separate GFX7
package; see “Host PSBC repair and triangle package” below.

## Hardware-smoke code path

The core of the built probe:

```c
GnmCommandBuffer cmd = sceGnmCmdInit(mapped, kCommandDwords, NULL, NULL);
sceGnmDrawCmdInitDefaultHardwareState(&cmd);
sceGnmDrawCmdDrawIndexAuto(&cmd, 0);
sceGnmDrawCmdEventWriteEop(&cmd, GNM_CACHE_FLUSH_AND_INV_TS_EVENT,
                           (uint64_t)(uintptr_t)eop_label,
                           GNM_DATA_SEL_SEND_DATA64, 0x4f50474e534d4b45ULL);

const uint32_t dcb_size =
    (uint32_t)((uintptr_t)cmd.cmdptr - (uintptr_t)cmd.beginptr);
void *dcb_addrs[1] = { cmd.beginptr };
uint32_t dcb_sizes[1] = { dcb_size };

sceGnmSubmitCommandBuffers(1, dcb_addrs, dcb_sizes, NULL, NULL);
sceGnmSubmitDone();
```

It presents a diagnostic screen through VideoOut, then holds with a green screen on pass
or red on failure. It does **not** contain a frame-time loop.

## Host PSBC repair and triangle package

The original host build stopped at `src/util/format/u_formats.h` including the missing
generated `util/format/u_format_gen.h`. This was not fixed with a copied header: the
vendored PSBC Makefile had omitted Mesa's custom targets and generated source lists. The
build now generates the format enum/header, the format description table, sRGB tables,
shader-stat metadata, built-in GLSL types, Vulkan struct casts, CP packet headers, and the
GFX10/11 format tables. The x86 BLAKE3 SIMD files also get their own `-msse4.1`, `-mavx2`
and `-mavx512*` flags. The exact setup is in `HOST-BUILD.md`; plain `make` now uses
`config.host.mak`.

Host versions used:

```text
clang 18.1.8 / ld.lld 18.1.8
opengnm-psbc at gpu-proof/opengnm-probe/opengnm-psbc/opengnm-psbc
Khronos glslangValidator 16.7.0 (glslc-compatible wrapper)
```

The release has no upstream `glslc` binary in the workspace, so `gpu-proof/bin/glslc` is a
compatibility shim over glslang 16.7; `opengnm-psbc` is the real PS4 shader compiler.
`gpu-proof/bin/psbc` wraps it with `-4` for GFX7. The triangle build is:

```sh
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh
cd gpu-proof/opengnm-probe/freegnm-examples/triangle
make clean
make USE_OPENGNM=1 OPENGNM_PATH=../../opengnm FREEGNM_PATH=../../opengnm \
  RUNTIME_MODULE_DIR=/workspace/chats/d735ba8c00467668efca5fc4/incoming2/files/ps4-media-player/sce_module
```

Built package: `gpu-proof/packages/FGNM00000-triangle.pkg` (6,619,136 bytes), rebuilt
from the triangle example against the fixed opengnm archive. The package includes
`eboot.bin`, the two runtime modules, and three GFX7 shader binaries: `tri.vert.sb`
(296 bytes), `tri.frag.sb` (248 bytes), and `clear.frag.sb` (240 bytes). Each shader has
the `Shdr` magic at offset 0x24.

Host checks:

- `PkgTool.Core pkg_validate --verbose` → status 0; all PKG hashes and signatures OK.
- `readelf -Ws tri` → 26 undefined `sceGnm*` imports and 18 undefined `sceVideoOut*`
  imports (the static link contains 291 `sceGnm*` symbol entries), including
  `sceGnmSubmitCommandBuffers`, `sceGnmSubmitDone`, `sceVideoOutOpen`,
  `sceVideoOutSubmitFlip`, `sceGnmSetEmbeddedVsShader` and
  `sceGnmSetEmbeddedPsShader`.
- MD5 `c1fd733985c4944a8c2319a698aa3668`; SHA256
  `56c73dbe42ca9b8655ce6d94ab5049fdb32f3228f7cf8d46772844af32913055`.
- No console was used; the package has not been installed or rendered on hardware. The
  pre-fix package is retained as `FGNM00000-triangle-preinitfix.pkg` (MD5
  `7b23dae075e936081c1a111cb5bd5e61`) for audit.

## Host OPENGNM_GENERIC PM4 validation (2026-12-06)

The host testbed is the generic backend, not a console. `opengnm` was built with
`config.generic.mak` in a clean `scratch/opengnm-generic` copy; its full host suite passes.
`host-validation/triangle_generic.c` runs the triangle's command sequence (hardware init,
primitive setup, render target, viewport, `GNM_PT_TRILIST`, `DrawIndexAuto(3)`, EOP)
through that backend and dumps the DCB. `host-validation/validate_triangle_pm4.py` decodes
the dump independently.

The first capture exposed a real defect: `sceGnmCmdInit` left `GnmCommandBuffer.flags`
uninitialized, so the draw header was `0xc0012d01` — predication set with no predication
packet. `src/commandbuffer.c` now zero-initializes the command buffer, and
`tests/test_drawcmd.c` asserts that the draw predication bit is zero. After the fix the
same capture is:

| field | value |
|---|---|
| stream | 1,232 bytes / 308 dwords / 55 packets |
| DRAW_INDEX_AUTO offset | 295 dwords |
| header | `0xc0012d00` — type 3, opcode `0x2d`, count 1, size 3, predication 0 |
| index count | **3** |
| draw initiator | **2** — `V_0287F0_DI_SRC_SEL_AUTO_INDEX` |
| following packet | `0xc0021000` — NOP, count 2 |
| `VGT_PRIMITIVE_TYPE` | `R_030908` = **4** (`GNM_PT_TRILIST`) |
| predication packet | none |
| final packet | `0x47` `EVENT_WRITE_EOP` |

Raw PM4: `host-validation/triangle-generic.pm4` (MD5
`5ac48159e96c7b057a010794b5c657bf`); decoded result:
`host-validation/triangle-pm4-validation.json` (all assertions pass). The fixed package
was relinked against that archive: `tri` MD5 `eb01ef069d671a6d42eb1d8b81231725`, `eboot.bin`
MD5 `656dff09658c122d679ed8becf846970`.

This is a host command-stream and package result. It does not render a frame; no shadPS4
boot was needed for this packet-level check, and no GPU frame time is claimed.

## Exact reproduction / toolchain flags

The workspace setup is in `env.sh`:

```sh
_ENV_ROOT=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]:-$0}")" && pwd)
export PATH="$HOME/llvm18/bin:$_ENV_ROOT/bin:$_ENV_ROOT/gpu-proof/bin:$_ENV_ROOT/gpu-proof/toolchain/bin:$PATH"
export OO_PS4_TOOLCHAIN="$HOME/openorbis/PS4Toolchain"
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH="$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu:/tmp/tinfo5/lib/x86_64-linux-gnu"
```

Verified versions:

```text
clang 18.1.8, ld.lld 18.1.8
OpenOrbis PS4Toolchain at $HOME/openorbis/PS4Toolchain
```

Build:

```sh
cd gpu-proof/opengnm-probe
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh

# opengnm itself
make -C opengnm lib CC=clang AR=llvm-ar

# PS4 ELF
make -C opengnm hardware-smoke CC=clang LD=ld.lld AR=llvm-ar

# installable package; use the app's runtime modules because the toolchain's
# bin/data/modules directory has no libc.prx / libSceFios2.prx
make -C opengnm hardware-smoke-pkg CC=clang LD=ld.lld AR=llvm-ar \
  RUNTIME_MODULE_DIR=/workspace/chats/d735ba8c00467668efca5fc4/incoming2/files/ps4-media-player/sce_module
```

Important build detail: `make CC=... AR=...` is required. The opengnm Makefile uses
`CC?=clang`, but GNU make's built-in `CC=cc` wins, and `/usr/bin/cc` cannot accept
`--target=x86_64-ps4-elf`. Without the override the build fails at the first source file.

The ELF link uses the OpenOrbis `link.x`, `crt1.o`, `-lc -lkernel -lSceGnmDriver
-lSceVideoOut`, and `-m elf_x86_64`. Packaging uses `create-fself`, `create-gp4`, and
`PkgTool.Core` from the toolchain. `PkgTool.Core` needs OpenSSL 1.1 and
`DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`; both are in `env.sh`.

## What the Xash3D opengnm path actually is

The Xash3D port's PS4 renderer is not “opengnm is a GL/GLSL driver”. It is three layers:

1. **`engine/platform/ps4/gnm/gnm_dev.c`** owns GPU memory, command buffers, submits,
   display and flips. `engine/platform/ps4/vid_gnm.c` opens it.
2. **`ref/gl/gnm_shim/gnm_shim.c`** implements a *fixed-function OpenGL subset* over that
   device: GL state, matrices, `glBegin`/`glEnd`, client arrays, textures, buffers,
   `glReadPixels`. It is part of Xash3D's `ref_gl`, not a standalone library.
3. **`PS4-OpenGNM/opengnm`** is the GNM API library underneath (`sceGnm*`/`sceGpa*`), not
   an OpenGL or GLSL runtime. The GL shim's shaders are precompiled at **build time** from
   `ref/gl/gnm_shim/shaders` with `glslang` to SPIR-V and `opengnm-psbc` to PS4 shader
   binaries. The shim selects among precompiled variants for texture environment, vertex
   color, alpha test and fog; it does not compile arbitrary GLSL at runtime.

Xash3D's own build instructions (`Documentation/ps4.md`) are:

```sh
git submodule update --init --checkout --recursive \
  3rdparty/opengnm/opengnm 3rdparty/opengnm-psbc 3rdparty/glslang

OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain \
CC=clang-18 CXX=clang++-18 ./waf configure -T release --ps4
./waf build
```

Requirements: LLVM/Clang 18 **with lld 18** (newer OpenOrbis libraries do not work),
Python 3 with Mako and YAML, host C/C++ compilers, and `PkgTool.Core` with OpenSSL 1.1.
The resulting package is
`build/engine/IV0000-XASH00001_00-XASH3DFWGSPS4000.pkg`.

The Xash3D status page claims 1920x1080, 60 FPS with vsync, **about 1-3 ms CPU and 1-2 ms
GPU per frame**, checked on firmware 13.02. That is the whole Xash3D engine's claim, not a
standalone probe, and it is not our measurement. I did not verify the 23 ms Vulkan figure
either; no Vulkan build or console run was performed.

The upstream opengnm packaging document reports the `FGNM00000` triangle package as
“PASS: visible triangle sample at 60 FPS” and the cube at about 2% CPU on hardware. Those
are upstream results, not local measurements. The `freegnm-examples` README also warns
that none of the examples were tested on a Pro/NEO console.

## Why this is not a `look.c` change

`rebuild/look.c` is a CPU renderer: `scene_render()` is a `for (y)`/`for (x)` loop calling
a scene function per pixel and writing a `uint32_t` buffer. The player's existing SDL/PS4
video path owns presentation. The Xash3D GL shim is coupled to Xash3D's `gnm_dev` device,
its `vid_gnm` window and its flip/swap chain. To render a visualizer on the GPU you would
need to add, at minimum:

- a GNM device and a second renderer with its own render targets and swap/present path;
- a shader build step (GLSL → SPIR-V → PSBC → PS4 shader binary) and shader-variant
  management;
- a way to hand the GPU-produced frame to the player without fighting SDL/VideoOut for the
  one scan-out owner;
- a separate fallback path for the 8 accepted CPU looks, which must remain the baseline.

That is a renderer port, not a change to `look.c`. A standalone GPU visualizer app is
realistic; the existing `gpu-proof/PS4GL-Vis.pkg` lab (a different, direct-GNM driver that
the directive rejects) already ports all 22 looks as a lab and is explicitly not the
player's renderer. The Xash3D opengnm/GL-shim route would be another such app unless the
player's renderer is replaced.

## Blockers

1. **Physical console is not the testbed.** No console was used. The host generic backend
   built, submitted through its no-op runtime, and produced a decodable PM4 stream; the
   package is package-validated. A full emulator boot is optional and was not needed for
   the packet check.
2. **Host shader compiler: RESOLVED.** `opengnm-psbc` builds after the Mesa generated
   targets and source lists were restored; the triangle package is built and package-gated.
3. **No raster or frame-time result.** The draw packet is structurally correct, but the
   host harness does not rasterize a triangle and no GPU frame cost was measured. The
   hardware smoke is also a zero-count draw/EOP probe; it proves submission, not
   rasterization cost.

## What would settle it

- The host packet result is already settled: the generic backend emits the expected
  `DRAW_INDEX_AUTO` packet and the package validates. A full runtime boot under shadPS4 is
  optional if a rendered frame is wanted; it is not required for this result.
- For a frame-time number, add timestamps around the submit/flip loop and run it at the two
  canvas sizes; a 60 FPS vsync cap alone is not a frame-time measurement.

## GPU Synthwave app result (2026-12-08)

The standalone GPU Synthwave app is built as
`gpu-proof/packages/GPUVIS00001.pkg`: 6,619,136 bytes, MD5
`f18592b15f0b38098cb2265ee012ce07`, SHA256
`ed63753c9f9ee785bb41dd921a5c3c9c24d71fb32c596abdc0ef4dd4af43a341`
(2026-12-08, Kaleidoscope/Water fragment shader).
Rebuilt 2026-12-16 with the emulator descriptor-table fix: MD5
`e803a6fd3865c0821db52ba3a01b1a84`, SHA256
`f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`; this
supersedes the MD5 and SHA256 above.
`PkgTool.Core pkg_validate --verbose` exits 0 with 28 `[OK]` and no `[ERROR]`;
the package contains the title metadata, icon and the three graphics assets. The
packaged GFX7 shaders are `synth.vert.sb` (244 B), `synth.frag.sb` (864 B) and
`clear.frag.sb` (240 B); all three pass `verify_sb.py` structural and PS4 CRC32
checks, and the packaged bytes match the built files. The container hash is
stamped at build time (`<volume_ts>` and `PUBTOOLINFO c_date`), so it is not
reproducible across builds; the extracted contents are.

The `OPENGNM_GENERIC` host capture uses the packaged shaders and mirrors the
app's clear, graphics-write wait and full-screen Synthwave draw. The CPU contract is the
architectural one: `synth_fill` writes the 24 bar heights, their bass/mid/high
thirds, `aspect` and `time`; the fragment shader does every pixel calculation.
No CPU pixel loop exists. It produced 436 bytes / 109 dwords / 23 PM4 packets and
two clean `DRAW_INDEX_AUTO` packets, both header `0xc0012d00` (type 3, opcode
0x2d, count 1, size 3, predication 0), index count 3, auto-index initiator 2. The
clear packet at dword 72 is `GNM_PT_RECTLIST` (0x11); the Synthwave packet at
dword 96 is `GNM_PT_TRILIST` (0x4). The last packet is EOP and there is no
`SET_PREDICATION` packet. `host-validation/validate_synthwave_pm4.py` passes.
The raw PM4 digest varies per run because the stream carries the constant-buffer
and shader addresses; the decoded JSON is the evidence. This proves package
integrity and command construction only, not a rendered frame, a console boot or
a frame time.

## Notes on the current baseline

`files/design/baseline.json` now records **8 accepted / 15 captured / 0 not baselined**.
SPECTRUM was accepted on 2026-12-06 with its accepted source id `30eb5406b0dc`;
SYNTHWAVE was accepted on 2026-12-06 with source id `d440ec2676cb`. The accepts are
LIQUID, MIRROR, NEON, RAIN, SCOPE, SPECTRUM, WORM and SYNTHWAVE.

The CPU Synthwave Grid is the 23rd renderer look (`rebuild/look.c`) and is now the eighth
baseline accept. It has no concept comp and no `docs/visualizers.csv` row, and it is
deliberately not wired into `make check`, `make sweep`, `make gates` or `session.py`; the
witness reports 23 compared, 23 identical, 0 not baselined. The standalone GPU
visualizer is now built and host-validated as `GPUVIS00001.pkg` (above); its package and
PM4 result do not change the CPU baseline or the accepted-look counts. The app brief is
`incoming2/files/ps4-media-player/docs/GPU-VISUALIZER-APP-BRIEF.md`.
