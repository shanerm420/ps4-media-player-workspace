# The trade — a teachable spine for PS4 homebrew

Written 2026-11-27. This is the teaching artefact for the thirty-nine playbooks
in `docs/skills/`: what the trade is on one page, five abilities a person has to
build, eleven failures that produced the rules, five exercises that fail the way the
lessons warn, and a four-part exam someone else can administer.

It is built to the `teach-the-trade` method and it obeys this project's own law:
**every sentence here names what it rests on.** Where the evidence is a
measurement, the figure and its page are named. Where it is a decision, it says
so. Nothing here is a promise about a console this project has not touched.

Read this first if you are learning the trade. Read `docs/SKILLS-README.md` if you
are looking up a job, and `docs/SKILLS-COVERAGE.md` if you are changing the set.

---

## 0. The compression test — the whole trade in one paragraph

The trade is: make a thing on a PlayStation 4 that a person can install, and be
able to say exactly what you know about it. Everything else is detail. You read
the machine before you design, because this console answers narrower than the web
does: no GL driver to find, a display floor near 22 ms, a WebKit with no
devtools, a package that is three layers deep. You make one screen at a time from
a token set and never type a value twice. You render it before you judge it,
judge it against a level you declared first, and compare it to every other screen,
because the unit of design is the set. Then you package it, put it on the console
over FTP, run it, pull the log, and write one row saying what happened — that row
is the only thing that lets you say "works". A build is not a run, a render is not
a use, and a label is not a handler. Every check here measures a carrier: the
package exists, the frame matches, the string is on screen. None of them measures
the thing that was supposed to cross. So every claim names its boundary and who
is on the far side, or it is removed. When you are wrong, the record keeps both
readings and the test that settles it. And none of it is held once: the exam
expires, the row ages, the museum grows, and the trade is rebuilt every time you
come back to it.

---

## 1. The spine — five laws and the loop

**The five laws.** Each is one line, and each has a failure behind it in §3.

1. **The carrier is not the thing.** A green gate proves a package; a matching
   render proves pixels; a passing link check proves a link. Ask what crossed and
   who is on the far side before any status sentence (G16).
2. **A claim names its boundary, or it is removed.** Every label, config key and
   doc sentence names the code path or the source that makes it true
   (`crossing-gate`).
3. **Measure a ranking on the host; let the console decide.** PC numbers order
   approaches. A console frame is one vblank plus its own work, so it is quoted in
   milliseconds **and** vsyncs, and no ratio is quoted from one row.
4. **The unit of design is the set, and the lowest unsatisfied cell sets the
   grade.** One screen rendered is not a screen checked; one state drawn is not a
   state designed; one level met is not the level (`quality-bar`).
5. **A skill is a rebuild schedule, not a possession.** Mastery is what happens
   when you re-derive it, not what you keep after you learn it (§6).

**The loop, in the order a round runs it.**

```
spec (what, with claim levels)  →  level declared (acceptable/good/exceptional)
   →  tokens  →  one screen composed  →  rendered at 1920 and 960
      →  critiqued  →  compared as a set, and across states
         →  sanitized if anything allocated or split
            →  packaged, gated  →  FTP, install, run, log pulled
               →  one hardware row  →  verdict: verified / failed / decided
                  →  round closed: gate green, three appends, one package
                     →  and back to the museum: what did this round teach?
```

Two rules about the loop that are easy to miss and expensive to learn:

- **A step with two owners is a defect.** If two documents both claim to judge
  the same thing, one of them is unowned in practice.
- **The loop is not a checklist.** It is a set of hand-offs. Each playbook names
  the one before it and the one after it in its own *Where this hands off*
  section, and `make check` fails if any of the thirty-nine lacks it.

---

## 2. Five lessons — five abilities, in dependency order

Not five topics. Five things a person must be able to *do*, each of which the
next one needs. **The decomposition is a design model, not a validated
taxonomy.** Other frameworks cut a profession differently (Germany's DQR uses
four categories, CanMEDS seven roles) and the sequencing research supports
prerequisite analysis and coached whole-task practice rather than one universal
order — so the order below is this project's decision, made because each ability
fails without the one above it, and it is stated that way rather than as a
finding. Every lesson opens with the failure, because the research on
error-management training is unambiguous that the failure is what makes the
correction stick (Keith & Frese 2008, *d* = 0.44 overall, 0.80 for adaptive
transfer), and closes with the step an expert skips without noticing.

