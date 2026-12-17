# opengnm-psbc host build — repaired 2026-12-06

The host build no longer stops at Mesa's missing `u_format_gen.h`. The vendored
PSBC Makefile had omitted several Mesa custom targets and source lists; the
generated headers and tables are now part of the build.

## Host prerequisites

- Ubuntu 24.04 with the workspace `env.sh` sourced.
- LLVM/Clang 18 + `ld.lld` 18 from `$HOME/llvm18/bin`.
- `libtinfo.so.5` on the loader path (`/tmp/tinfo5/lib/x86_64-linux-gnu` in
  this workspace; `env.sh` adds it).
- OpenOrbis PS4Toolchain at `$HOME/openorbis/PS4Toolchain`.
- Python 3 venv with Mako and PyYAML:

```sh
cd gpu-proof/opengnm-probe
python3 -m venv .venv
.venv/bin/pip install mako pyyaml
```

`config.host.mak` points `PYTHON` at `../.venv/bin/python`.

## PSBC host build

```sh
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh
cd gpu-proof/opengnm-probe/opengnm-psbc
make -j4
```

`make` now defaults to `CONFIG=config.host.mak`. It builds `libpsbc.a` and the
`opengnm-psbc` CLI. The Makefile now generates:

| generated file | source |
|---|---|
| `src/util/format/u_format_gen.h` | `u_format_table.py u_format.yaml --enums` |
| `src/util/format/u_format_pack.h` | `u_format_table.py u_format.yaml --header` |
| `src/util/format/u_format_table.c` | `u_format_table.py u_format.yaml` |
| `src/util/format_srgb.c` | `format_srgb.py` |
| `src/util/shader_stats.h` | `process_shader_stats.py` |
| `src/compiler/builtin_types.h/.c` | `builtin_types_h.py` / `builtin_types_c.py` |
| `src/vulkan/util/vk_struct_type_cast.h` | `vk_struct_type_cast_gen.py` + `vk.xml` |
| `src/amd/common/amd_cp_packets_gfx11.h` and `gfx12.h` | `parse_cp_pm4_table_data_json.py` |
| `src/amd/common/gfx10_format_table.c` | `gfx10_format_table.py` |

The x86 BLAKE3 SIMD files are compiled with their own `-msse4.1`, `-mavx2` or
`-mavx512*` flags; the baseline flags cannot inline their intrinsics.

## GLSL front end

The release has no `glslc` binary in the workspace, so
`gpu-proof/bin/glslc` is a glslc-compatible wrapper over the Khronos glslang
16.7 `glslangValidator` in `gpu-proof/toolchain/bin`. It accepts the
`-fshader-stage=... input -o output` form used by the freegnm examples and
emits SPIR-V. `opengnm-psbc` is the real PS4 shader compiler.

`gpu-proof/bin/psbc` wraps `opengnm-psbc -4` so the example makefiles target
base PS4 (GFX7) instead of the PSBC default PS5/GFX10.3.

## Triangle package

```sh
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh
cd gpu-proof/opengnm-probe/freegnm-examples/triangle
make clean
make USE_OPENGNM=1 \
  OPENGNM_PATH=../../opengnm \
  FREEGNM_PATH=../../opengnm \
  RUNTIME_MODULE_DIR=/workspace/chats/d735ba8c00467668efca5fc4/incoming2/files/ps4-media-player/sce_module
```

This produces `IV0000-FGNM00000_00-TRIANGLESAMPLE00.pkg`. The package includes
the GFX7 `tri.vert.sb`, `tri.frag.sb`, and `clear.frag.sb` assets, `eboot.bin`,
and the two runtime modules.

## Verification

```sh
$OO_PS4_TOOLCHAIN/bin/linux/PkgTool.Core pkg_validate --verbose \
  IV0000-FGNM00000_00-TRIANGLESAMPLE00.pkg
readelf -Ws tri | grep -E 'sceGnm|sceVideoOut'
```

No PS4 is present here and none is needed for the packet check. The host
`OPENGNM_GENERIC` backend was built in a clean copy and its full test suite passed;
`host-validation/triangle_generic.c` captures the triangle PM4 stream and
`host-validation/validate_triangle_pm4.py` checks the draw packet. The resulting package is
`gpu-proof/packages/FGNM00000-triangle.pkg` (MD5 `c1fd733985c4944a8c2319a698aa3668`).

This is a command-stream and package check, not a rendered frame.

## GPU Synthwave app package

```sh
source /workspace/chats/d735ba8c00467668efca5fc4/env.sh
make -C gpu-proof/gpuvis \
  USE_OPENGNM=1 \
  OPENGNM_PATH=../opengnm-probe/opengnm \
  FREEGNM_PATH=../opengnm-probe/opengnm \
  RUNTIME_MODULE_DIR=/workspace/chats/d735ba8c00467668efca5fc4/incoming2/files/ps4-media-player/sce_module \
  -j4
```

The standalone GPU Synthwave package is `gpu-proof/packages/GPUVIS00001.pkg`
(6,619,136 bytes, MD5 `f18592b15f0b38098cb2265ee012ce07`, SHA256
`ed63753c9f9ee785bb41dd921a5c3c9c24d71fb32c596abdc0ef4dd4af43a341`, built
2026-12-08 with the Kaleidoscope/Water fragment shader). Rebuilt 2026-12-16 with the
emulator descriptor-table fix: MD5 `e803a6fd3865c0821db52ba3a01b1a84`, SHA256
`f109013f780001c13bb4df653288b49e13ef6e50900c5432122997a7be42e420`; this supersedes
the MD5 and SHA256 above.
`PkgTool.Core pkg_validate --verbose` exits 0 with 28 `[OK]` and 0 `[ERROR]`. The
packaged `synth.vert.sb` (244 B), `synth.frag.sb` (864 B) and `clear.frag.sb`
(240 B) match the built assets byte for byte; `verify_sb.py` confirms their
PSSL/GNM headers, shader types and PS4 CRC32. The container hash is stamped at
build time (`<volume_ts>` in `pkg.gp4`, `PUBTOOLINFO c_date` in `PARAM_SFO`), so
it changes on every build; compare extracted contents when reproducibility
matters.

The host stream `host-validation/synthwave_generic.c` uses those packaged
shaders and mirrors the app's clear, graphics-write wait and full-screen pass. The app's
CPU loop writes the 24 bar heights, their bass/mid/high thirds, `aspect` and `time`;
the shader derives the kaleidoscope fold, ripples and palette per pixel. There is no CPU pixel loop.
It produced 436 bytes / 109 dwords / 23 PM4 packets, with two clean
`DRAW_INDEX_AUTO` packets (`0xc0012d00`, count 1, size 3, predication 0, index
count 3, initiator 2): the clear is `GNM_PT_RECTLIST` (0x11) at dword 72 and the
Synthwave pass is `GNM_PT_TRILIST` (0x4) at dword 96; the last packet is EOP and
no `SET_PREDICATION` packet appears. `validate_synthwave_pm4.py` passes. The raw
PM4 bytes carry the constant-buffer and shader addresses, so the raw digest
changes per run; the decoded JSON (`synthwave-pm4-validation.json`) is the
evidence, not a fixed MD5.

This is a package and command-stream check, not a rendered frame. No console or
shadPS4 boot was attempted, and no frame time is claimed.
