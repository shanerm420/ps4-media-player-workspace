---
name: intent-to-concept
description: Turn what a person is picturing into a concept the build can be held to - five sentences in their own words, one concept that decides unseen cases and forbids something, and a disappointment list that becomes acceptance checks. Use before a spec whenever a human asked for the thing, and again when a report comes back as a feeling rather than a defect.
---

# The picture before the spec

Every brief here starts as a picture in someone's head. `feature-spec` writes down
what the software must do; this playbook writes down what the person is
imagining, in their words, and compresses it into a concept that can settle
decisions nobody has asked about yet.

It runs second in a round, right after `task-tiering` decides how much the task
deserves, because size and meaning are different questions and getting either
wrong wastes the other.

## The failure it prevents

- **A screen that answers a question nobody asked.** v149: the app's own name
  floated in the middle of the home screen at a size the owner called "a size
  that makes no sense". The screen was composed carefully, rendered at two
  canvases, graded, and still wrong — because nobody had written down that the
  home screen is the product's first sentence, not a title page.
- **Our idea replacing the person's.** The icon was changed without permission;
  the owner's own artwork was the only mark. That is not a design failure, it is
  a failure to hold the picture as the source of truth.
- **An identity report handled as a layout report.** "The project no longer looks
  like the same project" is a sentence about a concept, and the round that
  received it answered with spacing and stills.
- **A concept that is a label.** "Make it premium" forbids nothing, so it cannot
  be applied to a case nobody discussed and cannot be failed. Work built on it
  drifts one decision at a time.

## 1. The five sentences

Collected from the person, not invented for them. Each is quoted, not
paraphrased, and each is short enough to replay back.

| # | question | what it gives the build |
|---|---|---|
| 1 | **What do you see first?** | the focal mass and the hierarchy, before any layout exists |
| 2 | **What does it feel like?** — three words they would actually use | the register: cheap or expensive, calm or alive, dense or quiet |
| 3 | **What is it for, in your words?** | the job, stripped of our vocabulary |
| 4 | **What must it never become?** | the exclusions, which are the strongest constraints available |
| 5 | **What would disappoint you?** | the failure list, which becomes acceptance checks |

**Ask for the picture, never for the solution.** A person asked "what should the
Settings page look like?" will describe a layout, and their layout will be worse
than ours. A person asked "what do you see first?" tells us something no layout
question can reach.

## 2. The concept, and its three tests

Compress the five sentences into **one sentence** and test it against `task-tiering`
§0:

1. **It decides a case none of us discussed.** Write three unseen cases, apply
   the sentence, and see whether it gives an answer. If it does not, it is a
   label.
2. **It forbids something.** Name what it rules out. "The room is a place, never
   a wallpaper" forbids a gradient behind text; "make it clean" forbids nothing.
3. **Someone else could apply it.** Hand it to a person who was not in the
   conversation and see whether their decision matches ours.

If the sentence passes all three, it is the concept the round is built against
and every later decision cites it. If it fails one, it is rewritten here — never
in the screen.

## 3. The disappointment list becomes the acceptance checks

Sentence 5 is the most useful thing a person gives us, and the easiest to lose.
Each disappointment becomes a check with a claim level, and goes into the spec:

| their words | the check | level it can reach |
|---|---|---|
| "it should not look like a settings app" | the screen's first read is content, not controls; judged from the 960 frame with the header covered | verified in build |
| "I don't want to squint" | body ≥ 28 design px and the smallest text ≥ 8 device px at 960 | verified in build |
| "it has to feel like one object" | no component appears in two treatments across the six screens | verified in build |

A disappointment with no check is a feeling we promised to respect and cannot
demonstrate. Say so rather than quietly dropping it.

## 4. The replay test

Read the five sentences and the concept back to the person, in their words, in
under a minute. Then watch what they correct:

- **They correct the concept but not the picture** → our compression is wrong.
  Rewrite the sentence, keep the picture.
- **They correct the picture** → the concept was right for the old picture. Both
  change, and the round is re-tiered if the new picture is bigger
  (`task-tiering` §5).
- **They correct neither** → the round may proceed, and the concept is quoted in
  the spec, the ledger and the report.

## 5. When the input is a feeling, not a brief

Owners report in feelings: "not safe", "doesn't feel like us", "the project no
longer looks like the same project". A feeling is data about the concept, not
noise, and it is never answered with a layout tweak.

Procedure: ask which of the five sentences the feeling belongs to, then convert
it. "Not safe" is usually sentence 4 (something must never become this) or
sentence 2 (the register is wrong); "not us" is almost always the concept
failing test 3 — someone else's product could have made it.

Then `felt-experience` tests whether the change actually moved the feeling, and
`quality-bar` grades the craft. The three are separate on purpose: a feeling is
not a defect, and a defect list is not a feeling.

## 6. Stop rule

You have understood the task when both are true:

- the picture can be replayed in the person's words without correction;
- the concept passes the three tests and forbids something specific.

Until then, ask **one** question — the one that most changes the build — not
five. If the person is unavailable, write the five sentences from their previous
words, mark each `inferred`, and put the concept in the report as
`concept (inferred)` so nobody mistakes it for something they said.

## 7. Where this hands off

- **From:** `task-tiering` (how much ceremony this deserves), the owner's brief or
  report, `docs/DESIGN-PROCESS.md` (the standing direction: Vault, remaster never
  redesign, the owner's mark is the only mark).
- **To:** `feature-spec` (the disappointment list is its acceptance table),
  `design-system` and `ui-screen-authoring` (the concept is what the screen is
  composed against), `felt-experience` (did the feeling move?),
  `quality-bar` (the grade), `round-closeout` (the concept sentence is reported).
- **Not owned here:** the spec, the tokens, the grade, or the owner's taste.

## Evidence boundary

A concept is not validated by the person agreeing with it in conversation — that
only proves it was listenable. It is validated by the decisions it settles later
without asking, which is why the three unseen cases are written down. A concept
that needed a follow-up question on every screen was a label with good manners.
