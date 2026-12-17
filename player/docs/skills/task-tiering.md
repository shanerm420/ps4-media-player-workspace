---
name: task-tiering
description: Look at a task before starting it, decide which of four tiers it belongs to from checkable criteria, load only the playbooks that tier requires, and re-tier the moment reality contradicts the guess. Use first in every round, before any other skill, and again whenever scope, surprise or a second failed attempt appears.
---

# What kind of task is this

The first skill loaded in a round, ahead of everything else in Method. It answers
one question — *how much does this task deserve?* — and it answers it with
criteria, not with mood.

It exists because two opposite mistakes are equally expensive and both have
happened here: a skyscraper task handled with a quick-fix mindset (the palette
still returns app constants while six screens depend on it), and a trivial task
buried in ceremony (a one-line `ui_text_clip` argument fixed by reading a
signature, not by a design review).

## The failure it prevents

- **A big task treated as small.** Settings shipped as one flat column of ten
  unordered rows; the theme page promised overrides that did not exist. Both are
  what "just add the screen" produces.
- **A small task treated as big.** A label rename does not need a spec, three
  renders and a hardware row. Ceremony spent on a trivial task is ceremony not
  spent on the one that needed it.
- **The inflated tier.** When everything is "exceptional", the word stops
  describing anything and the bar collapses into praise. This project already
  had that problem with "looks right".
- **A tier chosen once and never revisited.** The round that began as "add a
  page" became a theme system, and nobody re-decided.

## 0. What a concept is, and what transcendence actually is

This section is the reason the top tier can be tested instead of felt.

**A concept is a compression with three properties.** If any is missing it is a
label, not a concept:

1. **It decides cases it was not written for.** "One accent per section, used
   twice" decides a screen nobody has designed yet. "Make it feel premium" does
   not decide anything.
2. **It forbids something.** A rule that excludes nothing cannot be applied and
   cannot be failed. "No literal in a screen" forbids; "use good colours" does
   not.
3. **It can be inherited.** Someone else can apply it without the author in the
   room. This is the property that makes a skill a skill rather than a diary —
   and the test is not "can a reasonable person apply it" but **"can a stranger
   misapply it in a way I can predict?"** If you cannot say how it will be
   misapplied, it is not yet precise enough to hand over; if you can, that
   prediction is an acceptance check (`crossing-gate`, the recovery-method test).

**Transcendence, stated so it can be falsified.** It is not elevation, intensity
or effort. It is **a transfer of the standard**: work after it is measured
against it without being told to. The home screen becomes the thing every other
screen is compared to; the theme recipe becomes the format another author writes
against; the method becomes what another homebrew project adopts. When that
transfer happens, the work was transcendent. When it does not, the work was very
good, and calling it transcendent was a claim with no evidence.

**Consequence, and the whole anti-inflation device of this skill:** nobody can
certify their own work transcendent. It is recorded as
`transcendent (provisional)` and becomes `confirmed` only when a later artefact
inherits it — a screen built from it, a document citing it as the pattern, an
outside user adopting it. If two rounds pass with nothing inheriting it, the
tier drops to Elevated and the ledger says why. A tier that cannot be confirmed
is not a tier; it is a mood.

**A tier ladder is not a trend.** Four tiers look like a scale rising on its own,
and they are not: the record holds the attempts that reached a tier and not the
ones that died below it. A project that grades everything it ships will always
show an upward line, because the failures left no row. Read the ladder as a set
of entry criteria, never as evidence that the work is getting better; the
evidence for that is inheritance across rounds, which is what §3's T1 measures
and what the provisional rule in §0 exists to stop you from assuming.

Entry criteria are **all must hold**. If one fails, the task is the tier below.

