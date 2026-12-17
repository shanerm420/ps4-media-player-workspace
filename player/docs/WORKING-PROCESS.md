# How this work is done — the owner's three things, and the loop that serves them

Written 2026-12-03, after the owner asked what the work is for. The answer is
three things, and everything else is a detour:

> "one was the process to use AI efficiently and effectively … the second is the
> media player itself and then the third is using the same system when the media
> player is done when you finally finish these visualizations and put them into
> my media player and put it all in one package that's fucking complete and the
> third is any future projects beyond that"

## 1. The three things

| # | Thing | What it means in files |
|---|---|---|
| 1 | **The process** | this file. How the owner gets finished work out of an AI instead of more work |
| 2 | **The media player** | `rebuild/` + `src/` → **one** package, `Ultimate-Media-Player-vNNN.pkg`, with every visualization inside it |
| 3 | **Reuse** | `docs/`, `tools/` and the gates, so the next PS4 app starts from what this one learned |

Anything that is not one of those three is a detour, however interesting. **A
detour that produces a second installable package is a defect**, not a bonus:
it splits the thing the owner installs, doubles what has to be tested, and moves
the goal.

## 2. The rules that keep it from drifting (mine to keep)

1. **One deliverable at a time, named by the owner.** The player until the player
   is done. A future project starts when the owner says so, not when I get
   interested.
2. **One package per build.** `Ultimate-Media-Player-vNNN.pkg` and its MD5.
   No second title id, no "proof" package, no experiment package. If a technique
   cannot run inside the player's own package, it is **knowledge**, recorded for
   thing 3 — not something to install.
3. **Every round ends in four lines**: what changed, what it measures, what is
   still wrong, what is next. That is the whole report; no narrative.
4. **A number is a measurement on the shipping path, or it is labelled a guess.**
   Renderer changes are proved by a frame diff or a bench on `rebuild/look.c`;
   "faster" and "better" are not adjectives, they are diffs and milliseconds.
5. **Nothing is asked that the tree can answer**, and nothing is asked that the
   owner cannot answer (an aesthetic verdict, a physical act on the console, a
   permission the hard rules gate). See `docs/OPERATING-RULES.md`.
6. **No unrequested features, pages, cleanups or second passes.** A look not
   named in the request is not touched (hard rule 11). Nothing is deleted,
   renamed or renumbered without an explicit yes.
7. **A failed fix is recorded before the next attempt** (`record-before-repair`).
   Two identical failures mean the model is wrong, not the fix.

## 3. How the owner gets a finished thing out of me

One sentence is enough. The shapes that work:

- **"Fix X, in Y, until Z is true."** Names the artifact, the place and the test.
  *"Fix the DJ's arms in RAVE DJ until they read as arms at 960."*
- **"The frame is wrong here: [what you see]. It should read as [intent]."**
- **"Ship it."** Means: bump, build, gate, package, MD5, register row, done.

The shapes that produce detours, and what I owe them instead of a build:

- *"Use the new systems"*, *"expand your horizon"*, *"make it better"*,
  *"keep going"* — these are directions, not targets. My job is to turn one into a
  **named artifact and an acceptance test first**, write that down, and only then
  build. If the direction implies a second deliverable, the answer is no and the
  reason is recorded.

## 4. The ladder for "the new system"

A modern technique is adopted when it changes a number **inside the player's own
package**. In order:

1. measure what the player does now, on the shipping path;
2. make the technique run inside the player's package — same title id, same
   category, same installer;
3. prove it with a frame diff or a bench on that path;
4. only then is it the default, and the old path is recorded as the fallback.

A technique that only runs in another package is **research**. Research is
recorded for thing 3 and is never shipped as a deliverable. That is what went
wrong with BREW00202 (§7).

## 5. What done means, per artifact

- **A look** — `docs/LOOK-BRIEF.md` §6: rendered at 1920 and looked at, rendered
  at 960 and looked at, benched on the shipping renderer inside its recorded
  cost, one measured band mapped to one named element, a register row, and a
  chosen target image at both canvases.
- **The player** — one package, `tools/check-pkg.py` 27/27 from the build and
  from the root, the gates green except the ones named red in the row, and a
  console log the owner can read.
- **The project** — the same notes and gates that built the player can build the
  next app. That is thing 3, and it is paid for by writing down every measured
  fact as it is learned, not by starting a second package.

## 6. This round's correction

