# Cold start: what a stranger actually hits

Measured 2026-11-29 by extracting the committed tree into an empty directory and
following the commands the tree itself gives. Reproduce it with
`sh tools/coldstart.sh` (or `make coldstart`).

Two passes were needed. The first found the project did not build from a fresh
checkout at all; the second found that even the fixed tree cannot run the *full*
gate, for a reason that is deliberate rather than accidental.

## The walls, in the order a newcomer meets them

| # | step | what happened | cause | outcome |
|---|---|---|---|---|
| 1 | `make check` | `sh: cannot open test/stamp_test.sh` | `test/` was never committed - the gate's own first step lived outside version control | **fixed**: `test/` is committed |
| 2 | `make deps` | `checksum mismatch for .../minimp3/master/minimp3.h` | the fetch pinned a hash but pointed at `master`; upstream moved, so the hash no longer matched anything at that URL | **fixed**: both dependencies pinned to commit SHAs |
| 3 | `make check` | `files/STATUS.html exists (make status)` | the gate treats a missing status board as staleness; a cold tree has never generated one | **fixed by ordering**: `make status` is now a documented first step and a `coldstart` step |
| 4 | `make check` | `R1 is measured but nothing it cites can be reached from this archive` | the gate reaches into the console-log and package archive, which is deliberately not in version control (gigabytes, and Sony material in places) | **split, not weakened**: `make check-self` is the tier that needs only the tree; the full gate still requires the archive |
| 5a | `make status` | board landed in the folder **above** the project | `status.py` assumed the project always sits inside an archive folder, so a clone wrote its board into whatever directory it was cloned into | **fixed**: the location is resolved by evidence (a parent `HISTORY.md` means archive, otherwise the project's own `files/`) |
| 5b | `make -C rebuild host` | `fatal error: stb_image.h: No such file or directory` | `third_party/` had **zero tracked files** - the headers existed only on the maker's desk, and no earlier step compiled anything | **fixed**: the three public-domain sources are committed, and the cold start now compiles instead of only gating |
| 5 | `make` in `rebuild/` | `sce_module/ is empty - the loader kills the app before main()` | `libc.prx` and `libSceFios2.prx` are Sony runtime modules; rule 2 forbids committing SDK material | **by design**, documented below |

The fourth wall also produced a **false green** worth naming: the first cold-start run reported
`make check` passing while the board it was checking sat one directory above the
extracted tree. It passed because the extraction happened to recreate the archive
layout. The test now asserts where the board landed, not merely that a board exists
somewhere, which is the difference between measuring the tree and measuring the
desk it was built on.

After the fixes, a clean tree runs `make deps`, `make status`, `make check-self` and
a host build in about two minutes, and stops at the same Sony step a working tree
does. The host build needs SDL2 and its development headers; without them that step
reports a missing `SDL.h` and the rest of the walk is unaffected.

## Two tiers of gate, stated rather than implied

- **`make check-self`** - preflight, layout, contrast, links, refs, passports,
  skills, manifest. Needs nothing but the tree, so a clone or an archived copy can
  run it. This is what a cold start asserts.
- **`make check`** - all of the above plus the checks that reach into the evidence
  archive. Green in the working tree, impossible to run in a bare clone, and the
  failure message says why.

That split is the honest shape of this project's verification: some claims are
checkable from the code alone, and some are only checkable against a corpus of
console evidence that lives outside it.

## Prerequisites, and which of them are not free

| what | needed for | where it comes from |
|---|---|---|
| clang 18 + lld 18 + llvm-tools | the compiler cache | `sh tools/bootstrap-toolchain.sh` (no root; verified on Ubuntu 24.04) |
| OpenOrbis PS4Toolchain | the console build | the OpenOrbis release archive; several hundred MB, not in this repository |
| SDL2 and its headers | the host build and the preview | the distro package manager |
| `libc.prx`, `libSceFios2.prx`, `right.sprx` | a package that the loader will start | copied from a package that already launches; Sony material, never committed |
| Python 3 | every checker | the distro |
| Pillow (`PIL`) | `make verify`, which renders every screen; `make deps` | the distro, or `python3 -m pip install --user pillow`. Undeclared until 2026-11-30, when a bare host failed rung 6 of the build ladder with `ModuleNotFoundError: No module named 'PIL'` |

The first three are obtainable by anyone. The fourth is the one that cannot be
shipped, and it is the reason this project can be built by its owner and not
redistributed as a working package.

## What a newcomer must supply, and where it comes from

The package needs three runtime files that never enter this repository:

- `rebuild/sce_module/libc.prx`
- `rebuild/sce_module/libSceFios2.prx`
- `rebuild/sce_sys/about/right.sprx`

They come from a package that already launches on the console. `AGENTS.md`
records the consequence: without them the loader kills the process before
`main()`, the log is empty, and the error is `CE-34878-0`. A person who owns the
console and one working package can copy them out; a person who does not cannot
produce a package, and no amount of documentation changes that.

`rebuild/sce_sys/icon0.png` is generated, not secret: `tools/make-icon.py` builds
it from the project's own art.

## The sequence that now works

```sh
git clone <repo> && cd ps4-media-player
make deps                     # minimp3.h + font_inter.h, both hash-pinned
make status                   # the gate wants a board to compare against
make check-self               # everything a bare tree can verify
make -C rebuild host          # prove it compiles (needs SDL2)
cp <working-package>/sce_module/libc.prx \
   <working-package>/sce_module/libSceFios2.prx rebuild/sce_module/
cp <working-package>/sce_sys/about/right.sprx rebuild/sce_sys/about/
python3 tools/make-icon.py     # if icon0.png is absent
OO_PS4_TOOLCHAIN=$HOME/openorbis/PS4Toolchain \
PATH=$HOME/.cache/ps4-toolchain/cc/bin:$PATH \
make -C rebuild PKG_LD=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu
```

The last command prints the build id (`v<version>-<source hash>`); that id, not
the package MD5, is what proves the source. Record it with
`python3 tools/passport.py --emit <version>`.

## What this test falsified

The generational review predicted "the first rebuild by someone who has not read
this conversation will fail at packaging, not rendering". Measured: it failed
*earlier* - at the gate's first line, at the dependency fetch, and at the status
ordering - and only then at packaging. Directionally right, specifically wrong;
both parts are recorded in `docs/GENERATIONS.md`.

Two findings belong to the eight-year horizon rather than the three-year one. The
dependency fetch had already rotted, and nothing in the tree noticed because no
check fetched anything. And the evidence archive turned out to be load-bearing for
the gate while living outside the tree - the single largest thing a future
maintainer would not have.
