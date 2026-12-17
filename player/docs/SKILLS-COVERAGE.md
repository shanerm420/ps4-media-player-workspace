# Skill coverage — the web, not the list

Written 2026-11-26 from a six-agent sweep of the public agent-skill ecosystem
(`agentskills.io`, `skills.sh`, the awesome lists, and the repositories behind
the entries), rewritten 2026-11-27 as a web rather than a flat table, and
extended the same day with the four playbooks that close the holes it had named.

The finding first, because it shapes everything below: **there is no public agent
skill for PlayStation homebrew.** Not for packaging, not for Piglet, not for the
FTP-and-log loop. The closest things are project runbooks, not playbooks, and
they stop where this project's measured facts begin.

The second finding: **the general skills are already owned publicly, and copying
them here would be the same mistake as writing a playbook for a rule with a
number.** The generic "prove it before you say it" skill exists in at least a
dozen maintained forms. What does not exist anywhere is this console's bisect
order, this repository's close-out order, or the shape of a screen on this shell.
That is the line this map draws.

## The web: seven segments and the order a round loads them

A flat list hides the thing that matters: which skill fires when, and which
skills are supposed to know about each other. The thirty-nine playbooks fall
into seven segments — six of them playbooks, and **V · Look**, which is carried
by the account tier and named here because the work is made of it.

Two tiers exist, and only one of them lives in this tree: 39 playbooks here,
39 skills in the account, 19 names in both and 20 account-only. The table of all
39, with which tier holds each, is `docs/ACCOUNT-SKILLS.md`. A segment below may
list a skill that has no playbook; that skill is account-only and the segment is
covered by it alone, which is a named gap rather than an oversight.

| segment | what it answers | playbooks |
|---|---|---|
| **F · Method** — how the round itself is run | *what do I do next, and how do I close it* | `task-tiering`, `intent-to-concept`, `feature-spec`, `agent-brief`, `ps4-fault-triage`, `self-correction`, `round-closeout`, `hardware-test-log` |
| **B · Platform** — what the machine will actually do | *is this possible here, and how* | `ps4-sdk-api-surface`, `ps4-pad-input`, `ps4-fs-paths`, `ps4-dialogs-ime`, `ps4-net-http-ssl`, `ps4-app-install-tiles`, `ps4-audio-video-decode`, `ps4-web-browser-dialog`, `ps4-web-engine-ceiling`, `ps4-gpu-piglet`, `ps4-linux-build` |
| **C · Craft** — make the thing | *how is it built* | `design-system`, `ui-screen-authoring`, `theme-authoring`, `ps4-screen-render`, `ps4-wordmark-lettering`, `logotype-hierarchy` |
| **V · Look** — make a look, not a screen | *does the picture read, and what is it made of* | `art-fundamentals`, `vis-art-layers`, `look-lighting`, `exposure-values`, `motion-phrasing`, `ps4-visualizer-music`, `photosensitive-safe`, `fullscreen-osd`, `ps4-look-review` |
| **D · Judgement** — is it right | *does it pass, and against what* | `task-tiering`, `quality-bar`, `crossing-gate`, `felt-experience`, `ps4-screen-critique`, `ps4-look-review`, `ui-set-consistency`, `ps4-state-matrix` |
| **E · Assurance** — is it safe | *what breaks when nobody is looking* | `ps4-host-sanitize`, `cross-model-testing`, `control-walk`, `hardware-test-log` |
| **A · Delivery** — get it onto the console | *package, install, run, read the log, and get back* | `ps4-pkg-build`, `ps4-console-loop`, `package-rollback`, `release-checklist` |

`hardware-test-log` sits in two segments on purpose: it is the method by which a
claim gets its level, and the assurance that says whether anything left this
machine. A playbook may appear twice; a job may not be unowned.

**The load order of a normal round** is `F → B (on demand) → C → V → D → E → A → F`:

1. `F` first: `task-tiering` decides how much this task deserves, `intent-to-concept` writes down the picture the person is holding, then `feature-spec` writes what the round is for, with its acceptance
   table, and `quality-bar` declares the level it must reach. If something is
   already wrong, `ps4-fault-triage` comes before either.
2. `B` answers feasibility the moment a design touches a subsystem. It is
   consulted on demand, not read end to end.
3. `C` makes it: `design-system` supplies the tokens, `ui-screen-authoring`
   composes the screen from the anchors and the ramp, `theme-authoring` when the
   work is colour, `ps4-screen-render` turns it into frames.