### L1 — Read the machine before you design

**The failure.** A plan that assumes a library the console does not have. This
project spent a round planning around `libGLESv2.sprx`; the boot line reads
`rc=0x80020002` because there is no such module on 12.52.

**The ability.** Given a design, name the subsystem it touches, find the real
signature or limit, and say whether it is possible *here* before writing code.
The four questions are in `ps4-sdk-api-surface`: does it exist, can it be linked,
what is the real argument list, and what did the console say.

**Worked example.** The Piglet sample: built as its own package, run on the
console, `module_start() = 0`, 119.9 fps on a textured quad, float textures
present, `EXT_color_buffer_float` absent. The whole GPU path was decided by one
sample that ran, not by five documents that promised.

**The step the expert skips.** *Checking the header against the binary.* The
OpenOrbis headers declare `void name();` for most system calls. A signature taken
from the header compiles, links, passes the wrong arguments and fails at runtime
with a code that looks like a hardware fault.

**Exercise E1.** Take a call this project has never used. Produce its real
argument list from three independent sources, and one line saying what happens if
the header is trusted instead. Pass: three sources named, each disagreeing point
resolved or marked unverified.

### L2 — Make one thing, from the tokens

**The failure.** The same value typed twice. A 26 px radius on one page and 14 on
the next is not a style choice; it is two literals that will disagree the moment
either changes.

**The ability.** Compose one screen from the token set, the anchors and the type
ramp, so that every value on it has one home (`design-system`,
`ui-screen-authoring`).

**Worked example.** The Settings screen was one flat column of ten rows in no
order; it is now nine pages with a page key and a per-page row walk, composed from
the checklist rather than redrawn by eye.

**The step the expert skips.** *Saying which token a value is.* The expert picks
`24` because it looks right and moves on; the novice needs to hear that 24 is the
`lg` step and that a new value is a new token with a reason, or it is a literal
with paperwork.

**Exercise E2.** Add one item to a prompt row. Pass: the label, the code path that
handles the key, and a render showing the two agree — all three named. A label
with no handler fails the exercise, which is the whole point (see M1).

### L3 — Judge against a level you declared first

**The failure.** "It looks right." Nothing grades it, so `SQ SHUFFLE` survives a
dozen versions and two screens keep old chrome for six.

**The ability.** Declare acceptable / good / exceptional before the work, render
at both canvases, and produce a defect list where every finding has a location, a
severity and the smallest fix. The grade is the lowest unsatisfied cell, never an
average (`quality-bar`, `ps4-screen-critique`).

**Worked example.** Six screens graded in one pass; two came out `acceptable`, and
the reason was specific in both cases rather than a feeling.

**The step the expert skips.** *The other screens.* The expert renders what they
changed. The set is the unit, so a change to the shell is unverified until all six
screens and both canvases have been looked at.

**Exercise E3.** Grade two screens and write the defect list. Pass: every finding
has location, severity and smallest fix, and the stated grade equals the lowest
unsatisfied cell in the table. A grade with an unexplained "except" fails.

### L4 — Carry the claim across the boundary

**The failure.** Build-verified reported as working. Fourteen packages
(v140–v153) built, archived and never run, because "built" was treated as the end
of the loop.

**The ability.** Package, gate, upload, install, run, pull the log, and write one
row that says exactly what happened — then choose one of three verdicts:
**verified**, **failed**, or **decided** (acted on, unverified, worth shipping,
with a settle condition, a named settler with standing, and a reversible cost).

**Worked example.** v154: 6,619,136 bytes, build id `v1.54-05985f0add23`, gate
17/17, twelve renders — and a hardware row that says *decided*, not *verified*,
because nobody has run it. That sentence is the skill.

**The step the expert skips.** *Naming the settler.* "Someone should test it" is
not a settle condition. The row has to say who, on what console, and what they
will look at, or the item is a wish.

