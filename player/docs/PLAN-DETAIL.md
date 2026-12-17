# Next steps in detail


Moved out of `MANIFEST.md` section 11 on 2026-11-26, unchanged, in the

manifest split. Same text, same order, same dates. `MANIFEST.md` section 11

is the index and the pointer; the section number still refers to this

material, so a citation of `§11` elsewhere resolves here.


## What the eighteen skills changed, 2026-11-26

Read against the app rather than filed away. Two of them bind, one contradicts a
live assumption, and the rest change method rather than code.

### The contradiction: `stat()` is in use in ten places

`ps4-fs-paths` states that `struct stat` is misdeclared in the OpenOrbis headers,
so `stat()` and `fstat()` return nonsense, and that a project should replace them
with `fopen` and seeks. Measured here: `src/main.c` calls `stat()` in 7 places and
`src/appcfg.c` in 3, and the calls are not decorative -

- `main.c:1506` decides file-versus-folder with `S_ISDIR(st.st_mode)` while
  browsing;
- `main.c:965` does the same while walking for subtitles;
- `main.c:615`/`632` key the tag cache on `st_mtime` and `st_size`;
- `main.c:1921` refuses a copy when the destination "exists";
- `appcfg.c:343`/`365`/`383-385` migrate old config files by exact size.

If the skill is right, folder browsing, cache hits and the config migration are
all reading garbage, on the console, today - and the app has been reported working,
which is exactly the kind of disagreement that must not be resolved by picking the
more convenient side. Recorded as **contested**. The test that settles it is one
line in the log at startup: `stat()` a file known to be 1,234 bytes and a
directory, and print `st_mode`, `st_size` and the return code. One console run,
one line, decided.

### What already agrees, so nothing changes

- `ps4-audio-video-decode`: `src/video_orbis.c:1331` says "no Start and no stream
  selection: autoStart drives it", and waits for the player's own PLAY event -
  the skill's "with autoStart the first event is PLAY, there is no READY" is what
  this code already does.
- `ps4-sdk-api-surface`: `video_orbis.c:196` already declares the AvPlayer ABI by
  hand instead of trusting the `void name();` headers.
- `ps4-pad-input`: `main.c:4082` opens through SDL and reads the triggers as axes,
  which is what the skill documents for the SDL path.

### Method changes that now bind every round

- `ps4-screen-render` + `ps4-screen-critique`: a screen is not finished because it
  rendered. It is finished when it was rendered in a fresh process at both 1920
  and 960 and then critiqued by the fixed list. Renders already exist at both
  sizes; the critique step is the one that was being skipped.
- `ps4-host-sanitize`: any change that splits a function or grows a pointer gets
  the sanitizer walk before it is called done - not only when memory is suspected.
- `ps4-pkg-build`: the 17-check gate is the definition of a shippable package, so a
  build that has not passed it is a compile, not a release.
- `ps4-dialogs-ime`: the console's own progress dialog is the honest UI for
  installing or downloading, and it must be pumped with `UpdateStatus` every
  frame. That is the shape any future install screen takes.
- `ps4-web-browser-dialog`, `ps4-web-engine-ceiling`, `ps4-app-install-tiles`,
  `ps4-linux-build`: no bearing on this app yet. They are the procedures for the
  jobs this project has not started.

### The `stat()` question, settled from the header (2026-11-26)

The skill's claim is real but it is about a **mismatch between a header and the
libc behind it**. Checked here instead of assuming either side:

`$OO_PS4_TOOLCHAIN/include/bits/stat.h` declares, in order, `st_dev`, `st_ino`,
`st_mode`, `st_nlink`, `st_uid`, `st_gid`, `st_rdev`, `st_atim`, `st_mtim`,
`st_ctim`, `st_size`, `st_blocks`, `st_blksize`, `st_flags`, `st_gen`,
`st_birthtim`. That is **not** FreeBSD 12's order (`st_nlink` before `st_mode`)
and not its width: the same toolchain's `bits/alltypes.h` gives `dev_t` and
`ino_t` as 32-bit, `mode_t` and `nlink_t` as 16-bit, `off_t` as 64-bit, where
FreeBSD 12 amd64 uses 64-bit `dev_t`/`ino_t` and a 192-byte struct. Compiled
against these headers the struct is 128 bytes.