**`V` is a branch off `C`, taken whenever the work is a visualizer look rather
than a screen.** `docs/LOOK-BRIEF.md` is the hand-off for that job: it carries
the inputs, the nine skills in load order, the budget and the commands. Eight of
the nine exist only in the account tier — which is the finding this segment was
created to fix, because the look work was the one job in the round with no owner
in the tree and no skill that made passing `ps4-look-review` possible. A screen
job skips `V`; a look job does not skip `C`.

4. `D` judges it — `quality-bar` assigns the level, `ps4-screen-critique` names
   the defects, `ui-set-consistency` and `ps4-state-matrix` check the set and
   the states, not just the one screen that changed, and `crossing-gate` decides
   which sentence the result is allowed to become.
5. `E` runs when the change allocated, split a function or grew a pointer
   (`ps4-host-sanitize`), whenever a performance or model sentence is about to be
   written (`cross-model-testing`), and before any handover, when `control-walk`
   presses every control and three green runs settle the claim.
6. Anywhere in 3–5, `self-correction` is the brake: the moment a render, a gate
   row or a number disagrees with what the code says, stop and compare with the
   last known-good state before the next edit.
7. `A` builds one package, puts it on the console, and **logs what happened**:
   `ps4-pkg-build` → `ps4-console-loop` → `hardware-test-log`.
8. A passed hardware row promotes through `package-rollback`; a failed row goes
   back to `ps4-fault-triage`.
9. Back to `F`: `round-closeout` freezes, gates, appends; if the round is a
   release, it hands to `release-checklist`, which cannot finish without a
   `package-rollback` entry.

Every step above has exactly one owner. Nothing in the list is "and also". If a
step appears twice, the second copy is the defect.

## The edges, written as the defects they prevent

Each join below is a failure that already shipped here, or one the last audit
found waiting:

| edge | the defect without it |
|---|---|
| C without D | a round renders the screen it changed and leaves two other screens on old chrome for six versions |
| D without a state matrix | a screen judged on the demo fixture; a `SUNSET AT THE PIER` fallback shipped as an empty state |
| C without a composition rule | Archive and Files rebuilt by imitation, with the same three anchors re-measured twice |
| A without E | a memory bug discovered by the owner, not by the sanitizer |
| A without `hardware-test-log` | build-verified reported as working, and fourteen packages (v140-v153) with no console evidence at all |
| `hardware-test-log` without `ps4-fault-triage` | a failed test becomes a fourth reinstall instead of one probe |
| `round-closeout` without `release-checklist` | a release page described as tested when it was only built |
| `release-checklist` without `package-rollback` | a broken update published with no way back, and no fallback named |
| `package-rollback` without a hardware row | a build promoted to known-good without ever running on a console |
| F skipped | a verified build never recorded, and a gate that fails on `STATUS.html` |
| `feature-spec` without `quality-bar` | a feature specified to "work" and accepted at acceptable, so its states are designed by accident |
| `quality-bar` without `ps4-screen-critique` | a grade with no defect list: "good, except…" and nobody owns the except |
| `feature-spec` without a state table | the empty state drawn from the fixture, which is how `SUNSET AT THE PIER` shipped |
| `design-system` skipped | the same value typed twice, then a token change that fixes one screen and breaks another |
| `theme-authoring` without `design-system` | a skin that changes the room and leaves the panel the old blue, because the panel is a literal |
| `cross-model-testing` without `hardware-test-log` | a Pro number written as a PS4 number, with no row to contradict it |
| `self-correction` skipped | three guesses become one unexplainable diff, and the cause is never named |
| `theme-authoring` without `ps4-screen-render` | a skin validated by its contrast figures and never looked at against a white picture |

## The domain table, kept

