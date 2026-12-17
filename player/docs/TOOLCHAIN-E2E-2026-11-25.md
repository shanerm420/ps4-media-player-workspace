# The toolchain, end to end, 2026-11-25

Every stage from source to an installable package, run on a cleaned tree, with
what was observed and what it proves. The point is not that the build finished -
it is that each link in the chain was checked against the thing it claims, and
that the gates fail when they should.

## The chain, in order

| # | Stage | What was run | What it showed |
|---|-------|--------------|----------------|
| 1 | Compiler | `clang --version`, Makefile flags | clang 18.1.8, `--target=x86_64-pc-freebsd12-elf`, `-O2 -fPIC -funwind-tables`, openorbis sysroot |
| 2 | Linker | `ld.lld` with `link.x`, `crt1.o`, 14 libs | links: `-lc -lkernel -lc++ -lSdl2 -lSceVideoOut -lSceCommonDialog -lSceUserService -lSceAudioOut -lScePad -lSceSysmodule -lSceSystemService -lSceGnmDriver -lSceAvPlayer -lSceNetCtl -lm` |
| 3 | Self | `create-fself --paid 0x3800000000000011` | eboot starts `4F 15 3D 1D` (SELF), 3,058,736 bytes with effects |
| 4 | SFO | `PkgTool sfo_new/sfo_setentry` | 13 entries; `APP_VER` = `VERSION` = 1.43; `TITLE_ID` BREM00001; `CONTENT_ID` matches the gp4; `CATEGORY gd`; `SYSTEM_VER 0` |
| 5 | gp4 | `create-gp4` | five files: eboot, `libc.prx`, `libSceFios2.prx`, `icon0.png`, `param.sfo` |
| 6 | Package | `PkgTool pkg_build` | 6,619,136 bytes; `icon0.png` is 512x512 |
| 7 | Gate | `check-pkg.py` | 17/17 on a clean build |
| 8 | Host | preview build, `test/` | both build and pass from clean |

The two bundled modules are byte-identical to the copies in the toolchain
(`libc.prx` 148bcefa..., `libSceFios2.prx` b4ba9178...), so nothing stale is
being shipped alongside a newer system library.

A clean build - `make clean` then `make VIS_PLATE_FX=1 handover` - takes **17.1
seconds** on this machine and passes every gate inside that time. The build id is
stable across it: the same tree produced `v1.43-4958356e737f` both before and
after the clean.

## The gates, under stress

A gate that has never failed is a claim, not a check. Each of these was made to
fail on purpose and then repaired:

| Damage | Result |
|--------|--------|
| `touch src/main.c` (source newer than the package) | 16/17 - "eboot.bin is not older than the source it claims" |
| `truncate -s 1000 eboot.bin` | 15/17 - source hash and build id both wrong |
| `rm sce_sys/icon0.png` | 16/17 - "icon0.png exists (the XMB tile)" |

## What the sweep found, and what was fixed

**`make VIS_PLATE_FX=0` built with the effects in.** make treats any non-empty
value as true, and `0` is not empty, so `$(if $(VIS_PLATE_FX),...)` turned the
flag on for both `1` and `0`. Worse, the flag signature stored the derived flag
(`-DVIS_PLATE_FX`) rather than the value, so the two configurations produced the
same signature and neither forced a rebuild. Fixed: only `1` turns it on, and the
signature now stores the raw value.

Verified after the fix, from clean both times: `VIS_PLATE_FX=0` gives
`plate effects OUT`, 3,058,720 bytes, eboot 8f391295...; `VIS_PLATE_FX=1` gives
`plate effects IN`, 3,058,736 bytes, eboot 20faa89e... Two different binaries,
and the build says which one it made.

## Two things the chain cannot do, stated so nobody expects them

- **A package is not reproducible.** Same tree, same eboot, two builds, same
  size, different MD5 - `create-gp4` stamps `volume_ts` and PkgTool stamps
  `c_date` from the clock. An MD5 names a build. `BUILD_SRC` names the source.
- **The build id does not name the configuration.** Two builds of the same tree
  with different flags carry the same id, because `check-pkg.py` can only
  recompute a hash of the source - it cannot know how a package was built. The
  `.flags` stamp is what makes the right objects get rebuilt; the id is not
  evidence of which flags were used. The delivered package is the
  `VIS_PLATE_FX=1` build, and the manifest says so.

## One dependency worth knowing about

The eboot imports `libScePigletv2VSH` and `libScePrecompiledShaders` even though
no GPU code runs unless `VIS_GPU_TAKEOVER` is defined: `src/gpu_vis.c` references
EGL and GL unconditionally, so the linker keeps the imports. The console resolves
them - BREW00102 and BREW00093 both loaded Piglet - but they are a startup
requirement for code that never executes. Compiling that file out when the flag is
off would remove them; it was not done here because it changes the source set the
id covers, for no measured gain.
