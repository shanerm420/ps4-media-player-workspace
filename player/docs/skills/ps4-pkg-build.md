---
name: ps4-pkg-build
description: Build and gate a fake-signed PS4 homebrew .pkg with the OpenOrbis toolchain (clang 18, ld.lld, create-fself, create-gp4, PkgTool.Core) and decide whether it may be installed. Use when compiling a PS4 app, packaging it, fixing a pkg build failure, or checking a package before it goes to a console.
---

# PS4 PKG build (OpenOrbis, fake-signed)

Everything below is either a command whose output was read, or a measurement on a
real package. Anything still open is in §9 and is labelled as such.

## 1. The pipeline, in order

```
src/*.c  --clang-->  build/*.o  --ld.lld + link.x + crt1.o-->  build/app.elf
         --create-fself --paid <PAID> [--authinfo <blob>]-->  eboot.bin   (SELF)
         --create-gp4 --content-id=<ID> -->  pkg.gp4
         --PkgTool.Core pkg_build -->  <CONTENT_ID>.pkg                  (CNT)
```

`sce_sys/param.sfo` is built separately by `PkgTool.Core sfo_new` + `sfo_setentry`.
`eboot.bin` starts with `4F 15 3D 1D` (SELF magic); the package starts with
`7F 43 4E 54` ("CNT").

The result is **fake-signed**: installable only on a console running HEN/GoldHEN.

## 2. Prerequisites

- **Toolchain** at `$OO_PS4_TOOLCHAIN` (here `$HOME/openorbis/PS4Toolchain`):
  `bin/linux/{PkgTool.Core, create-fself, create-gp4, readoelf}`, `include/`,
  `lib/`, `link.x`, `lib/crt1.o`.
- **libssl 1.1** for PkgTool.Core: `$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu`.
- **Compiler**: `bash ~/bootstrap-toolchain.sh` puts clang **18.1.8** and `ld.lld`
  in `~/.cache/ps4-toolchain/cc/bin`. That directory is *not* on PATH by default.
  The cache can be wiped between sessions; `$HOME/openorbis` survives.
- `python3` for the gate, and `make deps` needs `curl` + Pillow (Inter atlas, MP3
  decoder).

## 3. Build recipe (verified 2026-11-25 and again 2026-11-26)

From the project root:

```sh
bash ~/bootstrap-toolchain.sh                                  # only if clang is missing
export OO_PS4_TOOLCHAIN=$HOME/openorbis/PS4Toolchain
export PATH=$HOME/.cache/ps4-toolchain/cc/bin:$PATH
make PKG_LD=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu
```

One-liner form, which is what the handover notes use:

```sh
OO_PS4_TOOLCHAIN=$HOME/openorbis/PS4Toolchain \
PATH=$HOME/.cache/ps4-toolchain/cc/bin:$PATH \
make PKG_LD=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu
```

Success looks like: **exit 0**, `eboot.bin` written, the package built, and
`package check: 17 passed, 0 failed`. `make`'s default target depends on `check`,
so the host test suite and the doc lint run first — a red `check` produces no
package at all.

Build flags that change behaviour are stamped into `build/.flags`, so switching
one (for example `VIS_PLATE_FX=1`) recompiles; without that stamp a flag change
recompiled nothing and shipped the old configuration.

## 4. Traps that each cost a round