| Domain | Public skill found | Ours | Verdict |
|---|---|---|---|
| Package build, gate and install | none — `PS4-OpenGNM/PS4_PACKAGING.md` is a runbook, `LibOrbisPkg` is a CLI reference | `ps4-pkg-build` | ours, and it carries the gate nobody else has |
| Rendering any screen on the host | none | `ps4-screen-render` | ours |
| Composing a new screen on this shell | `frontend-design`, `ui-design` (direction/build/audit) — web-shaped, no anchors, no ramp, no focus contract | `ui-screen-authoring` | **ours as of 2026-11-27.** The public shape is a design pass; the anchors, the ramp, the states and the 960x540 floor are this project's |
| Judging a screen before saying it looks right | design-critique skills exist for web; none for a primitive canvas | `ps4-screen-critique` | ours, shape borrowed, content ours |
| Accepting a visualizer look | `compare-ui-to-design`, `visual-verify`, `visual-diff` | `ps4-look-review` | ours; same-dimension capture and diff-as-detector came from theirs |
| Memory bugs before the console finds them | `low-level-dev-skills/sanitizers`, `Trail of Bits c-review` | `ps4-host-sanitize` | ours, because the exact `make` invocation and the missing flags stamp are ours |
| Recording a console test and the claim it earns | `verification-before-completion`, `verify-before-done` (the ladder), none for a device log | `hardware-test-log` | **ours as of 2026-11-27.** The ladder is public; the row template, the model split and the pending register are not |
| Getting back to a previous build | `rollback`, `release-rollback` — deployment-shaped, assume a registry and a redeploy | `package-rollback` | **ours as of 2026-11-27.** A fake-signed PKG on a jailbroken console has no registry; the revert is a file, an installer and a data directory |
| Publishing without overclaiming | `release-checklist`, `release-notes` — CI-shaped, assume tags and changelogs | `release-checklist` | **ours as of 2026-11-27.** The byte-from-the-asset rule and the three claim levels are what make it usable here |
| Briefing another agent | `multi-agent`, `session-handoff`, `spec-writer` | `agent-brief` | ours, with the delivery failures this project actually hit |
| Console loop: FTP, install, run, pull, read | none — Tizen, ADB and iOS device skills are the analogues, and none covers FTP | `ps4-console-loop` | ours |
| The GPU path through Piglet | none; OpenOrbis sample, OpenGNM guides and port notes only | `ps4-gpu-piglet` | ours, and it exists because four traps here have already cost runs |
| Audio chain: decode, resample, 10-band EQ, limiter | `shortwavlabs/dsp`, `dsp-engineer`, `audio-performance-debug` | `ps4-audio-video-decode` | **covered as of 2026-11-26**, from the second project's console runs; keep the public DSP skill in reserve for the resampler maths it does not cover |
| Video: `libSceAvPlayer`, sync, subtitles | `jetson-video-pipeline` (codec pipeline), `kodi-playback-stalls` (stall triage) | `ps4-audio-video-decode` | **covered as of 2026-11-26.** It states the AvPlayer behaviour in procedure form; §9 still owns our measured lines |
| Finding the cause of a wrong frame or a failed run | `systematic-debugging`, `diagnosing-bugs`, `root-cause` — many, all web/server-shaped | `ps4-fault-triage` | **ours as of 2026-11-27.** The public family owns hypothesis discipline; none of it knows that a timing symptom cannot be seen from the host, or which bisection the two binaries give you free |
| Closing a round so the record stays true | `close-the-loop`, `readiness-report`, `completion-gate` — all assume a commit, a PR and CI | `round-closeout` | **ours as of 2026-11-27.** The public shape is git-shaped; ours is gate, generated status, three appended rows, one package |
| Deciding acceptable / good / exceptional | design-critique and P0-P4 ladders, `definition-of-done` | `quality-bar` | **ours as of 2026-11-27.** The ladder decides *done*; nothing public defines three levels per kind of work with one checkable difference each |
| Noticing mid-work that you are the cause | `root-cause-map`, `critique-loop`, `systematic-debugging` — all assume you can step back | `self-correction` | **ours as of 2026-11-27.** The three lines, the last-known-good artefact and the three-attempt stop are this project's |
| One token set for a primitive canvas | web design systems, CSS token sets | `design-system` | **ours as of 2026-11-27.** The shell anchors, `ui_px()`, the ramp and a built/specified status column have no public analogue |
| Authoring a skin against measured contrast | theme-generation skills; contrast checkers as tools | `theme-authoring` | **ours as of 2026-11-27.** Six roles, four thresholds, the hardest frame and the palette contract |
| Specifying a feature before code | `spec-writer`, PRD skills (stakeholders, priorities) | `feature-spec` | **ours as of 2026-11-27.** The acceptance table has a claim level per row, and the state table names screen words |
| Comparing two console models | device-matrix testing, browser-grid tools | `cross-model-testing` | **ours as of 2026-11-27.** Same package, same steps, ms **and** vsyncs, no ratio from one row |
| `intent-to-concept` | v149's home screen answered a question nobody asked; the icon was changed without permission; an identity report was answered with spacing | no — the standing direction says what to keep, not how to hear a picture | creative-direction and brief skills exist for agencies; none turns a person's five sentences into a testable concept with three checks | yes — one question, never five; ask for the picture, not the solution | **accept**, Method (3 of 4) |
| `felt-experience` | six screens at `good` and the owner's report was "no longer looks like the same project"; three animated touches that read as noise; the idle state never looked at | no — every rule here measures the artefact, none measures what a person notices | UX-heuristic and delight skills are web-shaped and stop at "is it usable"; the silence test, the surprise budget and the reader list are this project's | yes — four of five tests, one finding each, polish past that needs the owner | **accept**, Judgement |
| Claim and evidence discipline in general | `verification-before-completion`, `verify-before-done`, `verification-gates`, the P0-P4 definition-of-done spec, "four verdicts instead of done" | **none, deliberately** | **do not write.** Owned publicly, in better-maintained form than a copy here would be. This project's console-specific half is already a hard rule plus the `build-proof` skill: prove the artefact came from the source you just edited. Cite the public ones; do not restate them |
| Memory ceilings (G1), input latency (G4) | `godot-platform-console` partially, nothing numeric | none | **do not write.** No incoming skill carries our ceilings, and a copy would drift |
| Setting a product name as lettering (weight, kerning, depth) | none — typography writing exists, no agent playbook | `ps4-wordmark-lettering` | ours; prevents the doubled-image fake bold and the 1 px L-A gap this project actually shipped |
| Making one line of a lockup lead | none | `logotype-hierarchy` | ours; prevents a name shipping as a caption under its own descriptor, which happened in v151 |
| Fact-checking a batch of claims (G14) | `citation-needed`, `verified-research`, `deepdive` | none | **do not write.** `docs/AGENT-PRACTICE.md` already holds the method and its one result |

