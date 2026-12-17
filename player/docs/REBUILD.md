# Rebuild — from nothing to a package, and what proves it

Written 2026-11-27. The contract: **a person with this repository and no memory of
this conversation can reach a gated package, a rendered frame and a green check,
and can prove the package came from that source.**

Two different promises live here and they must not be confused, because this
project has already measured that one of them is impossible:

| promise | status here |
|---|---|
| **Reproducible** — same source, same inputs, byte-identical package | **Not achievable, measured.** `create-gp4` stamps `volume_ts` and PkgTool stamps `PUBTOOLINFO c_date` from the clock, so identical source gives a new MD5 (measured 2026-11-25, v136). |
| **Provable provenance** — the package can be shown to come from that source | **Achieved.** The binary carries `BUILD_ID` = `v<version>-<source hash>`, and `tools/check-pkg.py` reads it back out of the shipped `eboot.bin`. |

The fallback is the documented one for builds that cannot be bit-identical: record
the artefact digest, the source revision, the build recipe, the dependency
closure and the builder, and check the artefact against it. The shape of that
record is what SLSA calls provenance; this project's version of it is four lines
long and is written by `make check` and `tools/status.py`.

**Rule that follows, and is already law:** an MD5 names a build, never a source
state. `BUILD_ID` proves the source.

---

## 1. What a rebuild must pin

Five things, and the fourth is the one people forget.

1. **Source** — the tree's content, hashed. `tools/buildstamp.py` hashes it into
   `BUILD_SRC`, compiled into `main.c` as `BUILD_ID`.
2. **Recipe** — the exact command, including the variables that change behaviour:
   `VIS_PLATE_FX`, the font atlas flag, `PKG_LD`. The build stamps these into
   `build/.flags` and rebuilds when they move.
3. **Toolchain** — OpenOrbis at `$OO_PS4_TOOLCHAIN`, clang 18 from
   `$HOME/.cache/ps4-toolchain/cc/bin`, `ld.lld`, `create-fself`, `create-gp4`,
   `PkgTool.Core`. The compiler cache can be wiped between sessions;
   `$HOME/openorbis` and `$HOME/hostdeps` survive.
4. **Environment** — `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` (or PkgTool dies
   looking for ICU) and a `libssl.so.1.1` on `PKG_LD` (or `pkg_build` says no
   usable libssl). Both are in the `Makefile` with the reason beside them.
5. **Dependencies** — `third_party/minimp3.h` and the generated
   `src/font_inter.h`, fetched by `sh tools/fetch-deps.sh` and pinned there.

## 2. From nothing, in order

```sh
# 1. toolchain (2-4 min; skip if $HOME/openorbis exists)
bash ~/bootstrap-toolchain.sh

# 2. dependencies: minimp3 header + the Inter atlas
make deps

# 3. host preview and the gate
make -C preview build/preview CFLAGS="-O2 -std=c11 -Wall -Wextra"
make status && make check

# 4. the package
OO_PS4_TOOLCHAIN=$HOME/openorbis/PS4Toolchain \
PATH=$HOME/.cache/ps4-toolchain/cc/bin:$PATH \
make PKG_LD=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu

# 5. the screen, for a pixel check
SDL_VIDEODRIVER=dummy \
LD_LIBRARY_PATH=$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu:$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu/pulseaudio \
./preview/build/preview one 1 0 1920 1080     # writes one-shot.bmp
```

`make` runs `check` first and refuses to package on a red gate — that is rule R23,
and it exists because a human once had to remember it and did not (BREW00102,
CE-33481-9).

## 3. The four facts a rebuild is checked against

After step 4, all four exist and none of them is a promise:

| fact | where it comes from | what it proves |
|---|---|---|
| gate output | `make check` | the tree is internally consistent |
| `BUILD_ID` | `python3 tools/check-pkg.py .` | the package came from this source |
| package digest | `md5sum Ultimate-Media-Player-vNNN.pkg` | which build it is, for the archive |
| `one-shot.bmp` MD5 | step 5 | the pixels came from this code |

`make status` writes all four into `files/STATUS.html`, and `make check` fails if
that file is older than `MANIFEST.md` or `AGENTS.md` — so a stale status board is
a failed build, not a cosmetic problem.

## 4. What is not covered by this contract

- **The console.** No step here runs on hardware. A gated package is a package
  nobody has run; that is `docs/skills/hardware-test-log.md`'s whole subject, and
  `docs/HARDWARE-TESTS.md` is where the rows go.
- **Bit-identical output.** See the table at the top. Anyone who needs to
  reproduce a *specific* package byte for byte cannot, and should reproduce the
  source and compare `BUILD_ID` instead.
- **A different machine.** The compiler cache is per-session and may be missing;
  `bootstrap-toolchain.sh` is the repair. Nix or a container would pin this
  harder, and nothing here has needed it yet.

## Where this hands off

- **From:** `ps4-pkg-build` — this page is the pin list that playbook assumes.
- **To:** `ps4-console-loop` — the next thing that happens to the package is the
  console, and until then the only honest word is "built".
- **The join:** a rebuild that cannot be proved from its own artefacts is a
  rebuild nobody can check, and "it builds on my machine" is the same claim as
  "it works" with less evidence.
- **Stop:** the four facts match and the gate is green. Then stop rebuilding and
  go run it.
