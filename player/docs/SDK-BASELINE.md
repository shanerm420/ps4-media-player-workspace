# SDK baseline — the standard a licensed package meets, and where we stand

2026-11-28. The owner asked for a standard to prove the build against: "test it
against what is known about Sony's own software development kit … until they are
both equal, within what we're actually allowed to do."

This page is that standard. It is built **only** from public sources and from our
own artifacts. It contains no Sony SDK material of any kind — see §1, which is the
part that decides what "equal" is even allowed to mean.

## 1. What sources a standard like this may use

| Source | Status | Used here |
|---|---|---|
| Sony's official PS4 SDK documentation | **not public.** Anything presented as a quote from it is leaked, or invented | **never** |
| Sony public statements about the platform (hardware talks, system software notes) | public | architecture only, no API detail |
| Community documentation of retail behavior — psdevwiki, the fpPS4 wiki, OpenOrbis docs | public, derived from firmware and retail packages | yes, cited per row |
| Observed retail packages (structure and metadata) | **not used**: no retail package was downloaded, extracted or stored | no |
| Our own package, read byte by byte | ours | yes |

So this is a **proxy standard**, and it must be described as one. It says: *this is
what a licensed build is publicly known to produce.* It cannot say *this is what
Sony's SDK requires*, because that document is not available to us and must not be.

The three things that can never be equal are in §4. Naming them is what keeps the
rest of the table honest: a row marked MATCH means "matches what a licensed build
publicly produces", not "Sony certified this".

## 2. The conformance matrix

Evidence is our shipped package `files/Ultimate-Media-Player-v160.pkg`
(`36174bf8ec4776a099016ecba3e3a777`), its `param.sfo`, and the build that made them.

| # | Requirement | Source | Ours, measured | Verdict |
|---|---|---|---|---|
| 1 | Content id is 36 chars, `SSSSSS-XXXXXXXXX_00-LABEL`, and chars 7-15 equal `TITLE_ID` | psdevwiki Content ID; fpPS4 wiki §3.1 | `IV0000-BREM00001_00-ULTIMATEMEDIA000`, 36 chars; chars 7-15 = `BREM00001` = `TITLE_ID` | **MATCH** |
| 2 | `param.sfo` sits at `sce_sys/` root, not nested | OpenOrbis, Building Homebrew | `sce_sys/param.sfo`, 600 bytes, 13 entries | **MATCH** |
| 3 | `CATEGORY` = `gd` (game digital application) | psdevwiki; OpenOrbis sample | SFO entry reads `gd`, type UTF-8, max 4 | **MATCH** |
| 4 | `icon0.png` is 512×512, 24-bit, no alpha | OpenOrbis, Building Homebrew | 512×512, bit depth 8, color type 2 (RGB, no alpha) | **MATCH** |
| 5 | `sce_module/libc.prx` and `libSceFios2.prx` ship inside the package | project record §9; loader kills the process without them | both present, 52,800 and 52,816 bytes | **MATCH** |
| 6 | `APP_TYPE` 1, `ATTRIBUTE` 2, `PARENTAL_LEVEL` 1, `DEV_FLAG` 0 | OpenOrbis sample values | identical values written by the Makefile | **MATCH** |
| 7 | `sce_sys/about/right.sprx` present | every bootable package carries one | present, 102,864 bytes, built by our own toolchain | **MATCH in shape, not in origin** — ours is not a Sony binary |
| 8 | `eboot.bin` is a SELF signed by Sony's key | community; the console verifies it | fake-signed SELF | **CANNOT MATCH** (§4) |
| 9 | Package header carries Sony's signature and `FINALIZED` | retail anatomy | fake keyset, `FINALIZED` clear, debug RIF, passcode 32 zeros | **DIFFERS BY DESIGN** — this is what a fake package is |
| 10 | `FORMAT` = `obs` | fpPS4 wiki: "must equal obs"; every retail sfo carries it | **absent.** Our 13 entries are the 13 the Makefile writes; `sfo_new` adds nothing | **UNKNOWN** — see §3.1 |
| 11 | `PUBTOOLINFO` (with `sdk_ver`) and `PUBTOOLVER` | retail sfos; written by Sony's publishing tool | **absent, deliberately** | **MUST NOT BE ADDED** (§4) |
| 12 | `SYSTEM_VER` = minimum firmware | retail sets a floor, e.g. `05010000` | `0` — no minimum | **DIFFERS, deliberate** — homebrew targets the console in front of us |
| 13 | `playgo-*`, `trophy/`, `pronunciation.xml` | Store delivery features | absent | **NOT APPLICABLE** — those serve a storefront this app is not in |
| 14 | Audio through `sceAudioOutOpen`, S16 stereo, port MAIN | platform API; our own code | `sceAudioOutOpen(uid, MAIN, 0, grain, rate, S16_STEREO)`, grain 256 on retry, tries the signed-in user then the system user id | **UNPROVEN** — no console run has opened it |
| 15 | User data lives in save data / app data so the system can back it up | retail practice | `/data/ultimate-ps4-media-player/` — plain files | **DIFFERS, deliberate** — homebrew convention; our config is not system-backed-up |
| 16 | Circle backs out and never quits; the system owns quit | platform convention, observable in retail apps | hard rule 3 in `AGENTS.md` | **DECIDED, not verified on console** |
| 17 | App yields to the system UI rather than fighting it | platform convention | reads `sceSystemServiceGetStatus`, calls `sceGnmSubmitDone` while the system UI is over us | **IMPLEMENTED, not verified on console** |