## The admission test

A job gets a playbook when it is done more than once and has a failure a
first-timer would repeat. Four questions, and a "no" to any of them means no
playbook:

1. **Name the failure it prevents, and the round it shipped in.** If the answer
   is "general good practice", it is a preference, not a playbook.
2. **Is it already a rule with a number?** Then it is a rule, and a second copy
   drifts.
3. **Is a maintained public skill already doing it?** Then cite that skill and
   keep ours only if it carries a fact the public one cannot know — a console, a
   gate, a measured trap.
4. **Does it say when to stop?** Every playbook here ends in an evidence boundary
   and the ones about finding faults end in a stop rule. A procedure with no
   stopping condition is advice.
5. **Can a stranger use it, and can you predict how they will use it wrong?**
   Added 2026-11-27, and it applies from that date forward — the earlier
   admissions are not re-opened, because a question added afterwards does not
   retroactively fail work that was already carrying its evidence. It asks for
   the recovery-method test in `crossing-gate`: a playbook that only works with
   its author in the room is a memorandum, and one whose misapplication you
   cannot name has not been thought through to the point where it can be handed
   over.

Two budget rules, so the set cannot grow by accretion:

- **A Method playbook needs a named failure from this project's record, and the
  segment is capped at six.** Method skills are the ones that can be written
  without evidence, which is exactly why they are the ones that proliferate.
  The 2026-11-27 round spends two — `self-correction` and `feature-spec` — and
  the cap is reached, so the next Method skill admitted here must replace one.
  *(Amendment, 2026-11-27: the rule read "at most one Method playbook per
  round" until this round, when the owner named both and the record carried both
  failures — an inert prompt that a spec would have caught, and a swapped
  argument that a brake would have caught. The count rule replaced the per-round
  rule because a per-round limit cannot express "this segment is full". The cap
  moved from six to seven for `task-tiering` and to eight for
  `intent-to-concept`, and the rule that now bounds it is new: **the cap may
  move at most once every two rounds, and only for a skill the owner named or
  a failure the record names.** Without that, a cap is a formality.)*
- **Platform playbooks arrive only with console evidence.** A platform skill
  written from a manual is a rumour with headings. No platform playbook was
  added this round.

## The four verdicts, 2026-11-27

The last audit named four holes and left them open on purpose. All four were put
through the test above before anything was written.