`files/GPU-Visualizers-BREW00202.pkg` was a second package. It is **withdrawn
from the deliverable set**: do not install it, it is not part of the player, and
the player remains the only package. The code (`src/gpu_vis.c`, `gpuvis/`) stays
in the tree as the record of what retail Piglet can do — one generic precompiled
shader, no authored GLSL — which is knowledge for thing 3 and the reason the
authored-shader route is PS4GL_GNM (`docs/GPU-PIVOT.md` §4). It is not a thing to
install.

## 8. What this round taught the process

Written after the DANCE / DANCE 2 / DANCE 3 / TESSERACT / MIRROR / RAVE DJ rounds,
because every one of these cost a whole package generation to discover.

**The gates lie in three specific ways, and each one looked like a quality
failure at first.**

1. **A gate can compare the wrong sets.** `tools/aaa-bar.py` hard-coded
   `LOOKS = 18` and summed every swept style before comparing with an
   18-row bank. Four looks added later were counted into a total that had no
   rows for them, and 22 looks read +36.4% as a category error. The fix is
   structural: the count comes from `docs/visualizers.csv`, only banked styles
   enter the total, and an unbanked look fails on its own line.
2. **A gate can fail to parse its own input.** `tools/bench-visuals.py` split
   bench lines on whitespace, so every look whose name contains a space
   (`DANCE 2`, `DANCE 3`, `RAVE DJ`) parsed as `DANCE` and could never match a
   register row. No multi-word look could be judged, whatever its scene looked
   like. Names now parse up to the next key.
3. **A gate can be noisier than the thing it judges.** The same source
   measured RAVE DJ at 92.5 ms and then 76.0 ms at 640x360 on consecutive
   invocations. Against a 50 ms line, that instrument cannot tell a good look
   from a bad one. `bench-visuals` now runs five passes and judges each look on
   its fastest, which brought the spread to 0.1 ms.

**Standing rules that came out of it.**

- Measure the split before changing anything. RAVE DJ's cost was 20 ms crowd,
  7.6 ms panes, 25 ms noise and ~40 ms wall arithmetic, and every one of those
  was found by building a throwaway binary with one term disabled - not by
  guessing which loop looked expensive.
- A failed optimisation is recorded, not shipped. `soft()`'s wide tail defeated
  three attempts at TESSERACT's core; an AABB reject in `crowd_seg` measured
  *worse* (78-81 vs 75.5 ms) and was reverted. Both are in the ledger with
  numbers, so nobody repeats them.
- Pixel-identity is a proof, not a hope: `make guards` must read
  `22 looks, 0 differ` after any change that claims not to alter a frame.
- A stale bench is not a quality failure. If `files/bench` is older than
  `rebuild/look.c`, re-run `make bench-vis` before reading any red.

## 9. How the agent fails, according to the research

Not self-criticism for its own sake: these are the measured failure modes of
coding agents on long tasks, and three of them are this session's.

- **Premature completion claims.** In 20,574 real developer-agent sessions the
  single largest residual failure class is the agent turning a partial or
  unverified state into a completion claim - describing work as done when the
  next turn shows it broken (EMNLP 2026, *How Coding Agents Fail Their Users*).
  A related survey puts it at 41% of developers reporting agents claiming
  completion with parts missing or broken. The fix is mechanical: a claim of
  done must be a command's output in the same turn.
- **Scope overreach and doing too much at once.** 9.5% of sessions, and
  Anthropic's long-running-agent harness notes the "tendency to do too much at
  once" as the first thing incremental working fixed: one feature per step,
  committed, with a progress file.
- **Context loss across a reset.** 25% of surveyed developers lost progress
  after an unexpected context reset. Compaction and structured note-taking are
  the documented mitigations, and the note has to live in the repository - which
  is why `docs/PROGRESS.md` exists and why it is read first.
- **Stopping on a plan instead of acting.** The mirror image of premature
  completion: ending a turn with "the next step is X" when X was already
  executable. Any plan written down must be executed in the same turn unless it
  is genuinely blocked on hardware or a decision only the owner can make.
- **Termination lag** is the opposite failure and worth knowing: agents keep
  verifying for 48-63% of their remaining steps after a correct result already
  exists. Once the gates pass and the pixels are unchanged, stop.

## 10. Process audit - what was being overlooked

Everything above checks two things: is a look inside its absolute budget, and
did a pixel move. Both are necessary and neither is sufficient, because a gate
that only asks "is it under 50?" cannot see a look that was 44 and is now 49.9,
and a budget measured at 640x360 cannot see a look that dies at 1920x1080.

