---
name: self-correction
description: Notice mid-process that the work is going wrong, stop before touching anything else, write down what was expected against what happened, compare with the last known-good state, then fix forward once or revert - never keep going on a guess. Use the moment a render, a gate or a number disagrees with what the code was supposed to do.
---

# Stop before the next edit

The instinct when something is slightly wrong is to adjust it and keep moving.
That is how three small guesses become one unexplainable diff. This playbook is
the brake: it names the signals, the three lines that must be written, the
comparison to the last known-good state, and the choice between fixing forward
and reverting.

It is not fault triage. `ps4-fault-triage` and `root-cause-map` (account skill)
are for a cause you do not know and a defect you cannot reproduce. This one is
for the moment you *are* the cause: the work you are doing has visibly drifted
from what you intended two edits ago.

## The failure it prevents

- **The guessed fix that ships.** `ui_text_clip()` was called with its step and
  max-width arguments swapped this round. The note line drew nothing. The
  tempting next move is "make the box wider" — three edits later the layout is
  different and the bug is buried under the fix. The correct move was to read the
  signature. The render said "nothing drawn"; the signature said why.
- **Two changes, one mystery.** A behaviour changes after two edits and neither
  can be blamed alone, so both stay and the record is wrong.
- **The diff that grows.** A one-line fix becomes a refactor because each step
  chased the previous step's side effect.
- **Silent drift from the last good state.** No one notices the screen, the gate
  or the frame time has been worse for three rounds, because nobody compared.

## 1. The signals

Any one of these is a stop, not a note:

- A render does not show what the code plainly says it draws.
- A gate row that passed before now fails, and the change was elsewhere.
- Two numbers are identical when they should differ — the tell that a change did
  not take effect or is not compiled (`build-proof`).
- You are about to try the same fix a second time with a small variation.
- The diff contains something the request did not ask for.
- A claim needs a qualifier to stay true ("it works, except…").
- A test cannot fail, or the check you are relying on cannot see the thing.
- You cannot say in one sentence why the last edit should have worked.

## 2. Three lines, written before the next edit

Into `docs/LEDGER.md` as a row, or into the scratch note if the round is not yet
worth a ledger row:

```
expected: the page note draws at 24 px under the rows
observed: nothing drew, and the row wash still ends where it did
changed since last good: ui_text_clip(step, maxw) call added; no other edit
```

If the third line cannot name a single change, the state is already entangled
and the answer is §4's revert.

## 3. Compare with the last known-good state

The comparison is against an artefact, never against memory:

| what changed | what to compare |
|---|---|
| source | `BUILD_ID`'s source hash, and `git diff` against the last green gate |
| frames | `one-shot.bmp` MD5 for the screens this change touched, and one it did not |
| gate | the last `make check` output, not "it was green" |
| console numbers | the last `HARDWARE-TESTS.md` row for the same model |
| docs | the last correct count/range, from the code, not from the doc |

`docs/KNOWN-GOOD.md` is the register of states that are allowed to be called
known-good. If the drift started before the last known-good entry exists, say so
and treat the last green gate as the reference.

## 4. Fix forward, or revert

Decide with one question: **is the cause known and single?**

- **Known and single → fix forward, once.** Read the signature, the log line or
  the frame; make one change; re-render or re-run the *same* check. If the check
  still fails in the same way, you did not fix the cause — go to revert.
- **Unknown, or two changes entangled → revert first.** Go back to the last
  known-good state (`package-rollback` for a package, `git checkout` for source),
  confirm the symptom is gone, then re-apply the intended change alone. A revert
  is cheaper than an explanation you do not have.

After either path: write the decision in one line — `fixed forward: argument
order; note draws` or `reverted: two edits, neither blamed`.

## 5. The stop rule

Three attempts at the same symptom is the limit. On the third failure, revert to
the last known-good state and report it at the level the evidence allows. A
reverted round with a clear record is a good round; a fourth guess is how a
console trip is wasted and a rule gets weakened.

If the symptom is only visible on hardware, one probe per run (`ps4-fault-triage`)
and the round pauses for the owner rather than guessing across installs (G2).

## 5b. Re-tier before the fix

A correction is also a decision about size. Before the first fix attempt, re-run
`task-tiering` §5 on the task: a symptom that needs the schema, a second
subsystem or a new contract has grown a tier, and the fix must carry that tier's
ceremony. A symptom that is one wrong argument has fallen to Basic, and the fix
should be one line with no design pass.

Write the change next to the three lines:

```
tier: standard -> basic (one argument order; no contract changed)
```