| tier | entry criteria (checkable before work starts) | ceremony it must not skip | what it may skip | example |
|---|---|---|---|---|
| **Basic** | one file or one screen element; no new behaviour and no new config key; an existing playbook already answers it; one command verifies it; a wrong choice costs minutes | follow that playbook; run the one check; one ledger line | spec, renders at three sizes, hardware row, quality grade | fixing a swapped argument; removing an inert prompt; correcting a stale count |
| **Standard** | a normal feature, screen or document with known patterns; touches one subsystem; fits the existing shell, schema and log; the chain is already written | the full chain: `feature-spec`, build, `ps4-screen-render` at both sizes, `ps4-screen-critique`, pending hardware row, `round-closeout` | three candidate approaches, adjacent-field research, subtraction pass, adversarial review | a settings page; a picture metadata strip; a new config key with its docs |
| **Elevated** | at least two of: touches many parts at once; sets a pattern others will copy; must feel designed and not merely function; involves taste, tradeoffs or hardware limits not measurable from a desk; a wrong choice reworks finished screens; new to the project with no playbook covering it | everything Standard, plus the Elevated pre-work and the second pass in §2 | three candidate approaches, adjacent-field research, subtraction pass, adversarial review | the palette-to-skin wiring; the design system; the base/Pro strategy; the motion set; the Videos screen |
| **Transcendent** | **everything Elevated**, plus at least three of the five transcendence tests in §3, plus a named inheritor predicted in writing | everything Elevated, plus the Transcendent requirements in §2 and the written defence | nothing | the home screen as the face of the product; the design language; the theme recipe as a public format; the toolkit's method as adoptable |

**No playbook is Basic-tier.** A Basic task is one an existing playbook already
answers, so it loads that playbook and nothing else. If no playbook answers it
and it is still one file, it is Standard, not Basic.

**A round may contain several tiers.** The tier belongs to the task, not to the
round. A round of six tasks reports six tiers.

## 2. What each tier above Standard requires

**Elevated adds, before any code:**

1. Restate the full goal and how it connects to the build rules — which of
   G1–G15, which hardware rules, which claim level it can reach — and write
   the concept it is built against (`intent-to-concept` §2): one sentence that
   decides unseen cases and forbids something.
2. Research what excellent looks like in the field and compare: at least two
   independent references, named, with what is borrowed and what is rejected.
3. List the alternatives with their tradeoffs and pick one **on purpose**, in
   writing. Two alternatives is the floor.
4. Write the acceptance checks and the `quality-bar` level the work must reach.
5. Name the risks: what would make this fail, and what would show it early.
6. After the work, a **second pass**: review the result against the plan, not
   against the result. What was promised and not delivered is the finding.

**Transcendent adds, and cannot skip any of it:**

1. **One sentence: the idea the work embodies.** Every decision is tested
   against it. If a decision cannot be tested against it, either the idea or the
   decision is wrong.
2. **Three genuinely different candidate approaches**, not three variations of
   one, with why each loser lost. "Different" means a different structure, not a
   different colour.
3. **Adjacent-field study**, not just media players: console UIs, instrument
   panels, print and typographic design, film title design, architecture —
   whatever fits. Name what was learned and what was deliberately **not**
   copied, with the reason.
4. **A subtraction pass**: remove everything that does not earn its place, then
   look at the frame with it gone. What survives is the work.
5. **An adversarial review from four positions**: a sceptical expert, a new
   user, a tired user watching a television across a room, and a developer
   trying to extend it. Each must produce at least one finding or the review was
   not adversarial.
6. **The harshest conditions**: longest text, emptiest state, smallest canvas,
   and the worst case the hardware can produce (for this project, the base-model
   path and the brightest frame).
7. **A written defence in plain words**: what makes it extraordinary, with
   evidence, and what would have to be true for that claim to fail. If it cannot
   be defended in writing, it is not transcendent — by definition, because the
   claim has no evidence.

## 3. The transcendence test

Three of five must be true, and the ones passed are recorded by name:

| # | test | how to check it |
|---|---|---|
| T1 | **it sets a pattern the rest of the project inherits** | name what will copy it, and how |
| T2 | **it is the first thing a stranger judges the whole project by** | would a stranger see this first, and would their verdict generalise? |
| T3 | **it will be expensive or embarrassing to redo** | estimate the rework in screens, files or console trips |
| T4 | **it combines craft, judgement and engineering in one object** | all three are present and each is load-bearing |
| T5 | **there is a nameable difference between a good version and a great one, and it matters to users** | state the difference in one sentence a user would recognise |

