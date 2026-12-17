---
name: quality-bar
description: Decide whether work is acceptable, good, exceptional or transcendent using checkable differences per kind of work - screens, themes, playback, documentation, releases - instead of a feeling, declare the level before starting, and treat transcendent as a claim that only later work can confirm. Use at the start of any piece of work and before calling it finished.
---

# Acceptable, good, exceptional — and transcendent

The project's standing requirement is that working is the minimum. That sentence
is unusable until the levels are defined so they can be failed. There are
three levels of quality and a fourth that is a different kind of claim —
transcendent, which is not a higher grade but a transfer of the standard. This
playbook is that definition, and it is deliberately narrow: it says *what level
the work is*, never *what is wrong with it*. Finding defects is
`ps4-screen-critique`, `ui-set-consistency` and `ps4-look-review`; the gate that
decides "done" is `definition-of-done` (account skill) and `round-closeout`.
This one assigns the grade and refuses to inflate it.

## The failure it prevents

- **"Looks right" as a verdict.** The Music screen has looked right in every
  render since v147 while drawing `SQ SHUFFLE` over a key that does nothing.
  Acceptable work is not the same as correct work.
- **Good work reported as exceptional.** Without a named, checkable difference,
  "exceptional" means "I worked hard on it", and the next round cannot tell what
  to keep.
- **Exceptional work shipped as acceptable.** The theme preview panel is a real
  idea — it shows the live skin and computes its own contrast. Nothing recorded
  that, so nothing protected it from being simplified away.
- **A bar that never moves.** A release note and a diagnostic frame graded the
  same way is a bar with no teeth.

## 1. The three levels, as properties

| level | it means | it never means |
|---|---|---|
| **acceptable** | it works, every check passes, nothing is broken, and nothing in it is a lie | that it is clear, consistent or finished |
| **good** | a careful professional would sign it: one system, no off-ramp values, no orphaned controls, every state honest, every prompt true | that anyone would remember it |
| **exceptional** | it has **one named idea** a stranger could point at, it holds under scrutiny, and every choice in it can be defended | "more polish", "more effects", "more time spent" |

**The one-idea rule.** Exceptional is claimed only by naming the idea in one
sentence, and the sentence must survive being shown to someone who did not build
it. If the sentence is "it looks really good", the work is good, not exceptional.

## 1b. The fourth level: transcendent

Transcendent is not "exceptional with more effort". It is the level at which the
work becomes the standard other work is measured against **without being told
to** — the home screen other screens are compared to, the theme recipe another
author writes against, the method another project adopts.

It is therefore not a per-kind column. It is a project-level claim with its own
test, and it is the only level a worker cannot certify alone.

**Provisional is a verdict, not a debt, and not a pass.** It is the same state
`crossing-gate` calls **decided**: the work is acted on, it is the strongest
thing anybody could honestly say about it today, and it is not confirmed. What
confirms it is not a second look by the person who made it — that is repetition,
and repetition is not replication. It is **a stranger inheriting the decision**:
a screen built from it without being told, an author writing against the recipe,
another project adopting the method. A stranger who merely admires it confirms
nothing; the inheritance has to leave a mark somebody can point at.

| level | what it means | what confirms it |
|---|---|---|
| **transcendent** | work so placed that later artefacts inherit its decisions, and a stranger's verdict on it generalises to the whole project | **inheritance** — something later is built from it, cites it as the pattern, or copies it |

**The rules, and they are strict on purpose:**

1. **Three of the five tests in `task-tiering` §3 must pass**, recorded by name,
   and the task must have been tiered Transcendent before the work began.
2. **A named inheritor must be predicted in writing** before the work starts:
   which artefact will be built from this, and how. "Everything will" is not a
   prediction.
3. **It is recorded as `transcendent (provisional)`** until that inheritance
   happens. Only then is it `confirmed`.
4. **Two rounds with no inheritance drops it to exceptional**, and the ledger
   says so. A standard nobody adopts was a very good piece of work, not a new
   standard.
5. **Nothing is subtracted from the lower levels by it.** A screen can be
   exceptional and not transcendent; that is the normal, healthy case.

**Why the rule is shaped this way.** Transcendence is the one quality that
cannot be judged by looking harder at the work itself, because the thing being
claimed is about *other* work. Anyone can look at a frame and feel that it is
remarkable; the claim is that the frame changed what comes after it. That is a
fact about the future, so it is verified by waiting and checking — which also
makes tier inflation structurally hard rather than merely discouraged.

## 1c. The human column

Every grade in §3 is taken twice: once against the artefact, and once against the
person reading it. The second is `felt-experience`'s four tests, and it is not
optional, because a screen can pass every craft cell and still be one nobody
wants to sit in front of.

| level | what the reader gets |
|---|---|
| **acceptable** | they can use it without being confused, and nothing they notice is broken |
| **good** | nothing they notice is wrong: no orphaned control, no dead space where content belongs, no prompt that lies |
| **exceptional** | they notice one thing and remember it an hour later |
| **transcendent** | they describe it to someone else, and the description is about the product rather than the feature |

**The rule that makes the column load-bearing:** no work is graded `exceptional`
or above while its human column fails. A structurally perfect screen whose
silence test fails is `good`, and saying so is the point. The reverse is also
true — a screen that is remembered but collides at 960 is not `good`, because
`acceptable` is a floor, not a consolation.

