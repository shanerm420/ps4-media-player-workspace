# Build kit

Local changes and host helpers that are not in the patched source trees under
`../opengnm-probe/`. Upstream commits used (from `../opengnm-probe/REPORT.md`):
opengnm `4b295ca`, freegnm-examples `ffd0555`, opengnm-psbc `28697f0`;
shadPS4 `6e1902d9fd6176739b22c131e49d5584014f6fac`.

| File | What it is |
|---|---|
| `shadps4-build-only.patch` | Build-only edits to shadPS4: `externals/CMakeLists.txt`, `src/common/logging/log.cpp`, `src/core/libraries/font/fontft_internal.h`. Apply on the upstream shadPS4 source at commit `6e1902d9...`, then apply `../shadps4-sim/pm4-irq.patch` and `../shadps4-sim/flatten-zero-hi.patch`. |
| `freegnm-examples-descset.patch` | `shared/src/misc.c`: descriptor tables in `.bss` below 4 GiB, PS stage slot 2. Same content as `../opengnm-probe/freegnm-examples/shared/src/misc.c`. |
| `opengnm-local-changes.patch` | `include/pm4/sid.h` (EOP `INT_SEL 2`), `src/commandbuffer.c` (zero-init), `src/drawcommandbuffer.c` (EOP select), `src/driver_orbis.c` (HLE detection), `tests/test_drawcmd.c`. Same content as the `opengnm/` tree in `../opengnm-probe/`. |
| `opengnm-psbc-host-build.patch` | Makefile changes for the host PSBC build (restores the missing Mesa generated targets and source lists). |
| `config.host.mak` | The host PSBC config that the patched Makefile uses. |
| `env.workspace.sh` | The Freebuff workspace `env.sh`. Its paths assume the workspace layout (`gpu-proof/bin`, `gpu-proof/toolchain`, `$HOME/openorbis`). Adjust paths for another host. |
| `bin/glslc`, `bin/psbc`, `bin/clang++` | Host wrappers: `glslc` over glslang 16.7, `psbc` around `opengnm-psbc -4` for GFX7, and a `clang++` shim. They expect the workspace layout; adjust paths if needed. |

The full `opengnm-psbc` source tree is 414 MB and is not in this repository. It is a
public upstream project (`PS4-OpenGNM/opengnm-psbc`); apply
`opengnm-psbc-host-build.patch` and copy `config.host.mak` into it, then follow
`../opengnm-probe/HOST-BUILD.md`. The same applies to the shadPS4 source tree
(`shadPS4-emu/shadPS4` at commit `6e1902d9...`).
