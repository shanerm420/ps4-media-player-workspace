# HYPNOTIC as the yardstick — licence, observation sheet, comparison

`github.com/viktor23423512/HYPNOTIC` · PS4 homebrew music player and visualizer
by **viktor23423512** · latest release **0.84** (also listed on Brewology).
Read 2026-11-27 from its public README and repository page. **Nothing here was
decompiled, extracted, run or copied.**

**Held in this workspace:** `files/hypnotic/` contains the release package
(`files/HYPNOTIC-0.84.pkg`, SHA-256 verified against the release's own
`SHA256SUMS.txt`), the matching 0.84 source zip (also verified), the release
list and its notes, and the unpacked source. `files/hypnotic/INDEX.md` is the
index: hashes, the author's install and control instructions, and the renderer
finding in §6 below.

## 1. Licence — resolved, and it was not "unknown"

The repository states **GPL-3.0**: the page header reads `License: GPL-3.0
license`, there is a `LICENSE` file at the top level, a `LICENSES/` directory
with separate third-party notices, and the README says *"The 0.84 development
source is published under GPLv3, with separate third-party notices."*

What that means for us, plainly:

- **We may read it. We may not take code from it.** GPLv3 is strong copyleft: if
  we copied any part into our player and shipped it, our whole player would have
  to be GPLv3 — including every look, every asset, and the terms of the package.
  That is not a trade we want for one engine.
- **Its presets are a second, worse problem.** Its README advertises *"130
  curated MilkDrop presets"* plus `.milk` import, and its own preview clips are
  described as *"Short desktop projectM previews of included MilkDrop presets."*
  The projectM core is LGPL v2.1, but the preset packs themselves state that
  presets were *"in almost all cases, not released under any specific license"*
  — so the bundle HYPNOTIC ships may carry copyright the GPL cannot grant. That
  is its author's risk, not ours, but it settles the question: **no preset, no
  texture, no shader, no code from that package enters ours.**
- Its own README notes *"The libjbc dependency is omitted pending license
  clarification"* and *"a clean-checkout build is not yet validated"* — so even
  the published source is not a complete, buildable artefact. Another reason it
  is a yardstick and not a supplier.
- **Observation is not a licence question.** Running someone's program and
  writing down what it did on my own console, and reporting the number, is what
  reviewers do; it copies nothing.

Our rule, recorded in `docs/SOURCES.md`: observe and log only; no decompilation,
no asset or preset extraction, no redistribution of its package, and its
techniques enter our looks as knowledge, written by us.

## 2. What it claims, from its own README

| Item | Claim |
|---|---|
| Renderer | MilkDrop-compatible presets; its previews are desktop **projectM** renders of the presets it bundles (inference: a projectM-class engine, not confirmed by reading its code) |
| Content | 10 built-in visualizers + 130 curated MilkDrop presets; extra `.milk` files importable *"with compatibility limits"* |
| Resolution | 1080p default |
| Performance | *"Performance varies by preset; complex effects can run below 60 FPS"* — its own words, no number |
| Requirements | homebrew-enabled PS4 with a PKG installer; *"compatibility with older firmware/GoldHEN versions is unverified"* |
| HUD | none documented; visualizer browser + `L3` pins a HUD — whether that HUD shows fps is unknown until we see it |
| Source | GPLv3, 0.84 snapshot, build not validated |

That "can run below 60 FPS" line is the useful part: **the author is telling us
the console's real limit is inside the preset set, not above it.** Our sweep
exists to say where.

## 3. The ten-minute observation sheet

Fill this in once, after the sweep, on the same console in the same session.
Print it or copy it into the console log sheet.

**Session block — fill before launching anything**

| Field | Value |
|---|---|
| Date and local time | |
| Console model (base / Slim / Pro) | |
| Firmware version | |
| GoldHEN version | |
| Video output setting (1080p / 2160p / automatic) | |
| HDR on or off | |
| Sweep package MD5 run in this session | `7a0c7f20e351a1d725b4e420522c80bd` |
| HYPNOTIC version and package filename | |
| HYPNOTIC package MD5 | |
| fps method used (see below) | |

**fps method — pick one and say which**

1. If HYPNOTIC shows an fps readout: *readout*, and say where on screen.
2. Else if GoldHEN's FPS counter can be enabled: *GoldHEN counter*, and its
   version.
3. Else: *watching*, and the phone's slow-motion clip rate (e.g. 240 fps) plus
   how many distinct frames you counted in ten seconds.

A number obtained by watching is an **observation**, not an instrumented
measurement, and is labelled that way in the report. Never mix methods within a
column.

**Preset block — one row per preset, ten seconds each, music playing**

Pick the rows from the browser by name; if a name does not exist, write the
nearest one you used. "Holds" means it stayed smooth for the whole ten seconds,
not that it started smooth.

| Row | Preset (exact name) | Class | fps / method | Holds 60? | Holds 30? | Stutters? | Visible resolution drop? | Notes (tearing, stalls, audio dropouts) |
|---|---|---|---|---|---|---|---|---|
| 1 | (lightest feedback preset you can find) | light | | | | | | |
| 2 | | light | | | | | | |
| 3 | (a medium warp preset) | medium | | | | | | |
| 4 | | medium | | | | | | |
| 5 | (the heaviest shader/volumetric preset in the set) | heavy | | | | | | |
| 6 | | heavy | | | | | | |
| 7 | Lasershow (built-in) | built-in | | | | | | |
| 8 | Starz in Milk (built-in) | built-in | | | | | | |
| 9 | Machine Code (built-in) | built-in | | | | | | |
| 10 | one more built-in of your choice | built-in | | | | | | |