Which reader: the tired one across a room, not the builder. The builder cannot
un-know what the screen is for, which is why the builder's own reaction is the
weakest evidence available and the owner's is the only real one.

## 2. Declare the level first

Every brief, every round row and every agent brief states its target:

```
bar: good        (why: the owner sees this screen every session)
bar: acceptable  (why: a diagnostic probe, deleted after one run)
bar: exceptional (why: the home screen is the product's first sentence)
```

- **Anything the owner sees by default is at least `good`.**
- **Anything published, or on the home screen, or in a release note is
  `exceptional` or explicitly degraded with a reason.**
- **A probe, a harness and a throwaway fixture may be `acceptable`.**
- Raising the bar mid-work is allowed and is recorded. Lowering it needs the
  owner's yes, exactly like weakening a rule.

## 3. The differences, per kind of work

Each row is checkable from an artefact — a frame, a log, a file, a package — not
from intent. The `exceptional` column is where the named idea lives.

### Screens

| acceptable | good | exceptional |
|---|---|---|
| every state renders; nothing collides or clips at 1920 and 960; every drawn prompt has a working key; body contrast ≥ 4.5 and text roles ≥ AA | every size on the ramp; one accent per section used twice; gaps from the 4–96 scale; longest-string state clipped at a measured width; empty state honest and action-bearing; focus drawn the same way as every other screen | a stranger names the screen's purpose from the 960 frame without reading the header; one element could not be removed without losing meaning; the screen teaches its own model (the Settings page note line, the theme preview that shows the live skin) |

### Themes

| acceptable | good | exceptional |
|---|---|---|
| six roles exist; text ≥ 7:1; dim and faint ≥ 4.5; the room is a distinct place | every role earns its place; the accent colours exactly two things; six screens rendered per skin at three sizes; the hardest frame (a white picture, the brightest look) still separates chrome from content | the room's light has a source the UI acknowledges (the lip picks up the key, the glow sits behind the panel); the palette derives from the skin rather than being retuned per screen; a skin is recognisable from one cropped 200 px square |

### Playback behaviour

| acceptable | good | exceptional |
|---|---|---|
| plays, pauses, seeks, ends; no decode error on a supported file; no `long frame` in the log for the case tried | position survives a restart; unsupported input is refused by name, not silently; no click or pop at pause, seek or track change; subtitles hold their timing | the frame model holds at all three quality steps for the whole file type; every seam is measured (seek, pause, track change, resume) and none is audible or visible; the log alone proves it on the model the row names |

### Documentation

| acceptable | good | exceptional |
|---|---|---|
| matches the code; every command in it was run; links resolve | says what it does not know; one place per fact; no claim duplicated in two files; counts and ranges agree with the code | a stranger can act from it without asking a question; every number carries its claim level; every claim traces to the row or command that made it |

### Releases

| acceptable | good | exceptional |
|---|---|---|
| one package; version matches `BUILD_ID`; bytes and digests read from the file; gate passed | notes name models tested and not tested; rollback named with its hash; install steps from this project's loop; claim levels correct | every sentence in the notes is checkable by the reader; the "not tested" list is as precise as the tested one; the release can be reproduced from the notes alone |

## 4. How to grade existing work

Grade from artefacts, in this order, and write the grade down:

1. Name the kind of work and the level it was supposed to reach.
2. Walk that kind's row. A row is satisfied only by an artefact that shows it.
3. Grade the **lowest** level whose every cell is satisfied. No averaging: one
   failed `good` cell makes the work acceptable, however good the rest is.
4. Write the grade with its evidence: `Settings — acceptable (tab labels 8 device
   px at 960; note line orphaned at both sizes)`.
5. A grade is not a review comment and does not replace one. If the walk found a
   defect, the defect goes through the critique playbook and gets a fix.

Grades for this project as of 2026-11-27 are in
`docs/FOUNDATION-AUDIT-2026-11-27.md` §4.

## 5. Failure modes

- **Level inflation.** "Exceptional" used as praise. The one-idea sentence is the
  test; if it cannot be written without adjectives, the grade drops.
- **Grading the effort.** Hours are not evidence; the artefact is.
- **Averaging.** Two good cells do not pay for one broken cell.
- **Re-grading after the verdict.** If the work fails `good`, the answer is to
  fix the cell, not to move the work to a kind whose table is easier.
- **Exception as the norm.** If everything is exceptional, the top level has
  stopped describing anything and must be re-earned.

## 6. Where this hands off

- **Before:** `feature-spec` (what the work must do) and `ui-screen-authoring`
  or the platform playbook (how to make it). The bar is declared there.
- **During:** `design-system` (the tokens the grade is measured against).
- **After:** `ps4-screen-critique`, `ui-set-consistency`, `ps4-look-review`
  (what is wrong), then `hardware-test-log` (what may be claimed), then
  `round-closeout` (the gate and the record).
- **Not owned here:** the gate itself (`definition-of-done`), the claim levels
  (`hardware-test-log`) and the defect list (`ps4-screen-critique`).

## Evidence boundary

A grade proves one artefact was walked against one table on one date. It proves
nothing about how the work behaves on a console, and it is not a substitute for
the owner's judgement on their own television. A frame graded exceptional that
has never run on hardware is still exceptional *as a frame*, and is reported at
the level `built`.