| Symptom | Cause | Fix |
|---|---|---|
| `PkgTool.Core` aborts: `Couldn't find a valid ICU package` | old .NET binary, no ICU | `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` (the Makefile already exports it) |
| `pkg_build` aborts: `No usable version of libssl was found` | links OpenSSL 1.1 | `PKG_LD=<dir containing libssl.so.1.1>` |
| `-isysroot` expands empty, clang looks for `/include` | `TOOLCHAIN := $(OO_PS4_TOOLCHAIN)` is read at parse time | export `OO_PS4_TOOLCHAIN` **before** make; a later `export TOOLCHAIN` is invisible to `:=` |
| `Content ID must be 36 characters long` when the id *is* 36 | `pkg_build` takes the id from `pkg.gp4`, not the command line; a stale gp4 keeps the old one | delete `pkg.gp4` (or `make clean`) after changing `TITLE_ID`/`CONTENT_ID` |
| Package **launches and dies at once**: `CE-34878-0`, and the log is empty or missing | **the package has no `/app0/sce_module`**. The loader kills an app process that cannot find `libc.prx` and `libSceFios2.prx` there (`0xa0020102`, `PRX_SCE_MODULE_LOAD_ERROR`), so `main()` never runs and nothing is logged. BREW00201 v1-v3, 2026-11-27, three trips | copy `sce_module/` from a package that has launched (the player, or any probe) and keep `$(LIBMODULES)` in the `pkg.gp4` prerequisites; the gate now fails by name on both. Source: orbis-win `FINDINGS.md`, 2026-10-06 |
| Package **installs**, and the tile launches straight into *"Cannot continue using the application. The data for the following application is corrupted."* | **not the build and not the tool: the signing recipe.** BREW00201 v1 (2026-11-27) had the player's `--paid 0x3800000000000011`, no `--authinfo`, and no `sce_sys/about/right.sprx`; every package that has actually launched here uses `--paid 0x3800000000000035`, the fixed 0x100-byte authinfo blob and `right.sprx` | copy the recipe from a package that has launched before touching a byte of it (§5); `check-pkg` passes 16/16 on the broken one, so the gate cannot see this. The tile showed the **player's** icon, which is the other tell: the packaging was copied from the wrong app |
| Package installs as **Corrupted Data** (`CE-33481-9`), then refuses to start (`CE-34544-0`) | an interrupted build left a half-written `param.sfo` (7 entries, no `TITLE`/`TITLE_ID`) and every later make kept it | write the sfo to `.tmp` and rename; make it depend on the Makefile; run the gate (§6). `make clean` after any interrupted build |
| A version bump did not reach the package (`APP_VER` still old) | `sce_sys/param.sfo:` had no prerequisites | sfo depends on the Makefile; the gate compares `APP_VER`/`VERSION` with `VERSION` |
| Packaging a package built without the icon shows a blank XMB tile and no error | `PKGFILES` is a wildcard over `sce_sys/icon0.png` | keep `icon0.png` in the tree; the gate fails when it is missing or not 512×512 |
| `make: clang++: No such file or directory` (toolchain samples) | the conda clang ships `clang`, no `clang++` | `make CCX=clang` |

## 5. Identity rules the installer actually judges

- **`CONTENT_ID`**: exactly 36 characters, `SERVICEID-PUBID-TITLEID_00-LABEL`
  (`IV0000-` + `BREM00001_00` + `-ULTIMATEMEDIA000`). Characters 7–15 must equal
  `TITLE_ID`. `TITLE_ID` is 9 characters here (`BREM00001`).
- **`param.sfo` at `sce_sys/` root**, not in `sce_sys/<TITLE_ID>/`.
- **The 13 keys the recipe writes**: `APP_TYPE`, `APP_VER`, `ATTRIBUTE`,
  `ATTRIBUTE2`, `DEV_FLAG`, `PARENTAL_LEVEL`, `CATEGORY`, `CONTENT_ID`,
  `DOWNLOAD_DATA_SIZE`, `SYSTEM_VER`, `TITLE`, `TITLE_ID`, `VERSION`.
- **`APP_VER` / `VERSION`** = the Makefile `VERSION`. The documented minimum is
  `01.00`; ours ships `1.44` unpadded and installs, but that is off-spec and is
  recorded as a risk, not a fix.
- **`SYSTEM_VER` = 0** — a high value makes install refuse with "You must update
  the system software".
- **Two recipes, and they are not interchangeable.** The player is `CATEGORY gd`,
  `ATTRIBUTE 2`, `--paid 0x3800000000000011`. Anything that touches **Piglet/GL**
  must be `CATEGORY gde` (Piglet refuses to initialise in a `gd` package: it fails
  at `eglGetDisplay` with `Out of memory!`), signed `--paid 0x3800000000000035`,
  with the fixed 0x100-byte `AUTHINFO` blob and `sce_sys/about/right.sprx` in the
  gp4, and `ATTRIBUTE 18/0`, `FORMAT obs`, `SYSTEM_VER 1020`. That second recipe is
  what BREW00093/00102/00103 use; it is reproduced in `gputest/Makefile` and
  `_scratch/gpu-test/bloom102/Makefile`. **A `gde` package built with the `gd`
  recipe installs and is then refused at launch as corrupted data.**