Counted, not estimated: **seven** rows are measured and match. Three differ by our own
choice (9, 12, 15), two are implemented but never run (16, 17), one is an open
unknown (10), one cannot be closed (8), one must never be closed (11), and one does
not apply to a locally installed app (13).

## 3. The gaps that could be closed

### 3.1 `FORMAT` is missing from our `param.sfo`

Every retail sfo carries `FORMAT = obs`; the fpPS4 wiki lists it as required for all
categories. Ours has the 13 keys the Makefile sets and nothing else. The OpenOrbis
sample never sets it either, which is why thousands of homebrew packages are in the
same position — but "everyone else does it" is not a measurement.

It is one line to add:

```
sfo_setentry sce_sys/param.sfo FORMAT --type Utf8 --maxsize 4 --value obs
```

**We are not adding it before the first console run, on purpose.** The absence is now
a named, isolated variable, and the next trip answers it for free: if v160 installs
and runs, a missing `FORMAT` is not fatal on 12.52; if it refuses to install, we have
the first suspect with its fix already written. Changing it now would spend that
observation for a line of metadata nobody has shown matters.

### 3.2 Everything else either cannot be closed or should not be

`SYSTEM_VER`, the data path and the passcode are deliberate. The rest is §4.

## 4. The four things that can never be equal

This is the boundary the owner asked to stay inside, written down so no future round
mistakes convergence for completeness.

1. **The signature.** A retail package is signed with Sony's RSA key. Ours is signed
   with a fake keyset and HEN patches the check. Closing this means possessing Sony's
   private key: not a boundary we may approach, and not one that exists to be tested.
2. **The entitlement.** A retail install carries a real RIF from the store. Ours is a
   debug RIF. Producing a real one means a real purchase identity.
3. **`PUBTOOLINFO` / `PUBTOOLVER`.** These record the SDK version Sony's publishing
   tool used. We do not have that SDK and never ran it. Writing a plausible
   `sdk_ver` into our sfo would be forging a provenance claim — the exact class of
   lie this project has spent two days removing from its own documents. Absent is
   the honest state, and it must stay absent.
4. **The module set.** Retail apps ship Sony's own modules. Ours ships `libc.prx` and
   `libSceFios2.prx` from the open toolchain. Copying retail modules in would be
   shipping Sony binaries.

A fifth is worth stating because it looks like a gap and is not: our app has no
service id, no store page and no trophies. It is not a licensed product, is not
pretending to be one, and its fake `IV0000` service prefix is the standard homebrew
convention for exactly that reason.

## 5. What "equal" can therefore mean

Three different claims, and only the first two are ours to make:

- **Equal in structure** — the package is the same three-layer format, the metadata
  is the same shape, the icon and modules satisfy the same documented rules. **This
  is measured above, and it holds.**
- **Equal in behavior** — the app does the things a licensed media app does: opens
  audio through the platform API, yields to system UI, backs out instead of quitting.
  **Implemented; unproven until it runs.**
- **Equal in provenance** — signed, entitled, published by Sony's toolchain.
  **Never.** Reaching for it is out of bounds, not merely out of reach.

So the standard this project can hold itself to is: *structurally a licensed package,
behaviorally a well-mannered console app, and honest about the two things it is not.*
That is a standard that can be failed, which is what makes it worth having.

## 6. How the standard gets tested

| Row | Test | Where |
|---|---|---|
| 1-7, 10-13 | read out of `param.sfo`, the icon and the package, and compared | this machine, done above |
| 8, 9 | `check-pkg.py` verifies the fake-signing recipe and the header flags, and since 2026-11-29 also the icon's bit depth, `right.sprx`, the container arithmetic, every hash and signature `PkgTool.Core pkg_validate` wrote, and the debug RIF plus the license entries GoldHEN's fake verification launches on, and rejects the test-kit icon hash every v161-v183 package shipped | this machine, 27/27 |
| 14-17 | the console: does it install, does it play sound, does Circle back out, does the system UI come over it | one run, v160 |
| 3.1 | a failed install versus a successful one | the same run |

The next console trip is therefore not only "does the player work": it is the test of
rows 14-17 and of §3.1, each with a named result either way.
