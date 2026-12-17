# Known-good packages — the rollback register

**Newest first. Entries are never deleted** — a superseded package moves down the
table, because the point of the register is that the chain can be walked.

## Promoted entries

*None yet.* The table is empty on purpose.

No build currently qualifies: promotion needs a row in `docs/HARDWARE-TESTS.md`
at *verified on hardware*, and the newest build with any console evidence is
**v160's predecessors**. The current chain is **v203 → v202 → v194** (corrected
2026-12-02; this line still named v189 → v188 → v187 after v203 shipped, which is
the drift `MANIFEST.md` §6 warns about), and every one of those is **built, not
run** — a gate and a host render are not a hardware row.

| version | file | bytes | MD5 | SHA-256 | build id | gate | console | test row |
|---|---|---|---|---|---|---|---|---|
| — | — | — | — | — | — | — | — | — |

## Archived, not promoted

These are the packages this copy holds, newest first. They are candidates for
promotion, not fallbacks: none has a hardware row.

| version | file | bytes | MD5 | SHA-256 | build id |
|---|---|---|---|---|---|
| v160 | `Ultimate-Media-Player-v160.pkg` | 6,619,136 | `36174bf8ec4776a099016ecba3e3a777` | — | `v1.60-75adfe712795` |
| v159 | `Ultimate-Media-Player-v159.pkg` | 6,619,136 | `cfd90b61d45166164e1b351aa414f78e` | — | `v1.59-fb45c2c4b025` |
| v158 | `Ultimate-Media-Player-v158.pkg` | 6,619,136 | `77399e3382797d392fa6bebf3e9a0453` | — | `v1.58-8718c9bde757` |
| v157 | `Ultimate-Media-Player-v157.pkg` | 6,619,136 | `ffa271980ac4b6ed8bc4e6c3b2197eab` | — | `v1.57-b677793957ba` |
| v153 | `Ultimate-Media-Player-v153.pkg` | 6,619,136 | `7b4ec619a4c8297e78d24412acbf5e5d` | `b6eea1bb14a4139db3c4455323d8f12aebaa53c3b29fa077a3de3978b7392e10` | `v1.53-0229caa0377f` |
| v152 | `Ultimate-Media-Player-v152.pkg` | 6,619,136 | `02d1030782776e445eadb8863f3ed7d4` | `c3da0587e87bde43a0a7c9aed401e9bd55fc42fedb44b108972d8eaef9443eed` | `v1.52-2d805da5aec9` |

v150 (`424cb1707d3d82d153f690e80e8d2df3`) and v151
(`8c890dc5ee1da3949ab05ffbc4968250`) are named in `docs/LEDGER.md`; their files
are not in this copy.

**The rollback for the next install is v194** (`82fa938520b03d022d74655fe75bdb24`,
named as the rollback in `MANIFEST.md` §2). v203 is the build under test, not the
fallback; a register that names its own candidate as the way back is not a
register.

## Published, and what its digests are

Release `v1.0.0` (2026-11-24) carries
`IV0000-BREM00001_00-ULTIMATEMEDIA000.pkg`, 6,619,136 bytes, MD5
`fb2189115fdb683cd52b3148d77562c2`, SHA-256
`482d214c92c66784107675eed09b759f88c7a97ef7e8f294766e4dcc80530f59`, both read
from the asset and confirmed against the archived copy of the same bytes
(`MANIFEST.md` §2). It is the package a stranger can install today. It has **no
hardware row in this register**, so it is not a promoted entry either — it is
simply the public baseline.

## What a promotion has to carry

- the archived file is the gated file, same MD5;
- a `docs/HARDWARE-TESTS.md` row at *verified on hardware*, with the model
  number, firmware, GoldHEN version and the checks tried;
- the previous entry still archived and named as the fallback;
- the row written here in the same turn, with the date.
