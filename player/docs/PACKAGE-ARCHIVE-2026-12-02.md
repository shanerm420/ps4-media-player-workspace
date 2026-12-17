# Package and workspace archive — 2026-12-02

The workspace was too large to save. This page is the record of what was removed,
why, and what proves each item can come back. Nothing here was a judgement about
quality: a superseded build is still a build, and an old frame is still evidence.
The only question asked of each item was **is there another copy, or a command
that makes one**.

## Removed

| path | size | why | recovered by |
|---|---|---|---|
| `rebuild/out/*.bmp` (135 files) | 334 MB | host screen frames from earlier audits; the audit pages keep their findings | `rebuild/build/host_shot 1920 1080 <dir>` — proved this turn: it wrote 45 frames / 268 MB into a temp directory before the deletion |
| `preview/audit/raw/*.bmp` (63 files) | 94 MB | raw renders behind the audit contact sheets; no document names one | the same `host_shot` run, and the kept `preview/audit/*.png` sheets |
| `files/Ultimate-Media-Player-v195.pkg` | 6.3 MB | superseded by v196, v198, v203; the ledger row keeps its identity | rebuild from `rebuild/` at the recorded source hash; MD5 `f22d4abfdc8c4fd9393382dd45343042`, build `v1.95-8e1cb7b9d06c` |
| `files/Ultimate-Media-Player-v196.pkg` | 6.3 MB | as above | MD5 `e0fe305b3745d3cd6ba68255609854ac` |
| `files/Ultimate-Media-Player-v198.pkg` | 6.3 MB | as above | MD5 `c90a958169cc5eb66aae8957a9a45b06` |
| `gpu-proof/PS4GL_GNM/build/{bloom,cube,selftest,vis}/IV*.pkg` (4 files) | 25 MB | byte-identical duplicates of the four kept lab packages | `gpu-proof/packages/PS4GL-{Bloom,Cube,Selftest,Vis}.pkg`, same MD5s (`8704a0de…`, `31c2a2af…`, `61cf173b…`, `af9331f0…`) |

Total removed: **~465 MB**.

## Kept, deliberately

| path | why |
|---|---|
| `files/Ultimate-Media-Player-v203.pkg`, the workspace root copy and `rebuild/IV0000-BREM00001_00-ULTIMATEMEDIA000.pkg` | the current build, in the three places that matter: the release archive, the root package gate, and the build output. All three MD5 `08a16dfeb5ff765c467a10abf02c1fc0` |
| `files/Ultimate-Media-Player-v194.pkg` and the root copy | the rollback named in `MANIFEST.md` §2 — and it is **not** in the packages tarball, which stops at v191 |
| `probe-bgm/IV0000-BREW00204…pkg`, `…BREW00206…pkg` | the only copies of the two probes |
| `gpu-proof/packages/*.pkg` (4) | the only copies of the GPU lab packages |
| `rest/P-02-REST-PACKAGES.tar` | 358 MB, and the only surviving copies of 56 builds from v122 to v191. Deleting it would delete history that no other file holds |
| `rest/P-02-REST-EVIDENCE.tar` | 329 KB of console logs this desk never had |
| `incoming2/ps4-project-2026-11-30.tar.gz` | 7.5 MB snapshot of a different layout; kept as the record of it |
| `_scratch/coldstart/` | 13 MB older tree that `tools/coldstart.sh` runs against |
| `files/design/comps/`, `files/design/targets/` | the eighteen approved comps and the 44 gate-B target stills |

## Effect, measured

Workspace **1.20 GB → 695 MB**; `incoming2` 501 → 125 MB, `preview` 211 → 117 MB.

## Verification after the deletion

- `make check` **exit 0** (mutation 12/13 caught + 1 n/a).
- `check-visuals` **22 registered / 15 rebuilt / 0 problems**.
- `tools/check-pkg.py .` reports **25 passed, 2 failed**: `eboot.bin carries this source's hash (4def7dbe669c)` and `the build id names version and source`. Both are the **expected staleness** of the root artefacts after `rebuild/look.c` was changed this session — the package is v203 and the source has moved past it. Not a result of this cleanup, and not hidden: the next package rebuild clears them.

## A record defect noticed while cleaning

`docs/LEDGER.md` carries the same cleanup row twice (the 2026-12-02 "Full sweep
after the package" row appears at two consecutive line numbers with identical
text). The ledger is append-only and is not rewritten, so it is noted here rather
than edited: it is a duplicated row, not two attempts.