So the skill is describing a header that disagrees with the kernel it talks to.
That is not this setup: the header ships **with** the libc the app links against,
so the struct the app declares is the struct that libc writes into. The two agree
by construction, which is also why folder browsing has worked on the console all
along - a browsing code path that read garbage could not have listed a directory.

**Conclusion: no refactor of the ten call sites.** Removing `stat()` here would be
work done to satisfy a fact that does not apply, which the rules call a step
already answered. Kept as a one-line console probe for the record - `stat()` a
file of known size and a directory, log mode/size/rc - and if that line ever
contradicts this, it becomes a refactor with evidence instead of a guess.

One real detail does survive from the skill: `st_size` here is `off_t` (64-bit)
but the app casts it to `long` in the cache records. On this target `long` is
64-bit, so nothing truncates; on a 32-bit target it would.

---


## Next steps — **M11 · plan, round by round**



**Standing reply rule (added 2026-11-23, owner's instruction):** every reply ends
with the **Logical next step** — the single decision or action that comes next,
plus the exact information needed to make it: the file, package, version or
number involved, what each branch leads to, and what to look at or send back. It
is a proposal, not a question, and it never leaves the owner to reconstruct
context. When nothing is left to decide, the reply says so and names the step
after that. This replaces the older "end on a question" and "never end on a
question" habits: the ending is now always a decision the owner can actually
make.

**The Logical next step must also carry its instructions (added 2026-11-23,
owner's instruction).** Naming the step is not enough: the same paragraph states
how to execute it, in order, as far as it can be written down — the exact file
and MD5 to FTP, the package source to install from, how long to run it, the exact
log path to pull and in which mode, and the specific lines to send back. For a
build step that means the command, the package name, the MD5 and the source hash.
The test is simple: the owner should be able to act on the last paragraph without
asking a follow-up question, and should know exactly what to look for. If the step
is the owner's and it needs something they have not given yet, the three
unreported observations in §2 are the model for how to ask for it.

**Owner-supplied information is folded in automatically (added 2026-11-23,
owner's instruction).** When the owner states something that bears on the build or
on how this console, this toolchain or this kind of software behaves, it goes into
the right section without a separate request — a fact into §9, a console behaviour
into §7, a rejection into §5, a failure into §6, a number into the Graphics
principles table with its status attached. The filter is usefulness to the work,
not length or politeness: it must help this build, or the understanding of the
system this build sits on, or a future project that inherits these notes. Recorded
as stated, with the date and who said it; contradictions get both readings and a
note to test rather than a silent overwrite. **Do not** record passing preferences,
anything already covered, or a remark whose only use is conversational — a
manifest that fills with noise stops being read, which is worse than one with a gap.
When it is unclear whether a statement is durable, record it with its status
(`owner-stated, untested`) instead of leaving it out. This is how the file stays
worth reading after this project ends: the goal is a knowledge base future apps
can be built from, not a diary of the build.

**Asking is allowed when it is the instruction (added 2026-11-23).** The owner may
ask to be consulted, and then a reply ends with the question instead of a
proposal: state the options, what each one costs and what each one unlocks, and
wait. "Do not end on a question" applies to unprompted endings, never to a
request for a decision.

**Continuous progress rule (added 2026-11-23, owner's instruction):** keep moving
to the next logical step without waiting for a new approval, as long as that step
is inside the plan already agreed. Do **not** stop between rounds to ask "shall I
start?" — a round that is already written down is already authorized, and its
build, its tests, its package, its log entry and its backup are part of finishing
it. Stop and ask what the next move is only when new information is genuinely
needed from the owner: a console observation, a run or a pulled log, a choice
between measured options, a decision the plan explicitly reserves to the owner, or
a permission the hard rules gate (deleting or moving files, publishing, pushing,
changing something the request did not name, porting a visualizer before the
proof of concept is approved). When stopping, name exactly what is needed, why the
work cannot continue without it, and what each answer would unlock — and every
other rule still applies while doing it: one change at a time, measure before
claiming, verified/assumed/unknown, build log with MD5 and source hash, rollback,
milestone backup.

**Look for the existing solution before asking.** When a problem turns up that
other people have already met — a build error, a missing symbol, a driver
refusal, a libc oddity, a console behaviour, a package that will not install —
find out how they solved it before asking the owner for anything. Search several
phrasings as the research rule says, read the toolchain's own samples, headers
and sample code first, then ps4libdoc, the PS4 Developer Wiki and open-source
homebrew that uses the same library, and record the fix with its source the way
every other researched fact is recorded. This is also how the queue of known
PS4 problems is meant to be used: `files/bootstrap-toolchain.sh`, the toolchain
samples and the earlier rounds' logs already contain the answers to build and
environment questions, and re-deriving them wastes the owner's time. The owner
is asked only when the answer needs something no source can supply — a fact only
this console, this account or this owner has, a run or a pulled log, or a choice
between measured options the sources cannot decide. A failed build is not a
question: an error another project already worked around is a lead to follow, not
a wall to report.

**New evidence amends the rule, and the amendment is recorded (added
2026-11-24).** When a measurement, log line or source contradicts an existing
rule, the rule itself is edited in place — not merely contradicted somewhere
else — in the same turn, before anything is built on the old version. Each
amendment carries the date, what the rule said before, what it says now, and the
evidence that forced it; the previous wording moves to a one-line "superseded"
note (§6 or the build log) so nothing is lost and nothing is silently rewritten.
**An amendment may make a rule stricter on its own; it may never weaken a rule
that protects the owner's files, data, legality or build stability without the
owner agreeing first.** If the evidence suggests a change but does not prove it,
both readings stay, marked `contested`, with the test that would settle them.
Amendments themselves are listed in §9 to keep them auditable.

**Where we are is updated on every event, not every round (added 2026-11-24).**
The block at the top of §2 is the single answer to "where is this project now".
It is edited in the same turn as any build, package, console run or log read —
rounds are where drift hides — and it names the latest player build and its MD5,
the latest GPU package and its MD5, everything built but not yet run, what has
already run on the console, the one blocking question, who unblocks it, the exact
next action, and the date of the last console-verified result. It carries no
prose and no history: those belong in §4 and §9. `tools/check-manifest.py` fails
if the block names an older player or GPU package than the newest one in
`files/`, so the summary cannot rot silently.

**Existing work is a starting point, not a tutorial (added 2026-11-24).** If a
project has already solved the problem, use their answer — or the approach their
code takes — rather than re-deriving it, and say which project's solution was
used. Writing it fresh is allowed only when nothing suitable exists, nothing
licence-clean exists, or their solution demonstrably fails on this console, and
then the reason is written down before the work starts. This is not only about
asking the owner for help: it is about not spending a round — and a console run
— rebuilding what somebody else already has working. The check is cheap and the
record is one line in §8; the cost of skipping it has already been paid twice
(the vec2 blur radius and the per-pass `glFinish` trap, both discoverable from
other homebrew before the first package was built).

The three rounds below are **authorized as written**. Under the continuous
progress rule (above) they are worked through in order without a fresh "shall I
start": Round 1 begins immediately, and Round 2 begins as soon as Round 1's
package, tests, log entry, backup and console steps exist. The stops that remain
are the ones the rules create — the owner's console run, the owner's verdicts, the
approval before any visualizer is ported, and anything the hard rules gate.

Synced 2026-11-23 to the owner's consolidated instruction. Three rounds, one at
a time, each finished and logged before the next starts. The queued features keep
their place after them, and nothing renders differently until Round 2 is
approved.

### Predictions register - moved to `APPENDIX-LOGS.md` (2026-11-24)

The register, the rule that governs it and every row (BREW00098's P0-P5) now
live in **`APPENDIX-LOGS.md`**, under *Predictions register*. It moved under
G9: a prediction with the number that would falsify it is evidence, not a rule,
and the manifest is at its size ceiling. Before a console run, write the new
prediction there, and fill its `Result` column in the same turn the log is read.

### Round 1 — v118, logging only — **built, awaiting the console run**

Built 2026-11-23, MD5 `349943cbd65ddb1580a9e47aec7de1b0`, source hashes in §4.
The console steps and what to look for are in the round report; v117 is the
rollback. Nothing in Round 2 may start from assumptions about this log.

- At video open print the codec or fourcc, the nominal frame rate, the duration,
  the bitrate and the resolution; add `pull_rounds` to the video summary beside
  `pull_ok`/`pull_fail`.
- For a `??????` filename print the raw bytes, the decoded result, and whether
  each character has a glyph in the atlas (`src/font_atlas.c` carries ASCII
  32–126 only), then state the cause. **Do not fix it yet.**
- Print the open and teardown stage timings, which is where the 383.8 ms and
  250.2 ms frames land.
- **No player logic changes.** Built as **v118** with its own MD5 and a source
  hash, `make check` plus the preview build, and **v117 stays the rollback**.
- Console steps go in the round report: which file to open, what to play, how
  long to wait, which log to pull, and what to look for in it.

### Round 2 — GPU proof of concept — **effect proven 2026-11-24, cost bounded**

Status, before the plan text below: the bloom chain was built and run in its own
packages (BREW00094 to BREW00103), it draws on the console, and the numbers say
one chain is under about 0.5 ms by the CPU bound - a six-pass chain at most ~3 ms
of a 16.7 ms frame (R24/A6, §9 A6). What is **not** proven is the look port and
SDL/Piglet surface sharing, which Round 3 needs. The bullets below are kept as the
plan that produced it, with one correction: the logging rule is now R22 - **one**
sink in `/data/Alpha PS4 test kit/`, not one at `/data` and one in the player's
folder.

- A **separate package with its own title id**, built from the OpenOrbis 0.5.2
  Piglet sample. It never replaces the player, changes no player source, and
  uses **no player version number** — v118 stays the player's next number.
- Keep the stage-numbered, fsynced logging that worked in v3: `sceKernelOpen` /
  `sceKernelWrite` / `sceKernelFsync`, one sink at `/data` and one at
  `/data/ultimate-ps4-media-player/`, heartbeats and per-frame timings.
- **One look, the one with the biggest visible gain**, with the reason written
  down. 1920x1080 through Piglet on half-float render targets, a bloom chain
  (scene, bright-pass to a smaller target, blur, composite), ping-pong trails
  where the look gains from them, and real per-band audio analysis — log-spaced
  bands, per-band beats with a refractory interval and geometric decay, packet
  interpolation, automatic gain.
- Frame times in every summary: the **GPU timer query if it works, CPU frame
  time otherwise, and every number labelled with which one it is**.
- The answer is measurements: cost at 1080p, whether it holds 60 fps, and the
  worst frame.
- Install, run, close and log-pull steps, ending with "look at this on the
  television and report it": resolution, smoothness, glow, anything wrong.

### Round 3 — plans only, after Round 2 is logged

- **SDL and Piglet handover.** Options — the visualizer as a full-screen mode
  that hands the display over and back, the whole interface drawn through
  Piglet, or a hybrid — each with its cost, its risk, what Round 2 measured
  about it, and the test that would settle it. One recommendation with reasons;
  where Round 2 already shows sharing works or fails, that evidence is used and
  said so.
- **A 60 fps budget for the visualizers.** From the measured Round 2 numbers, a
  16.7 ms budget split across audio analysis, scene, bloom and composite; for
  each of the eighteen looks whether it can hold 60 fps on the GPU, what it must
  drop or simplify if not, and which need the most work. Plus a quality fallback
  that steps a look down by itself, and what each step trades away.
- Both written into `files/round7/README.md` and this manifest. **Nothing built.**

The three items the owner still owes — what the sample showed on the television,
the v117 header, the v116 verdict — are recorded as unreported in §2, and no
round below depends on them.

### Round 9 — all eighteen looks remastered — **authorized 2026-11-26**

The owner's instruction, 2026-11-26: every visualizer is scrapped and remade on
the same designs, to the new ceiling — nothing is a flat fill standing in for a
lit element. The designs do not change; the implementation does. Specification,
per-look acceptance list and the order of work:
[`docs/REMASTER-18-2026-11-26.md`](../docs/REMASTER-18-2026-11-26.md). Evidence of the
gap: `files/round8/looks-2026-11-26/designs-vs-now.png`, every owner design
beside the frame that ships today. This round replaces the queued item 7 below,
which waited on the owner's approval and now has it.

### After the three rounds

4. **Filenames and languages** — font coverage and the UTF-8 path, once Round 1
   has said whether the name arrives mangled or the atlas lacks the glyphs. Needs a
   glyph set well beyond ASCII 32–126, which is all `src/font_atlas.c` carries
   today.
5. **Settings screen** — the natural home for `[quality] budget_ms`, the quality
   steps and whatever knobs the proof of concept adds; worth building after that
   proof, not before.
6. **Search and library index with metadata tags** — the biggest of the queued
   features and the one that depends on how the library is keyed, so it follows
   settings rather than leading.
7. **The visualizer overhaul of all eighteen looks, from the owner's feedback** —
   last, and only after the proof of concept is approved. Nothing is rewritten
   before that: the audit's order (WORM, RAVE DJ, WINDMILL, the DANCE family,
   then the cheap spectrum looks) is a proposal, not a start.
8. Then A3 and A4 on whatever still runs on the software canvas, and Stage C–E

## Round 11 — gate B, and the ceiling it is judged against (2026-11-30)

Opened by the owner's instruction to research AAA production and raise the bar to
the ceiling. The standard lives in `docs/AAA-BAR-2026-11-30.md`; this is the work
it orders.

**Why this round exists.** The looks have passed two of the five production
gates — prototype (18/18 render, react, do not crash) and feature complete (277
assertions, no dead ends). They have never passed **gate B, the target build**:
the vertical slice of this medium is *one chosen frame per look, at both
canvases, that the look is judged by*. Without it review argues about which
moment looks best instead of whether the chosen moment holds, and that is why
eighteen looks could be "done" and still not shippable.

**What must be true when the round closes.**

1. Every look has a named target image, rendered in a fresh process at 1920x1080
   and 960x540, and the register (`docs/visualizers.csv`) names it in a new
   `target_image` column.
2. Each of those frames has been looked at — by the maker, twice, at different
   scales — before it is offered to the owner.
3. The look's cost is in `files/bench/aaa-bar-baseline.txt` from
   `make bench-looks` (the shipping renderer), and the total is banked.
4. `make check` exits 0 with `tools/aaa-bar.py` reporting the debt.

**Order of work.** The three most expensive looks on the record first — RAVE DJ
(1,238 ms of host work), DANCE (860) and WORM (623) — because if the bar cannot
be met there it will not be met anywhere, and because a fifth of the total sits
in those three. Then the rest, in descending cost.

**What this round may not do.** It may not change a look to make its number
smaller; that is a different round with its own before/after. It may not install
anything or build a package: no look has been on hardware since v138, and the
ceiling needs one console frame time, which is gate E's artefact, not this one.

**The bar this round is held to, in one line.** 33.3 ms a frame at 1080p, of
which the present path spends 21.6-24.5 ms, so 8.8 ms is all this project draws
— and the merged post pass alone spends 8-9 ms of it. The next speed work has to
remove work per pixel, not add a better effect.

**Stop rule.** Two review rounds per look. A third round on the same look means
the target image was wrong, not the render.