Then fix at the new tier. A correction made at the old tier is either
under-engineered (the big one fixed as a line) or over-engineered (the line
fixed as a project), and both are recorded in the same place.

## The record comes before the repair

**The failure this exists for, 2026-11-27.** A GPU tool was built, installed and
crashed on the console (`CE-34878-0`, empty log). The next step taken was to open
the source and start changing the boot sequence. Nothing had been written into
the manifest, the problem appendix, the ledger or the open questions first, so the
work was unrecorded, unreviewable and unquotable - and the owner stopped it,
because the manifest is the system, not a diary kept when convenient.

**The order, every time:**

1. **Write it down before you fix it.** The state block (§2), the problem appendix
   (cause candidates, ranked), the ledger (one row, same turn), and the open
   question with the test that would settle it. Claim levels attached: what was
   seen on hardware, what is a hypothesis.
2. **Name the recorded fact the fix tests.** If the manifest already holds the
   question - as it did here, open question 12b about SDL and a second presenter -
   quote it. A fix that walks into a known open question is a fix that has not read
   the record.
3. **Copy a working example, do not re-derive a boot sequence.** The packages that
   have run on this console are the specification. Diff against one of them and
   carry its recipe across.
4. **Only then change code**, and log what changed and why in the same turn.

**Skills are procedure, not permission.** A skill that tells you how to build does
not license skipping the record that says why. If a playbook and the manifest
disagree, the manifest wins and the playbook is amended.

**Stop:** you cannot name the manifest line the change serves, or the failure is
not in the ledger yet. Then the next action is to write the entry, not to edit
code.

## What following the rules looks like from outside

The account skill `follow-the-rules` carries this in full; the test lives here so
it travels with the repository. Each characteristic exists because its absence
shipped a defect.

| Characteristic | What it looks like | The failure it prevents |
|---|---|---|
| Citation, not memory | "§2 says v4, gate 18/18; §10 12b is open" | Re-deriving what the record settled |
| Record first, then repair | appendix and ledger before code | untracked fixes |
| Name the tested fact | "this step tests K8" | changes aimed at the wrong layer for three rounds |
| Research before deciding | dated sources in the register | guessing at documented behaviour |
| Copy a working example | diff against what runs | losing a prerequisite nobody remembers |
| Decision, evidence, claim level | "adopted, because A/B/C; hypothesis" | confidence outrunning evidence |
| Same-turn ledger row | one row per attempt, ruled-out lines included | rejected ideas returning |
| Gate grows with the failure | a named check the day the class appears | the same defect passing next week |
| Explicit retraction | "the 12b observation is retracted" | false evidence becoming lore |

**Stop:** you cannot cite the section, or the failure is not in the ledger yet.

## 6. Where this hands off

- **From:** any making playbook — `ui-screen-authoring`, `design-system`,
  `theme-authoring`, `ps4-audio-video-decode` — the moment its check disagrees.
- **To:** `ps4-fault-triage` if the cause is unknown and reproducible; `build-proof`
  if the suspicion is a stale artefact; `package-rollback` if the state to return
  to is a package; `hardware-test-log` to record the failed attempt.
- **Never:** silently. A correction that is not written down is indistinguishable
  from luck, and the next round repeats it.

## Evidence boundary

A correction proves the symptom is gone from the artefact you re-checked. It does
not prove the cause was the one you named unless removing the change restores the
symptom and restoring it removes it again — the confirmation rule from
`root-cause-map`. Anything not re-checked is still unknown, and is reported as
unknown.

## The four signatures an audit of the record found (added 2026-11-28)

Two days of auditing a 60-document record, and the mistakes made during the
audit, produced four shapes that a self-correcting turn must recognise:

| Signature | The check |
|---|---|
| **Stale artifact read as a build** — exit 0 with a zero log, unchanged hash on a non-reproducible output | `wc -c build.log`; MD5 of a non-reproducible output. Identical hash after *deleting and rebuilding* means reproducible, not stale — same number, opposite meaning |
| **Quote vs state** — a bulk replace rewriting the sentences that quote the bad wording, including the rule forbidding it | re-read every rule the replace touched. The replace is not the check |
| **Checker noise counted as findings** — 24 digest "mismatches", 127 "missing files", none real | report the false-positive count beside the findings; prefer one claim against its own artifact |
| **Hand tally quoted as a count** — "ten of seventeen" when the rows number seven | count the rows; have the tool print the number the sentence will use |

And the question that decides the fix: **did the turn load the skill at all?** A
skill that never fired has a discoverability problem (trigger line, name, or a
manifest rule that points to it); only a skill that was read and still failed has
a content problem. Editing the text of an unread skill changes nothing.