**Now automated** (`tools/gate-extra.py`):

- `drift` - every look is compared against the last accepted cost in
  `files/bench/cost-history.tsv` and fails past +8%. Absolute budgets hide slow
  creep; ten versions of +6% is a look that has doubled and no gate ever fired.
- `scale` - every look is measured at 640x360 and 960x540 (x2.25 pixels) and
  fails when its cost ratio outruns the pixel ratio by more than 1.6x. A kernel
  radius, a per-pixel search or a bloom pass passes at 640 and dies at 1080.
  Current result: all 22 looks scale linearly, so RAVE DJ's 76 ms at 640
  predicts ~750 ms at 1080 - which is the number that actually matters on a TV.

**Still overlooked, in the order they would bite:**

1. **Worst frame, not average frame.** The bench renders a fixed `t`. A look
   whose cost spikes when the beat hits - crowd density, particle count, a
   branch that only opens mid-phrase - is judged on a quiet frame. Needs a time
   sweep and a per-look max.
2. **Guards at one resolution.** `prove-guards` runs 960x540. A
   resolution-dependent bug (a buffer sized for one canvas, an index clamp)
   passes there and breaks at 1920. Needs the guard set at 1920 and 640.
3. **Package structure is checked, package behaviour is not.** 27 checks prove
   the .pkg is well formed; nothing proves it launches. That is the console trip.
4. **No binary size or memory ceiling.** A look can double the eboot and no gate
   notices until a load fails on hardware.
5. **The `rebuilt` claim is not tied to a measurement.** A register row says a
   look matches its design comp, but no gate recomputes the luminance statistics
   against the comp on every run; it is asserted once and then trusted.
6. **Bench flags vs shipping flags.** The bench builds at -O2 with a host
   compiler; the console build uses the PS4 toolchain. Relative cost transfers,
   absolute cost does not, which is why the budget is a ratio against the host
   calibration and not a millisecond count.


## 11. The memory gate — state that is checked, not remembered

Written 2026-12-05, after the owner asked for whatever system lets this project
finish without forgetting what it is doing. The notes were already here; what
was missing was anything that noticed when a note stopped being true.

Three files, and each is checked by something other than itself:

| file | holds | checked by |
|---|---|---|
| `docs/STATE.json` | the values a gate can read: package, MD5, version, build id, register counts, the console gap, the open items | `tools/session.py` |
| `docs/PROGRESS.md` | the prose a new session reads first | the same tool parses its numbers and fails on any that disagree with the tree |
| `files/gates/RECEIPTS.json` | one receipt per gate per source hash: command, exit, hash of the gate's own script, tail | `check` refuses a missing, failed or stale receipt |

Three commands:

- **`python3 tools/session.py start`** — the first command of a session. Prints
  the shipped build, the source hash and whether the tree is that build, the
  register, the console gap, the gate receipts, the last two ledger rows, and
  each open item with its next step and acceptance test.
- **`python3 tools/session.py check`** — the gate. Exit 1 on any contradiction;
  runs on the status board and in `three-green`, and `selftest` runs in
  `make check`.
- **`python3 tools/session.py prove all`** — runs the eight gates and records
  each result under the source hash it was measured on. `prove NAME` for one.

Why receipts and not a sentence: the package is not byte-reproducible, so an MD5
names a build and never a source. The source hash compiled into the binary does
name the source, so every green is stored against it, together with a hash of
the gate's script. A gate that passed before the last edit cannot be quoted for
this code, and editing a gate invalidates its own receipt.

The failures it exists to catch, one line each:

- **the tree moved after the package** — code newer than the shipped build with
  no `working` block: every green belongs to other code.
- **a stale receipt** — the remembered green was measured on a different source,
  or the gate changed after it passed.
- **PROGRESS says X, the tree says Y** — the file a new session trusts first is
  wrong, and the tree wins.
- **the console gap is not written down** — the one thing that cannot be closed
  here, and the one thing that gets dropped.
- **a build with no ledger row** — an attempt off the books (G13).
- **a dead end with no number** — STATE's `ruled_out` list, printed by
  `start`, keeps a rejected idea from returning as a fresh one.

`tools/session.py selftest` builds a green state, injects one fault per check and
proves each one fires. It runs on the sample, not the workspace, so it is
meaningful during a round.