**Exercise E4.** Take a package from build to a hardware row without writing a
sentence above the row's level. Pass: the row carries date, model, firmware,
package digest and the checks tried; no prose anywhere claims more.

### L5 — Keep the trade

**The failure.** A library that is correct and unusable: thirty-nine documents,
and a newcomer cannot tell which three matter on day one. Also its twin — a
library that was true when written and has quietly stopped being true, because
nothing checked it against itself.

**The ability.** Close a round so the record stays true (gate, three appends, one
package), keep the register honest with a mechanical check, and put the trade back
together on a schedule instead of trusting that it stayed assembled (§6).

**Worked example.** On 2026-11-27 the register said every playbook names its next
step. Twenty-four of thirty-eight did not. The claim had been true of the fourteen
written last and was generalised to the set — the exact defect class the trade is
about. It is now a check (`tools/check-skills.py`), not a sentence.

**The step the expert skips.** *Re-deriving what you already know.* The expert
re-reads and recognises; recognition is not production. The exercise that catches
this is E5, and the schedule in §6 is what keeps it from decaying.

**Exercise E5.** Plant one defect in a frame or a log for another person, without
telling them where. Pass: they name the defect, its consequence, the rule it
breaks and the smallest fix — and you learn from which one they missed.

---

## 3. The failure museum — eleven defects, and the rule each produced

Each entry is written as a case, not an anecdote: the decision, what was known at
the time, what happened, the analysis, and what the case does **not** prove. Two
of the eleven are **lucky successes** — the process was wrong and nothing bad
happened — because a museum that only holds disasters teaches you to fear the
wrong thing.

Ten is a curated number, not a validated one: no source establishes a minimum
collection, and the case-method literature selects for coverage of failure
mechanisms rather than for count. The set is chosen so that four mechanisms are
represented — an instrument lying (M4, M6), a consequence mistaken for a cause
(M3, M5, M7), a state nobody designed (M8, M9), and a claim with no carrier (M1,
M2, M10) — and it grows by one per round that ships a defect, which is the only
membership rule that has survived contact with the record.

### **M1** — The prompt that answered nothing (v147–v154) · lesson L2/L4 · *lucky*

**Decision.** Draw a `SQ SHUFFLE` prompt because the row had space and shuffle
was planned. **Known at the time:** the prompt row was a table of labels, and
every render of that screen matched the design. **What happened:** the label sat
over a key with no handler in `src/` for about a dozen versions. Every render
passed, every gate passed, and the archive looked healthy. **Analysis:** the render
is a test of the label, not of the key. The label table was the only carrier of
the claim and nothing read it against the code. **What it does not prove:** that
every label is false — only that a label is unverified until something reads it
against the path it names. **Rule:** G16 and the tag-without-reason audit in
`crossing-gate`.

### **M2** — Fourteen packages nobody ran (v140–v153) · lesson L4 · *lucky*

**Decision.** Ship one package per round, because the gate was green and the
renders were good. **Known:** the build gate, the host renders, the file layout.
**What happened:** fourteen packages built, archived and never taken to a console.
"Works" was inferred from "builds". **Analysis:** the gate measures the carrier —
that a package exists and is well-formed. It says nothing about the app running.
**What it does not prove:** that those builds were broken. They may all be fine;
nobody knows, which is the point. **Rule:** `hardware-test-log`, the pending
register, and the three verdicts.

### **M3** — The 467 ms freeze that was not the subtitles (v109) · lesson L3

**Decision.** Investigate the subtitle path first, because the freeze came while a
video was on screen. **Known:** the video had stopped 7 s earlier. **What
happened:** the cost was `bg_build()` on a theme change, drawn synchronously inside
`paint`. **Analysis:** a high `paint` with `flush` unchanged is a synchronous bake,
not a drawing cost; the two numbers separate the causes for free. **What it does
not prove:** that any freeze is a bake — only that the pair of numbers names which
of the two it is. **Rule:** the sliced bake (12 ms a frame), and the reading in
`ps4-fault-triage` that a timing symptom cannot be seen from the host. Host result
of the fix: worst frame 110.9 → 19.1 ms with identical output.

### **M4** — The instrument that measured itself (A1/R15) · lesson L1