**How to read a preset's cost, without reading its code** — for the comparison
column. These are the things the sweep measures, and you can see three of them
from the sofa:

- **feedback / smear**: does the image persist and drag behind movement? That is
  a ping-pong pass per frame; the smear length is the decay.
- **warp**: does the picture swirl, zoom or ripple? That is per-pixel resampling,
  and the number of visible layers is roughly the number of passes.
- **volumetric / raymarch**: does it look like fog, clouds, a tunnel with depth,
  or smoke? That is many samples per pixel and the most expensive class there is.
- **bloom**: does light bleed past edges?
- **text/particles**: text and sprites are cheap; thousands of them are not.

Write those five words in the "Class" column next to your guess, e.g.
`medium — warp + bloom`. Guesses are expected here; they are marked as guesses.

**After the session**

1. Close HYPNOTIC. Confirm the sweep log exists: `/data/gpu-sweep.log`.
2. Send `/data/gpu-sweep.log` and this sheet. That is the whole trip.

## 4. The comparison table — template, filled once the numbers exist

For each preset row, the sweep's answer at the matching load. Numbers in the
left column come from `gpu-sweep.log` (the last step that held 60 and the last
that held 30); the right column from the sheet.

| Preset | Likely cost in sweep terms (guess) | Sweep: 60 fps holds to | Sweep: 30 fps holds to | Observed | Predicted? | Margin | Verdict |
|---|---|---|---|---|---|---|---|
| | feedback ×1, taps ×8 | | | | yes / no | | |

**Verdict vocabulary** — use these words, not adjectives:

- **predicted** — observed behaviour matches the sweep's step within one step.
- **predicted, with headroom** — the sweep says it should be fine and it is;
  the margin is stated.
- **over-predicted** — the sweep says it should hold and it does not. The sweep
  is optimistic.
- **under-predicted** — the sweep says it should not hold and it does. The sweep
  is pessimistic (usually because the real app renders at a lower internal
  resolution, or skips work when nothing moves).
- **unexplained** — no cause found. This is a finding, not a failure.

**If they disagree, the likely causes, in the order we test them** — each one is
a ten-minute test, not a rebuild:

| Cause | Smallest test that settles it |
|---|---|
| Different internal resolution | ask the preset's apparent sharpness; then re-run one sweep step at 720p and compare (the sweep already ramps 960→2560) |
| Different driver path (MilkDrop engine on GNM, not Piglet) | **Answered 2026-11-27 from its published build notes: it is OpenGNM + PSBC, not Piglet** (§6). So a preset's number and a Piglet step's number are not the same measurement, and any disagreement between them is that difference before it is a defect in either |
| Readback or present overhead | compare the sweep's composite test (which reads back) against its pass-chain test (which does not) |
| Precompiled vs compiled shaders | our blobs are optimised by Sony's compiler; a third-party compiler's output differs. Only measurable once we have one (see `docs/GPU-PIVOT.md` §4) |
| Memory pressure | `gde` ≈ 768 MiB against `gd` ≈ 4.5 GiB; if HYPNOTIC is `gd` and Piglet is `gde`, the two apps are not in the same memory class |
| Thermal or clock drift | the sweep's 60-second soak (owed), then run the same preset first-cold and tenth-hot |

## 5. What the answer is for

When the table is filled, the last column answers the only question that
matters for our own work: **which of our planned looks are comfortable,
marginal, or need a lower internal resolution or a Pro-only quality step.** That
decision is taken on the sweep's numbers, cross-checked against a program someone
else already shipped — not on a guess, and not on one texture quad.

## 6. Its renderer, named by its own build notes (read 2026-11-27)

Its 0.84 source ships `docs/BUILDING.md`, which states the build order plainly:
**OpenGNM → PSBC → projectM-Eval → HLSLParser → glslang**, with the shader
tooling under `tests/milkdrop_ps4/`, and its `source-dependencies.json` pins the
upstream URLs (`PS4-OpenGNM/opengnm`, `opengnm-psbc`, Khronos `glslang`).

That settles three things at once:

1. **The MilkDrop engine runs on this console through the OpenGNM stack** — the
   first-ranked fallback in `docs/GPU-PIVOT.md` — and 130 presets ship on it, so
   it is a working path and not a paper one.
2. **It compiles shaders on the PC, not on the console.** glslang and PSBC turn
   the preset's HLSL into the console's binary form before packaging, which is
   exactly the wall our Piglet path hit: no runtime compiler on retail. The
   workaround is not a cleverer driver, it is offline compilation.
3. **Its numbers cannot be subtracted from ours.** GNM against Piglet is two
   different drivers; a preset holding 60 fps says nothing about what Piglet
   would cost for the same picture. What transfers is the method, not the
   milliseconds.

The same notes also say the snapshot is not a one-command build (libjbc licence
unresolved, no toolchain binaries, no clean-checkout compile claimed), so it is
read as evidence about the stack, never rebuilt here.