Failing T1 is the strongest signal that a task is Elevated, not Transcendent,
because T1 is the same property as inheritance — the thing that confirms the tier
later.

## 4. Which playbooks are elite, and what loads

**Elite** means all four: it encodes judgement and taste rather than procedure
alone; it handles tradeoffs where the right answer depends; it is specific to
this console and this repository; and it has checkable quality levels.

| tier of playbook | playbooks | why |
|---|---|---|
| **Transcendent** | `task-tiering`, `quality-bar` | they define how everything else is judged; they forbid as much as they permit, and they decide cases they were not written for |
| **Elevated** | `design-system`, `ui-screen-authoring`, `theme-authoring`, `self-correction`, `feature-spec`, `ps4-screen-critique`, `ui-set-consistency`, `ps4-state-matrix`, `ps4-look-review`, `cross-model-testing`, `ps4-gpu-piglet` | judgement and tradeoffs, console-specific, with checkable levels |
| **Standard** | every other playbook in `docs/skills/` | procedure with a measured trap; no taste judgement needed to apply it |

**What loads per task tier:**

| task tier | playbooks loaded |
|---|---|
| Basic | the one playbook that answers it; `quality-bar` only to name the expected grade |
| Standard | `intent-to-concept` → `feature-spec` → (Craft: `design-system`, the making playbook) → Judgement (`quality-bar`, `felt-experience`, critique/set/states as applicable) → `crossing-gate` (what may be claimed) → `hardware-test-log` → `round-closeout` |
| Elevated | Standard chain **plus** `cross-model-testing` when a number or model is claimed, and the Elevated pre-work written before code |
| Transcendent | Elevated chain **plus** the four-position adversarial review and the written defence; `task-tiering` is re-run at the end against §3, and the tier is recorded as provisional |

## 5. Tier up, and down, when reality says so

A tier is a guess about work that has not happened. Re-decide when:

- **scope reveals itself** — a task that touched one screen now needs the schema;
- **a surprise appears** — the platform refuses, a measured number contradicts
  the assumption, a file is not what it seemed;
- **a second attempt fails** — two failures on the same symptom means the
  approach is wrong, not the line (`self-correction` §5);
- **or the work turns out ordinary** — a task labelled Elevated that is one
  table and one render is re-tiered **down**, and the ceremony is dropped out
  loud rather than performed.

On any of these: stop, write the tier change with its reason in
`docs/LEDGER.md`, then hand to `self-correction` if the change came from a
failure. The ledger line:

```
tier: standard -> elevated (the fix needs the palette contract, not a constant)
tier: elevated -> standard (the "theme engine" was one range check and one role)
```

A tier change is a decision, not an admission of failure. A round with no tier
change on a task that surprised it is a round that was not paying attention.

## 6. The strictness rule

- **Most rounds contain no Transcendent task.** If every round has one, the test
  is being applied with the answer already chosen.
- **A round may not contain two Transcendent tasks** without the owner saying so
  in writing, because two standards in one round is how a project gets two of
  everything.
- **A task is tiered by its entry criteria, not by how much the worker wants to
  do it.** "I feel like doing this properly" is not a criterion.
- **Basic is not an insult.** Most of the backlog is Basic, and finishing it is
  what makes the Elevated work possible.

## 7. Where this hands off

- **First in every round:** before `feature-spec`, before `quality-bar`, before
  anything in Craft.
- **To:** `intent-to-concept` (the picture, before the spec), `feature-spec` (the spec for Standard and above), `quality-bar` (the
  level that tier must reach), the segment's making playbook, `self-correction`
  on a re-tier after failure, `round-closeout` (which reports every tier and
  whether its bar was met).
- **From:** the owner's brief, `docs/FOUNDATION-AUDIT-2026-11-27.md` (the ranked
  list, tiered), `MANIFEST.md` §2 (the next action, with its tier).

## Evidence boundary

A tier is a decision about how much process a task deserves. It proves nothing
about the work's quality — that is `quality-bar`'s grade from an artefact — and a
Transcendent tier proves nothing at all until something inherits the work. The
only evidence a tier can carry is the ledger line that recorded it and the
artefact that later confirmed or dropped it.