**Decision.** Time each GPU pass with a `glFinish()` at the boundary. **Known:**
the passes were believed cheap. **What happened:** a 480x270 pass measured 14.6 ms
and a 1920x1080 pass 18.3 ms — the small pass could not cost almost as much.
**Analysis:** a per-pass finish costs about 13–14 ms regardless of pass size; it
measures the round trip, not the work. **What it does not prove:** that all
per-pass timing is useless — timer queries remain valid where the entry points
exist. **Rule:** A1, whole-frame timing plus differencing, in `ps4-gpu-piglet`.

### **M5** — The uniform set on a program that was not bound (A5/R22) · lesson L1

**Decision.** Read the console's `illegal to set uniform data with different
types` as a type error and fix the type. **What happened:** every `SET` answered
`Invalid program!`; nothing was bound at all, and the type was never wrong.
**Analysis:** the log named the symptom its own instrument produced. The second
reading of the same bytes — `REFUSED 0x0502` beside `Invalid program!` — moved the
cause from the uniform to the binding. **What it does not prove:** that log text
is unreliable; it proves log text names the *consequence*, and the cause is one
step upstream. **Rule:** A5 replaces A4; bind with `glUseProgram` first.

### **M6** — Two configurations 0.13 ms apart (A3/R20) · lesson L1

**Decision.** Establish cost by differencing configurations: one empty, one full.
**What happened:** `empty` 8.19 ms, `scene` (a 1080p ramp plus 2,000 sprites)
8.32 ms. **Analysis:** both sat on the display floor, so the difference measured
the flip, not the draw. **What it does not prove:** that differencing is wrong —
only that it is blind below the floor. **Rule:** A3, repetition slope (N = 1, 4,
16, fit the line, report the intercept separately).

### **M7** — The 21.6 ms floor that was a wait (A7) · lesson L1/L3

**Decision.** Explain the flush cost as an 8.29 MB copy at ~250 MB/s.
**What happened:** a music list drawing almost nothing still took 24.3 ms, and the
copy accounts for 2.3–3.4 ms of it. **Analysis:** the floor is a vblank wait
inside present (`FLIP_MODE_VSYNC` plus `WaitOnFlip`), and `present` is the residual
wait to the next vsync, so frames land on 33.2 / 50.0 / 66.5 ms. **What it does
not prove:** that flush is free — at step 3 it is the cost (25.5–42.0 ms).
**Rule:** a frame is the sum of its laps, quoted in ms and vsyncs.

### **M8** — `SUNSET AT THE PIER` (Pictures, before the detail pass) · lesson L3

**Decision.** Ship the screen with the mock's sample title as its empty state.
**Known:** the fixture looked good, and the fixture always had files. **What
happened:** with no pictures, the screen read a title that does not exist.
**Analysis:** the screen was judged on the one state that flatters it. The state
matrix had no row for "no files", so the state was designed by accident.
**What it does not prove:** that every empty state is wrong — only that a state
nobody wrote down was never designed. **Rule:** `ps4-state-matrix`; every state
row has a screen word a person would say out loud.

### **M9** — Six versions of old chrome (Archive and Files) · lesson L3

**Decision.** Render the screen that changed, and judge that. **What happened:**
Archive and Files kept the old plaque chrome for six versions while the other four
screens moved onto the shell. **Analysis:** the unit of verification was the
screen, so a change to shared chrome was invisible by construction. **What it does
not prove:** that every change needs six renders — the minimum set is the changed
screen at both canvases plus one neighbour. **Rule:** `ui-set-consistency`, one
render set across every screen.

### **M10** — The flag that meant the opposite (`VIS_PLATE_FX=0`) · lesson L2

**Decision.** Add an off switch for the plate effects. **What happened:**
`$(if $(VIS_PLATE_FX),…)` is true for any non-empty value, so `make
VIS_PLATE_FX=0` built **with** the effects and said nothing. **Analysis:** the
test was written against the variable's presence; the intention was its value.
**What it does not prove:** that make is the problem — every boolean flag has this
shape, which is why the build now stamps the flags that change behaviour and
rebuilds when they move. **Rule:** `$(filter 1,…)`, and the `FLAGSIG` stamp.

### **M11** — The mute button that was never pressed (v168) · lesson L2

**Decision.** Audit the input switch by reading it. **Known:** every prompt in the
bar named a key. **What happened:** L3's case was `case 8` - SHARE, the one button
this project may never map - and there was no `case 10`, so the mute key the
manual described did nothing on the console. Beside it, shuffle's "keep the
playing track first" call searched an order list that was still empty, and
Sources' `T RESCAN` had no Triangle handler at all.
**Analysis:** the unit of verification was the switch, so the label (drawn by the
screen) and the number (sent by the pad) were each checked alone and never
together.
**What it does not prove:** that a press finds every wrong behavior - a press can
reach a handler that does the wrong thing, which is the screen critique's job.
**Rule:** button numbers come from `ps4-pad-input`, SHARE is never mapped, and
`control-walk` presses every control before a handover.

---



## 4. Five exercises, each with a pass condition a stranger can check

The pass condition is written so that someone who was not there can decide it.
Each exercise is designed to fail in the way its lesson warned about, once, in
front of the learner.

| # | exercise | pass condition |
|---|---|---|
| **E1** | Take a system call this project has never used; produce its real argument list | three independent sources named, every disagreement resolved or marked unverified, and one line saying what breaks if the header is trusted |
| **E2** | Add one item to a prompt row | the label, the code path handling the key, and a render showing they agree are all named; a label with no handler fails |
| **E3** | Grade two screens and write the defect list | every finding has location, severity and the smallest fix; the grade equals the lowest unsatisfied cell; no unexplained "except" |
| **E4** | Take a package from build to a hardware row | row carries date, model, firmware, digest and checks tried; no sentence anywhere sits above the row's level |
| **E5** | Plant one defect for another person, unannounced | they name the defect, its consequence, the rule it breaks and the smallest fix; the one they miss is written into the museum |

---

## 5. The exam — four proofs, and how to administer them

Administered by someone who did not help build the material, with a script
(`tools/exam.py`, through `make exam`), and scored pass/fail per proof. The
script reads the ten questions below out of this page, so the paper cannot drift
from the key; `make check` runs its self-test. The research is blunt about the two things that make
an exam lie: examiners who cue (leading prompts turn the examiner into a
co-author) and a single item standing in for a decision. So: **no leading
prompts**, a neutral repeat of the same wording when asked, and enough
opportunities that one lucky answer cannot carry a proof.

**Proof 1 — Explain.** Sixty seconds, no jargon, no notes, to someone outside the
field. They then retell it. **Pass:** their retell contains the five laws in their
own words and no invented mechanism. *Scores nothing on its own* — fluency raises
perceived learning without raising learning (Carpenter et al. 2013).

**Proof 2 — Answer unseen.** Ten questions from outside the material, asked in
this order, no notes:

1. A look meets its recorded cost at 1080p but the owner says it stutters. What do you
   measure next, and which number decides?
2. You hold a host frame at 12 ms and a console frame at 60 ms. What may you
   write, and what may you not?
3. A label on screen says a key does something. What one check makes that
   sentence true?
4. The gate is green and the package is archived. What have you proved?
5. Your new screen renders correctly. Name the two sets it can still break.
6. A config key is removed. What must the startup line show, and what is the bug
   if it does not?
7. The package installs but the tile is blank. Which file is missing, and how do
   you know without reinstalling?
8. Two builds from one source have different MD5s. What proves the source, and
   where is it read from?
9. A theme passes contrast on the darkest screen and fails over a white picture.
   Which threshold applies, and why?
10. A playbook says "always X". What else must it say before you hand it to a
    stranger?

**Pass:** eight of ten, with questions 3, 4 and 8 correct — those three are the
trade's floor. Answers must name a mechanism, not a document.

**Proof 3 — Do from scratch.** In a fresh environment, with no notes: build the
preview, run the gate, build one package, render one screen, and match the build
id. **Pass:** gate green, the package's `BUILD_ID` source hash matches the tree,
and the render's MD5 matches the recorded one. **This is the only proof that shows
hands rather than head.**

**Proof 4 — Find the planted error.** Eight items — five sound, three flawed —
drawn from frames, logs and packages, presented in random order so the candidate
cannot assume every item is broken. **Pass:** all three faults found, each with its
consequence, the rule it breaks, and the smallest fix; and no sound item declared
faulty. Mixed sound items are what separate diagnosis from suspicion.

**Scoring.** Conjunctive: all four proofs pass or the exam does not. `make exam`
emits the paper and screens proofs 2 and 4 on mechanism terms; it prints UNJUDGED
for proofs 1 and 3 and can only take a pass away, never grant one. A high score
on one proof never covers a failure on another. Report each proof separately, and
record who administered it and when.

**What the exam does not prove.** That the person can do this on a console they
have not touched, on a firmware newer than the record, or in a domain they have
not studied. Mastery is a claim about the exam, on that day, in that environment.

---

## 6. Mastery is a rebuild, not a certificate

This section is the correction the owner added on 2026-11-27, and it changes the
shape of §5 rather than decorating it: **a skill has to be rebuilt over and over
again across a lifetime to be held at all.** Mastery is not a state you reach and
keep; it is a schedule you keep.

**What the evidence actually says**, stated with its limits:

- **Skill decays when unused, and the rate depends on the task.** A quantitative
  review found loss from about *d* = −0.01 immediately after training to *d* =
  −1.4 after more than a year without practice, with cognitive, artificial and
  accuracy-based tasks losing more than physical and speed-based ones (Arthur et
  al. 1998). That is a range across tasks, not an expiry date for this trade.
- **Spacing works, and the right gap scales with how long you need it.** A
  meta-analysis of 839 assessments found the optimal spacing grows as the final
  test moves further away (Cepeda et al. 2006); in a later experiment, optimally
  spaced review beat massed review by 64% on recall (*d* = 1.1) and 26% on
  recognition (*d* = 1.5) (Cepeda et al. 2008).
- **Practice is necessary and explains less than folklore claims.** Deliberate
  practice accounted for roughly 26% of variance in games, 21% in music, 18% in
  sports and under 1% in professions (Macnamara et al. 2014, corrected 2018), and
  the violin study did not replicate its graded practice–skill correspondence
  (Macnamara & Maitra 2019). More practice is not the same as more mastery.
- **Traditions treat return as the work, not as revision.** 温故知新 — reviewing
  what is old to know what is new (Analects 2.11) — makes review productive rather
  than repetitive. The Talmudic *chazara* practice gives an explicit cadence in
  one contemporary method: yesterday, last week, three months, a year. Kata and
  shokunin practice are lifelong repetition of a codified form, not a one-time
  demonstration. None of these supplies a universal interval; all of them refuse
  the idea that the form is held by having once performed it.
- **Certification practice already assumes expiry.** Person-certification schemes
  are time-limited and recertify on a schedule set by how fast the competency
  changes (ISO/IEC 17024 guidance).

**What this repository does about it — decided, not measured.** These are the
project's rules, adopted on the reasoning above; they are not measurements and
must not be quoted as ones.

1. **The exam expires.** Proof 1–4 pass for the environment they were passed in.
   A new firmware, a new toolchain, or a new major package invalidates proof 3
   and proof 4 outright; proofs 1 and 2 are re-run at the interval below.
2. **A hardware row carries a date, and ages.** A row is *current* on the
   firmware and package it names. It becomes **stale** — a distinct word, not a
   failure — when either moves, and a release note may not lean on a stale row.
3. **Rebuild at a quarter of the interval you need it to last.** If a claim has
   to hold for a year, re-derive it inside three months. That is the spacing
   result read as a rule of thumb, and the reason is written next to it so it can
   be argued with.
4. **Re-derive, don't re-read.** Once per quarter, rebuild one artefact from
   scratch with the notes closed: the preview, a package, one screen. Reading the
   playbooks is recognition; the exercise is production.
5. **The museum grows by one per round that ships a defect.** A museum that stops
   growing is folklore, not a record.
6. **The counts are checked, not remembered.** `tools/check-skills.py` fails when
   a playbook lacks its hand-off, when the count moves without the registers
   moving, or when the packed copy is stale. The set cannot quietly stop being
   what the documents say it is.

---

## 7. What mastery is not, and where this stops

- **Not breadth.** Knowing thirty-nine playbooks by name is a librarian's skill.
- **Not fluency.** The explanation is the weakest of the four proofs, by design.
- **Not self-certified.** A teacher's verdict on their own mastery is the weakest
  evidence available; the exam is administered by someone else, or by a fresh
  environment.
- **Not transferable.** Mastery of this trade says nothing about another one.
- **Not permanent.** See §6. This is the newest of the five and the one that
  changes how the other four are held.

**Stop rule.** When the four proofs pass, the spine fits on a page and the
exercises have been failed once in front of a learner, stop teaching and go make
something. Teaching past that point is performance.

If a proof fails, the fix is the lesson or the exercise that missed it — never
"study more".

**Evidence boundary for this document.** Every defect in §3 is drawn from this
repository's own record (`docs/LEDGER.md`, `HISTORY.md`, the amendment register
and the console logs they cite). The five laws are this project's decisions. The
empirical claims in §6 carry their citations and are stated at the strength the
sources support, not higher. **Nothing here has been tested on a human learner**:
the exam is written so it can be, and until someone sits it, this document is a
well-formed instrument, not a demonstrated transfer. That distinction is the
trade's own law applied to the trade's own teaching.

## 8. Constructive perfection — the standard is built for an existence

Adopted 2026-11-28, in the owner's words: *"it's only as perfect as the existence
that you can use it in."* The whole audit of this record reduces to it, so it is
taught here rather than left as a habit.

"Perfect" points at a context without naming it, and so has no truth value on its
own. **Constructive** perfection says the standard is built *for* an existence —
this console, this firmware, this budget, this licence, this reader — and judged by
whether it holds there. v160 is perfect for a console running GoldHEN and broken on
a stock one. A host frame time is perfect evidence about the host and worthless
about the console. A document saying "verified" is perfect for whoever ran it and
empty for everyone else.

### The five checks

1. **Pair the claim with its own artifact.** A claim and its evidence sit in the
   same place; anything else is proximity. Two sweeps of this record paired things
   that merely sat near each other and reported 24 "digest mismatches" and 127
   "missing files" — every one false.
2. **Repeat until identical.** Not "it passed twice", but `cmp` of the two outputs.
   After every edit the count restarts.
3. **Let a machine count.** "Ten of seventeen rows match" was seven.
4. **Write the boundary into the standard.** Otherwise "not conformant" and "not
   permitted" become the same sentence and a round is spent chasing the second.
5. **A bulk fix may not rewrite the rule it is fixing.** A replace turned a rule
   into "write X, never X": it banned the correct form and permitted nothing.

### How it is examined

No new machinery — it rides the four proofs in §5:

| The claim | Where it is tested |
|---|---|
| built for a named existence | **proof 2**, unseen: "perfect for what, judged by what artifact?" — "it just works" fails |
| claim paired with its artifact | **proof 4**, planted error: one unbacked sentence in a gated document, and the rule it breaks must be named |
| repeat, and let a machine count | **proof 3**, rebuild: the counts come from the machine, twice |
| the standard has a boundary | **proof 2**: "what would you refuse to make conformant, and why" |

**Proof 1 cannot certify this doctrine and must not be tried.** Its five checks can
be recited fluently by someone who applies none of them, and fluency is exactly
what the research in this artefact says is a liar.

### The museum rule this adds

A museum built only from a predecessor's mistakes teaches that mistakes belong to
other people. **The examiner's own failures go in**: the bulk replace that broke
the rule it was fixing, the tally that was off by three, the checker whose false
positives were reported as findings. The entry that matters most is the one that
says *the person who graded this made that mistake two days ago*.

## Where this hands off

- **From:** the record — thirty-nine playbooks, the amendment register, the
  ledger and the museum's eleven cases.
- **To:** the next person who has to hold this trade: a new agent, a new
  collaborator, or the owner after a gap.
- **The join:** without this page the set is a library and a newcomer cannot tell
  which three playbooks matter on day one; with it, E1–E5 and proofs 1–4 are the
  handover.
- **Stop:** four proofs passed, one administrator named, one date recorded. Then
  go build, and put the next defect in the museum.