| candidate | Q1 failure it prevents | Q2 rule? | Q3 public? | Q4 stop? | verdict |
|---|---|---|---|---|---|
| `ui-screen-authoring` | Archive and Files rebuilt by imitation; the Settings screen as one flat column; a sample string shipped as an empty state | no — the shell, ramp and focus rules are not numbered rules | partly (`frontend-design`, `ui-design`): shape only, nothing about this shell | yes — the minimum render set and the evidence boundary | **accept**, Craft + Judgement. The one Craft playbook that describes making a screen rather than an element of one |
| `package-rollback` | no written way back; rollback hashes only as prose in the ledger; a build promoted on a gate | no — G6 covers config migration, not recovery | partly (`rollback`, `release-rollback`): deployment-shaped, no fake-signed PKG, no `/data` | yes — the revert order ends in a check list, and a failed revert stops | **accept**, Delivery + Assurance |
| `hardware-test-log` | fourteen packages built and unrun; "works on the console" from a build that never left the host; model results assumed across base and Pro | no — the ladder is a habit here, not a numbered rule | the ladder only: `verification-before-completion`, `verify-before-done`, P0-P4 | yes — one probe per run on failure, promotion only on a row | **accept**, Assurance + Method. Spends the round's one Method budget |
| `release-checklist` | a release page described as tested when it was only built; digests retyped from prose; no fallback named | no — the delivery rules cover the file name and the upload, not the notes | partly (`release-checklist`): CI-shaped, assumes tags and changelogs | yes — no publishing until every line has a command and a hardware row | **accept**, Delivery |

None duplicates a public skill's *content*. Each keeps the part the public
ecosystem cannot own: this shell's anchors, this console's revert, this
project's claim levels, this repository's release wording.

## The eight admitted 2026-11-27, foundation round

The owner's bar for the round was that every step has a governing skill and a way
to judge quality. Six candidates came out of the audit and passed the test; two more came from
the owner naming the human half of the work, and passed it too.

| candidate | Q1 failure it prevents | Q2 rule? | Q3 public? | Q4 stop? | verdict |
|---|---|---|---|---|---|
| `quality-bar` | `SQ SHUFFLE` drawn over an inert key while every render "looked right"; nothing separated good from exceptional | no — "impressive" was a requirement, never a checkable one | general design-critique and P0-P4 ladders exist; none defines three levels per kind of work here | yes — the one-idea rule and the lowest-satisfied-level rule | **accept**, Judgement. The skill that makes "impressive" measurable |
| `self-correction` | a swapped `ui_text_clip` argument that drew nothing; the instinct to adjust the layout instead of reading the signature | no — G2 is a crash runbook, not a mid-work brake | `root-cause-map`, `critique-loop`, `systematic-debugging` own cause-finding; none owns "you are the cause, stop" | yes — three attempts, then revert and report | **accept**, Method (1 of 2) |
| `design-system` | a 26 px radius on one page and 14 on the next; a `(UiPaint){…}` in a screen; the same component drawn twice | no — the ramp is a header, the spacing scale is prose in a playbook, the materials were in a third place | web design systems assume CSS; none carries this shell's anchors, `ui_px()` or a status column separating built from specified | yes — "a token for one screen is a literal with paperwork; refuse it" | **accept**, Craft |
| `theme-authoring` | six skins, a 0..15 key, OBSIDIAN's `faint` at 4.4; "custom themes work" said while the palette was constants | no — G6 is migration, not colour | theme-system skills exist for web; none computes WCAG against a baked room or checks a white picture | yes — five palette checks before the sentence is allowed | **accept**, Craft |
| `feature-spec` | four features re-scoped from memory for rounds; an empty state drawn from a fixture; a mode key with no behaviour | no — the plan of record is where, not what | `spec-writer`, PRD skills are product-shaped (stakeholders, priorities); none requires an acceptance table with a claim level | yes — no code before the table exists | **accept**, Method (2 of 2) |
| `cross-model-testing` | "it works on PS4" from a Pro run; a base console that quietly settles at step 3 | no — `hardware-test-log` has the row, not the comparison | device-matrix testing exists; none knows these two consoles or this quality ladder | yes — no ratio from one row, no ratio across steps | **accept**, Assurance |

Rejected in the same pass, so a later round does not write them: a **claim
ladder** (public, and `hardware-test-log` owns the console half), a **flash
policy** (the account skill `photosensitive-safe` owns the thresholds; cited from
`DESIGN-SYSTEM.md` §5 rather than copied), a **motion playbook** (the account
skill `motion-phrasing` owns phrase-level motion; the project half is a token
table, not a procedure), and an **accessibility playbook** (contrast is a theme
role check and a critique finding; a third copy would drift from both).

## How they behave as one system

The chain is the answer to "thirty-four documents or one method":

```
feature-spec ─ quality-bar (declare the level)
   └─ design-system → ui-screen-authoring / theme-authoring
        └─ ps4-screen-render → ps4-screen-critique / ui-set-consistency / ps4-state-matrix
             └─ quality-bar (assign the level)
                  └─ pending row in hardware-test-log
                       ├─ passed → package-rollback → release-checklist
                       └─ failed → ps4-fault-triage (one probe, three-fix stop)
     self-correction ── any disagreement, any step ──→ compare, fix once or revert
     cross-model-testing ── two rows, then one ratio ──→ release-checklist
round-closeout ── gate, three appends ──→ release-checklist (only with a rollback entry)
```