- **`icon0.png`**: 512×512, 24-bit, no alpha. A 32-bit icon is a known rejection.
  It must be listed in the gp4 file set or the tile comes out blank.
- **`sce_sys/about/right.sprx`** from our own toolchain; **`sce_module/`** carries
  `libc.prx` and `libSceFios2.prx`, byte-identical to the toolchain copies.

## 6. The gate: `tools/check-pkg.py`

Runs automatically after `pkg_build` and again on `make handover` (phony
`pkgcheck`). Exit 1 means the package must not be shipped. Its 19 checks; the last
two exist because three packages passed the other seventeen and could not start:

1. Makefile states `TITLE_ID` and `CONTENT_ID`
2. content id is exactly 36 characters
3. content id carries this title id (chars 7–15)
4. `param.sfo` has the keys the console needs (title, title id, content id,
   app_ver, version, category)
5. `param.sfo` has exactly the keys the Makefile writes (recipe and file cannot drift)
6. `param.sfo CONTENT_ID` matches the Makefile
7. `param.sfo TITLE_ID` matches the Makefile
8. `param.sfo TITLE` is set
9. `param.sfo APP_VER` matches `VERSION`
10. `param.sfo VERSION` matches `VERSION`
11. `PKGVER` is `VERSION` without the dot
12. `icon0.png` is a 512×512 PNG
13. package starts with `7f434e54`
14. package is not truncated (over 1 MiB)
15. `eboot.bin` carries this source's hash
16. the build id names version and source (`v1.44-<12 hex>`)
17. `eboot.bin` is not older than the source it claims
18. `sce_module/` carries `libc.prx` and `libSceFios2.prx`
19. the gp4 ships `sce_module/*` (`LIBMODULES` in the Makefile)

The gate is not decoration: every one of those was added after a package that
built fine and failed on the console.

## 7. What is reproducible, and what is not

- **`eboot.bin` is deterministic.** Two links of the same objects were `cmp`
  identical (3,005,008 B, same MD5).
- **The `.pkg` is not.** `create-gp4` stamps `volume_ts` and `PkgTool.Core`
  stamps `PUBTOOLINFO c_date` from the clock. Measured: two packagings of one
  `eboot.bin` gave MD5 `d4bcb520…` and `b39238ce…`, same size. So **an MD5 names
  a build event, never a source state**.
- What proves the source is the hash compiled in: `BUILD_SRC`, read back out of
  the shipped `eboot.bin` by the gate. The boot log then reads
  `main entered (build v1.44-<hash>)`.
- A fixed build stamp (`2026-11-24 00:00:00`, override via `SOURCE_DATE_EPOCH`)
  keeps `__DATE__`/`__TIME__` out of the binary. Quote it as
  `-DBUILD_DATE='"2026-11-24"'`; unquoted, the shell eats the quotes and the date
  becomes the integer 1991.
- The build id does **not** name the configuration: two builds of one tree with
  different flags carry the same id. `build/.flags` is what guarantees the right
  objects were rebuilt.

## 8. Package anatomy, measured on our own package

```
magic        7F 43 4E 54 "CNT"
type/flags   0x00000001  -> FINALIZED clear, i.e. fake-signed
0x0C         15          -> a constant, NOT a file count (entry_count is 14)
0x10         14          -> the only count
0x40         content id, 36 chars
0x18         entry-table offset (read it; 0x2A80 is arithmetic, not a constant)
0x404        pfs_image_count = 1
0x410/0x418  pfs offset 0x80000 / size 6,094,848
0x430        package_size 6,619,136 == file size exactly
body         0x2000 + 0x7E000 = 0x80000, where the image sits
```

The package is a wrapper around a wrapper: outer PFS holds exactly one file,
`pfs_image.dat`, and the inner PFS is the app mounted read-only at `/app0`
(`/mnt/sandbox/pfsmnt/<TITLE_ID>-app0`). A package that installs has
`body_off + body_size == pfs_off` and `package_size == file size`; a package that
fails to install usually has one of those out of step.

