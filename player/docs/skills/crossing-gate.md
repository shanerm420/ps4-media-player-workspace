---
name: crossing-gate
description: State what crossed and who is on the far side before writing any claim - the maker's own run is not evidence for anyone else, N identical runs are one observation, and every label, key and badge must name the code path or source that makes it true or be removed. Use before any status sentence, any hardware row, and any round that adds a string, a config key or a promise.
---

# The gate is a crossing, not a checkpoint

Every test in this project measures the **carrier**: the package builds, the
render matches, the gate passes, the log line exists, the string is on screen.
None of them measures the thing that was supposed to be carried. That is not a
gap in the tests; it is the shape of the problem. The thing goes over a boundary
the maker does not cross, and only the far side can say whether it arrived.

This playbook is that correction, in the only form that is useful here: what a
sentence may claim, who may settle it, and what to do with a label whose reason
did not travel.

## The failure it prevents

- **`SQ SHUFFLE`, drawn for a dozen versions over a key that does nothing.** The
  prompt is a tag. The shuffle is the thing. Only the tag ever shipped, and every
  render confirmed the tag. This is the whole doctrine in one string
  (`src/ui_app.c:532`, `docs/FEATURE-SPECS.md` §3).
- **Fourteen packages called "built"** (v140-v153). True, and a statement about
  the carrier only. Nothing in it says the app runs.
- **"It works on PS4" from one Pro run** — a claim carried across a machine
  boundary it never crossed.
- **Three identical runs quoted as three observations.** They are one
  observation of one machine being consistent with itself.

## 1. The one-way rule

A claim about a crossing can be filed only by the far side. Three corollaries,
each one a rule here:

**(a) The maker's own run is evidence about the maker's machine, and about
nothing else.** It is not nothing — it is the reason a row exists — but it
cannot be promoted into a statement about the app, another console, or the next
build.

**(b) Repetition is not replication.** N runs of the same configuration at the
same step are one observation. A second independent observation needs a changed
variable, a changed observer, or a changed machine. This is standard metrology,
not ours: *repeatability* is agreement under the same conditions "including the
same observer", *reproducibility* needs changed conditions (NIST TN 1297, VIM
terminology), and treating repeated measurements of one unit as independent is
*pseudoreplication* (NC3Rs experimental-unit guidance). Cite those; do not
restate them as a discovery.

**(c) A simulated crossing is not a crossing.** Running the same frame a
thousand times costs nothing and risks nothing, so it cannot produce the
evidence a single real crossing produces. This is why "we tested it thoroughly"
is not a stronger sentence than "one row exists".

## 2. The witness: standing, not neutrality

The old instinct was a disinterested witness, and it is the wrong instrument. A
disinterested party has nothing to lose and no method; they can only be
persuaded or not.

A claim is settled by a witness with two properties:

1. **Standing** — something of theirs is at risk if the claim is wrong: their
   release, their console, their name on the row.
2. **A recovery method** — they can do it again from the written procedure,
   without the author present and without asking a question.

**The test, and it is one test:** hand over the file, not the machine. If they
need you in the room, the carrier crossed and the thing did not. `agent-brief`
is this test in document form; a hardware row is this test in evidence form.

## 3. The three verdicts

Two verdicts is what pushes people to overclaim: unverified work has to be
called either done or broken, so it gets called done. There are three.

| verdict | it means | what it requires |
|---|---|---|
| **verified** | a witness with standing and a recovery method reproduced it, and the row says which | the row, with model, package and date |
| **failed** | it was tried and did not do what was claimed | the log line that shows it, in the same turn |
| **decided** | it was acted on, it is not verified, and it is still worth shipping | a **settle condition**, a **named settler with standing**, and a **reversible cost** |

**Decided is a verdict, not a debt.** Every "built, not run" row in
`docs/HARDWARE-TESTS.md` is decided. Writing it as decided is honest and lets
the next round plan around it; writing it as done is a lie and writing it as
broken is a different lie. The three fields are what stop "decided" becoming a
place to hide: no settle condition means no verdict.

Partly public, so cite rather than invent: Aegis's `verification-before-completion`
has `needs-verification`, and ISO 9001 clause 8.7 allows acceptance under
concession with the deciding authority recorded. Neither requires the settle
condition and the named settler; that pair is this project's addition.

## 4. The tag-without-reason audit

**Rule: every string, key, badge, status label and documentation claim must name
the code path or the source that makes it true. If there is none, it is
`TAG-NO-REASON`, and there are exactly two outcomes: build the path, or remove
the tag.**

Run it on:

- every UI string with a verb or an action in it (`SQ SHUFFLE`, `SHUFFLE`,
  `PAGE`, `SAVE`) — the path is the handler that runs;
- every config key — the path is the read that changes behaviour;
- every status word in the docs (`built`, `verified`, `supported`, `stable`) —
  the path is the row or the measurement;
- every promise in a spec — the path is the acceptance check.

"Leave it, it is harmless" is the exact sentence that let `SQ SHUFFLE` survive
every render since v147. A tag with no reason is not harmless; it is a claim the
next reader will build on.

Partly public: WCAG 4.1.2 requires a control's name and role to be
programmatically determined; conflint's CL002 flags config values never read;
the zsh-lint rule policy requires every shipped rule to carry its reason. None
of them audits a repository's labels against its code. That audit is ours, and
it is a script before it is a habit.

**Why this is not just lint.** The heirs keep the tag and discard the reason.
Cervantes' characters burn Grisóstomo's papers and keep a few stolen sheets; the
extirpators burned the mummies and scattered the ashes in the rivers so they
could not be reassembled; a refuted treasure survives only in the shape its
enemies gave it. The record therefore over-represents what is durable and
under-represents why it was there. Expect that in this repository too: the
surviving artefact is not the surviving intent.

## 5. What the record will always be missing

Every removal gets one line, with its reason, in `docs/LEDGER.md` — not because
the file needs to be long, but because the reason is the only part the next
reader cannot recover from the artefact. A removed constant leaves a gap; a
removed reason leaves a confident wrong guess.

**An orphaned artefact is not an heir.** A wheel-figure nobody can explain, a
package with no row, a config key with no reader — whoever picks these up is a
**finder**, not an heir, and a finder's best verdict is *decided*. Do not let a
later round read the dump and call it inheritance.

## 6. The stop rule

Two failures on the same claim without a changed variable means the claim is
**decided**. Write the row, name the settle condition, stop. A third identical
run is not evidence; it is the same observation with a longer story.

## 7. Where this hands off

- **From:** `hardware-test-log` (the level a row earns), `quality-bar` (the
  grade and its provisional state), `round-closeout` (the stale-claim sweep).
- **To:** `hardware-test-log` rows written with a verdict, `release-checklist`
  (which words may appear in a release note), `feature-spec` (run the tag audit
  when a string or key is specified, not after it ships), `agent-brief` (the
  recovery-method test in document form).

## Evidence boundary

This playbook decides one thing: the strongest sentence the evidence allows, and
who is allowed to say it. It cannot make a thing work past the boundary its row
names. A verified row is verified for that package, that console, that date and
those checks — and for nothing else.