Every playbook names the one before it and the one after it in its own "where
this hands off" section, so loading any one of them points at the next. A step
with two owners is a defect in this map, not a preference.

## What "complete" means here

Thirty-eight playbooks, seven segments, one register for the account tier, one
load order, and every join named. A job
gets a playbook when it is done more than once and has a failure that a
first-timer would repeat, and it survives only while it names a failure the
public ecosystem cannot name. Every step in a round has exactly one owner and one
way to be judged: `quality-bar` for the level, the segment's own playbook for the
procedure, and `hardware-test-log` for what may be claimed.

## Amendment, 2026-11-27 (the crossing)

The owner stopped the report and corrected the frame, and the correction turned
out to be an engineering one: **every test in this repository measures the
carrier.** The package builds, the render matches, the gate passes, the log line
exists, the string is on screen. None of them measures the thing that was
supposed to cross. `SQ SHUFFLE` is the proof — a label that survived every
render since v147 over a key that never existed, because the render is a test of
the label.

**One playbook admitted, Judgement.** `crossing-gate`: the one-way rule, why a
maker's own run is not evidence for anyone else, why N identical runs are one
observation (cited to NIST TN 1297's repeatability/reproducibility split and the
NC3Rs pseudoreplication rule, not restated as a discovery), the witness with
standing and a recovery method instead of a disinterested one, the
tag-without-reason audit, the discard layer, and the three verdicts. It passes
all five questions: the failure is `SQ SHUFFLE` and fourteen unrun packages; no
numbered rule covered it, which is why G16 now exists as the one-line version;
public skills own the pieces (WCAG 4.1.2, conflint CL002, the zsh-lint reason
rule, Aegis's `needs-verification`, ISO 9001 clause 8.7) and none owns the audit
over this repo's labels; it ends in a stop rule at two failures; and its
misapplication is predictable — reading the dump and calling the finder an heir.

**Three existing playbooks corrected, none rewritten.**

- `hardware-test-log` gained the fourth word, **decided**, with its three fields.
  The pending list was reading as debt, which is what pushed "built" toward
  "done"; naming the state honestly makes the archive legible.
- `quality-bar` now says what `provisional` is: the same state, confirmed only by
a stranger inheriting the decision, never by the author looking again. A second
  look by the maker is repetition, and repetition is not replication.
- `task-tiering` gained the misapplication test in its definition of a concept,
  and the line that a tier ladder is not a trend — the failures left no row, so
  the upward line is survivorship, not improvement.

**What was eliminated, and it was the largest thing on the table.** The name
"grand wisdom", and the claim that the same question is being asked at an
altitude where nobody can answer it: six role-framed passes of **one model**
rejected it the same way, because the criterion needs a witness and the altitude
is defined by having none. *(Corrected 2026-11-28: the six were six fresh contexts
of the same assistant with a tradition assigned in the prompt, not six traditions.
That makes it one observation in six voices — see `docs/AGENT-PRACTICE.md`, "What
a spawned agent is". The objection itself stands; its weight is smaller than the
word "independent" implied.)* The **disinterested witness** was eliminated too — it is the wrong
instrument, since a party with nothing at risk can only be persuaded. And
**repetition as evidence** was eliminated outright, which is why the third
verdict needed a named settler rather than a second run.

**What survived, in the smallest form it can take:** the thing that crosses is
not the thing that is kept, the reason is the part that does not travel by
itself, and the only honest certificate comes from someone who was not there
when it was made.

## Amendment, 2026-11-26

Ten skills arrived from a second PS4 project (`ps4-sdk-api-surface`, `ps4-pad-input`,
`ps4-fs-paths`, `ps4-dialogs-ime`, `ps4-net-http-ssl`, `ps4-app-install-tiles`,
`ps4-audio-video-decode`, `ps4-web-browser-dialog`, `ps4-web-engine-ceiling`,
`ps4-linux-build`). The map above said two of those jobs - audio and video - would
never get a skill here. That was right about writing one from scratch and wrong as a
blanket: written elsewhere, run on hardware, and tagged measured/borrowed/assumed, they
are worth having. The verdicts above are amended rather than deleted, and G1/G4 keep
theirs because no incoming skill carries our numbers.

## Amendment, 2026-11-26 (the set, and the states)

Two more playbooks, both from a defect rather than from a gap in the list.
`ui-set-consistency` exists because Archive and Files spent six versions on the
old plaque chrome while the other four screens moved onto the shell.
`ps4-state-matrix` exists because a screen is judged on the fixture that looks
good. Public precedent for both is web-shaped (`AntreasAntoniou/visual-qa`,
`EnchStyle/ui-ux-audit-skill`, `mblode/agent-skills`); the shape is borrowed, the
anchors and the preview commands are this project's.

## Amendment, 2026-11-26 (lettering)

`ps4-wordmark-lettering` and `logotype-hierarchy` joined after the owner asked for
the letter-design techniques and for skills to carry them. Both name a failure
that shipped here, which is the test this document sets.

## Amendment, 2026-11-27 (method: discipline and problem solving)

The owner asked whether discipline and problem solving are skills in their own
right here, and told me to segment the set, list it, research it, re-evaluate,
gather, amend the theory and run another round - in that order.

Research found discipline and problem solving to be crowded public fields, none
of it about a console, a gate, a nine-second install loop or a 960x540 floor.
Gathered two playbooks from this project's own record: `ps4-fault-triage` and
`round-closeout`. Rejected the claim ladder itself, on the new admission question
3, and recorded the rejection in the domain table so a later round does not write
it after all. The second pass over the web then found four holes, named them, and
left them open.

## Amendment, 2026-11-27 (the four holes close)

The owner asked for the four playbooks, built as one connected system, and then
applied to the two screens that were still waiting. All four were admitted on the
test above; the table of verdicts is above them.

**What the theory gained, and what it lost.** It gained a Craft entry point — the
segment no longer starts with three playbooks that all describe an element rather
than a screen — and a Delivery with a reverse gear. It lost the assumption that a
gate is a finish line: `hardware-test-log` makes "built" a rung that has to be
climbed past, and `release-checklist` will not accept a release whose row stops
there. The assurance seam that the last audit left unowned — nothing checked the
packaged file set — is now held by `release-checklist` checks 2-5: bytes and
hashes read from the file, and the build id read back out of `eboot.bin`.

**What was applied, and what that exposed.** The Settings screen was one column of
ten rows in no order; it is now nine pages with a page key and a per-page row
walk. The Pictures screen had a demo string where an empty state belongs, and no
metadata at all under the plate. Both were found by composing them from
`ui-screen-authoring`'s checklist rather than by looking at them again — which is
the argument for writing the procedure down.

**What was open then, and where it went:** the palette-to-skin wiring, the
per-element overrides, the missing `THEME-RECIPE.md` and the missing base-PS4 row
were all closed *as specification* in the foundation round below. None is built.

## Amendment, 2026-11-27 (the foundation round)

The owner stopped all feature work and asked for the foundation first: audit what
is weak, give every job a governing skill, define the three quality levels so
"impressive" is checkable, close the specification gaps, and grade the current
screens honestly. No package.

**What the audit found first, because it changed the order of everything:** the
Music screen draws `SQ SHUFFLE` and `src/` contains no shuffle. That is a
blocker by `ps4-screen-critique`'s own definition, it has survived every render
since it was drawn, and it is the clearest possible argument for both
`quality-bar` (nothing graded the screen) and `feature-spec` (nothing specified
the key). The full ranked list is `docs/FOUNDATION-AUDIT-2026-11-27.md`.

**What the set gained.** Seven playbooks, four specifications, one token file:

- `task-tiering` (Method + Judgement, and first loaded) — four tiers with entry
  criteria, the transcendence test, and the rule that transcendent is
  *provisional until something inherits it*. It tiers every item on the audit
  list below.
- `intent-to-concept` (Method) — the five sentences a person actually gives, the
  concept with its three tests, the disappointment list as acceptance checks,
  and the procedure for a report that arrives as a feeling.
- `felt-experience` (Judgement) — the three-second, thumbnail, describe-it,
  silence and surprise-budget tests, and the human column of every grade.
- `quality-bar` (Judgement) — three checkable levels for five kinds of work, the
  one-idea rule, and the rule that the lowest unsatisfied cell sets the grade.
  It graded all six screens in its first use; two are `acceptable`.
- `self-correction` (Method) — the brake for when the work itself has drifted.
- `design-system` (Craft) — the procedure for a token set that now has a single
  home (`docs/DESIGN-SYSTEM.md`) with a status column.
- `theme-authoring` (Craft) — tied to `docs/THEME-RECIPE.md`, which now exists.
- `feature-spec` (Method) — nine sections and an acceptance table with a claim
  level per row; `docs/FEATURE-SPECS.md` is its register.
- `cross-model-testing` (Assurance) — base and Pro as two machines, one ratio
  only when both rows exist.

**What changed in the theory.** The Method budget moved from "one per round" to
"a named failure and a segment cap of six", and the cap is now reached. The map
gained the rule that a step with two owners is a defect. `AGENTS.md` gave up its
28-row skill table to stay under G9: the table is a register, the rules file is
the law, and the register lives in `docs/SKILLS-README.md`.

**What is still open, and is code, not paper:** the palette does not read the
skin; overrides do not exist; motion is a table with no implementation; the theme
key accepts 0..15 for six skins; OBSIDIAN's `faint` is 4.4:1; the Music prompt is
inert; the Settings tab labels are 8 device px at 960; and there is still no
hardware row for any build after v138.

The admission record for the six is above, including the four candidates rejected
so a later round does not write them.

## Amendment, 2026-11-27 (the carriers, and the rebuild)

The owner asked for the loose ends worked out and for the system to be reproducible
and teachable, and added the correction that a skill has to be rebuilt over and
over again across a lifetime to be held at all. Three things came of it, and only
one of them is new prose.

**1. A false claim in this document, found by applying its own doctrine.** This
register said, and still says, that *every playbook names the one before it and
the one after it in its own "where this hands off" section*. On 2026-11-27 that
was true of fourteen playbooks and false of twenty-four. The claim had been
written from the ones that had the section and generalised to the set — the exact
defect class the set exists to catch, in the document that defines it. The fix
keeps the claim and supplies the carrier: all thirty-nine now have the section,
written from the load order above, each with **From / To / The join / Stop**.

**2. The claim is now a check, not a sentence.** `tools/check-skills.py` runs in
`make check` and fails when a playbook lacks frontmatter or its hand-off, when a
playbook is missing from this register or from `SKILLS-README.md`, when the count
moves without the prose moving, or when `docs/skills/all-skills.md` is stale
against a fresh pack. `make skills` regenerates the packed copy from the sources,
so the installable file cannot drift from the playbooks it claims to contain.
This is the cheap file-inventory test, and it exists because a self-referential
documentation claim is exactly the kind that goes quietly false.

**3. The set gained a teaching artefact, not a playbook.** `docs/TRADE.md` holds
the spine, five abilities in dependency order, a museum of ten real defects with
the rule each produced, five exercises and a four-part exam. It is not admitted
to the thirty-nine: a playbook is a procedure for a job, and this is the shape of
the trade the procedures belong to. The Method segment is unchanged at eight, and
the admission test was not spent.

**What the rebuild correction changes here.** The verdicts stay three, but a
verdict now has a lifetime. **Verified** and **failed** are statements about a
package on a firmware on a date; **decided** already carried a settle condition.
All three now age: `docs/HARDWARE-TESTS.md` gained the **stale** state, and
`docs/TRADE.md` §6 sets the interval — re-derive at a quarter of the period the
claim has to last, rebuild one artefact from scratch each quarter, and add one
museum entry per round that ships a defect. The reasoning (skill decay, the
spacing effect, the deliberate-practice replication, 温故知新 and *chazara*, and
ISO/IEC 17024's time-limited certification) is stated there with its citations and
marked decided rather than measured, because none of it was measured on this
console.

**What is still open.** No human has sat the exam. `docs/TRADE.md` says so in its
evidence boundary, and until someone does, the teaching artefact is a well-formed
instrument rather than a demonstrated transfer — which is the doctrine applied to
itself.

## Account skills amended from this audit (2026-11-28)

Five of the account skills now carry dated sections written from failures this
record produced, so a future chat loads the lesson instead of re-learning it:
`build-proof` (the package variant of the stale tell, and its inversion),
`ps4-pkg-build` (conformance: the 13-key sfo, the `FORMAT` gap, the two keys that
must never be written, the sfo type codes, the clean-rebuild evidence),
`definition-of-done` (two consecutive byte-identical runs, ranges not points, a
hand tally is a claim), `notes-system` (the five failure shapes of a record, quote
vs state, checker noise), `adapting-skills` (the four signatures, and how a skill
is credited or found unread).

**Saved on the second run:** `follow-the-rules`, with the four ways an obedient
turn still goes wrong (the rule edit that breaks the rule, the unchecked number in
your own summary, the checker counted as evidence, and the boundary nobody wrote
down when a standard was adopted).

**Also added 2026-11-28:** `constructive-perfection` — the general form of the same
method with no project attached, written at the owner's request as the term for
what this record has been calling "perfect": a standard constructed for the
existence the thing will be used in, and judged by whether it holds there.