## 9. Install on the console

The package is fake-signed, so HEN/GoldHEN must be running.

1. FTP the `.pkg` to **`/data/pkg/`** — GoldHEN's FTP server is on port **2121**,
   switched on under GoldHEN → Server Settings.
2. On the PS4: **Settings → Debug Settings → Game → Package Installer**, source
   **Hdd [`hdd:/data/pkg/`]**, install the file. FTP only copies it; the
   installer is what installs it.
3. Launch the title from the home screen.

## 10. Verified, and not

**Verified by running it:** both recipes of §5 — the player's (`gd`) and the GPU one
(`gde`, BREW00093/00102/00103 launching and logging); the recipe in §3 (clang 18.1.8, exit 0, 17/17 gate
checks, `eboot.bin` + a 6,619,136-byte CNT package whose header parses as in §8);
the host `make check` inside the same run; the failure modes in §4, each of which
was hit and repaired; packages from this pipeline installing and running on the
owner's console (GoldHEN, 12.52), evidenced by console logs.

**Not verified, do not claim:** that a package *runs* correctly — a package that
builds is not a package that runs, and there is no console here; anything about
frame rate or visual quality; an unpadded `APP_VER`'s numeric reading; whether an
equal-or-older `APP_VER` is refused at install; the PlayGo digest boundary (the
`PlayGo Chunk hash file was not allocated enough space` failure is documented in
the tool's tracker but was never reproduced here — our 6.6 MB package is ~101
hash chunks and three orders of magnitude from it).

## 11. Conformance against what a licensed build produces (added 2026-11-28)

The owner asked for a standard to prove the package against. Full matrix:
`docs/SDK-BASELINE.md`. What changes how a package is built:

- **Name the source set.** Sony's SDK documentation is not public; anything
  presented as a quote from it is leaked or invented. Usable: community
  documentation of retail behaviour (psdevwiki, the fpPS4 wiki, OpenOrbis docs),
  Sony's public architecture statements, the console's own behaviour. Say "proxy
  standard", never "Sony requires".
- **What `sfo_new` + `sfo_setentry` actually writes** is 13 keys: `APP_TYPE,
  APP_VER, ATTRIBUTE, ATTRIBUTE2, CATEGORY, CONTENT_ID, DEV_FLAG,
  DOWNLOAD_DATA_SIZE, PARENTAL_LEVEL, SYSTEM_VER, TITLE, TITLE_ID, VERSION`.
  It does not add `FORMAT`, and the OpenOrbis sample never sets it either, while
  every retail sfo carries `FORMAT = obs`. One line closes it:
  `sfo_setentry sce_sys/param.sfo FORMAT --type Utf8 --maxsize 4 --value obs`.
  Leave it absent only to make the first install answer whether a missing
  `FORMAT` blocks 12.52 — and say so in the record, with what each result means.
- **Never write `PUBTOOLINFO` or `PUBTOOLVER`.** They record the SDK version
  Sony's tool wrote. A plausible `sdk_ver` in our sfo forges provenance.
- **Reading an sfo: `0x0204` is the string type, `0x0404` is the integer.** Backwards,
  `CATEGORY` prints as `25703` and `TITLE` as `1769237589`.
- **A clean rebuild proves the source; an MD5 never does.** 2026-11-28: `make
  clean` + full build gave an `eboot.bin` byte-identical to the shipped one
  (`78cda465…`, build id `v1.60-75adfe712795`, 0 warnings) while the `.pkg` came
  out `2c8e4c2c…` against the shipped `36174bf8…`. Quote both numbers together.
- **Four things can never be equal and must not be forced:** Sony's signature, a
  real RIF, `PUBTOOLINFO`, retail modules. A fake `IV0000` prefix, no store page
  and no trophies are what a non-licensed app is, not gaps to close.

## 12. Where this hands off

- **From:** `feature-spec` for what the package is meant to do, and the source tree that is about to be built.
- **To:** `ps4-console-loop` — a package that builds is a package nobody has run.
- **The join:** build-verified reported as working, which is the defect `hardware-test-log` exists to prevent and the reason fourteen versions had no console evidence.
- **Stop:** the gate green, or the first failing check named. Never package past a red gate.
