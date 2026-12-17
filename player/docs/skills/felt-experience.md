---
name: felt-experience
description: Test what a person actually notices, remembers and would tell a friend about - the three-second test, the thumbnail test, the describe-it test, the silence test and a surprise budget - so a build that passes every check can still be judged on whether anyone would want it. Use after the craft is correct and before saying a screen or a round is finished.
---

# Would a person want this

Craft says whether the thing is right. This says whether it is *wanted* —
which is a different question, asked by a different reader. Everything in this
library up to here measures the artefact. A human with an imagination reads the
artefact as an experience: what they notice in the first seconds, what they
remember an hour later, and what they would say about it to someone else.

This is the skill that stops a perfect build from feeling like a settings panel.

## The failure it prevents

- **All checks green, nothing memorable.** Six screens at `good`, a set at
  `good`, and the owner's report is "the project no longer looks like the same
  project" — a sentence no defect list can produce and no check can catch.
- **A feeling answered with a layout tweak.** "Not safe" became spacing. The
  feeling was about the concept (`intent-to-concept` §5); the tweak could not
  reach it.
- **Delight by accumulation.** Three animated touches on one screen, each
  defensible, together reading as noise. There is a budget, and nobody was
  keeping it.
- **The idle state forgotten.** Every judgement made from a frame with content in
  it; the screen a person actually sits in front of — nothing playing, nothing
  selected — never looked at.

## 1. Who is the reader

Name them before testing, because the tests are worthless without a reader:

- **the tired reader**, on a sofa, across a room, at night, who wants one thing;
- **the stranger**, who has never seen this project and will judge it in three
  seconds;
- **the returning reader**, who knows where everything is and is annoyed by
  anything that moved.

A screen that serves only the builder is the failure mode. The owner is the only
person whose actual reaction counts, and the tests below are honest proxies for
it — never a substitute for it.

## 2. The five tests

Each is cheap, each is done on a render in a fresh process, and each may produce
**one** finding. More than one finding per test means the test was really a
critique, and `ps4-screen-critique` owns that.

| test | how | what a pass sounds like |
|---|---|---|
| **Three-second** | show the 1920 frame for three seconds, look away, then say what you remember | one thing, and it is the thing the screen is for |
| **Thumbnail** | crop to 200 px and look at it alone | recognisable as this product, not as "a dark media app" |
| **Describe-it** | write the sentence a person would tell a friend | a sentence about an experience, not a feature list |
| **Silence** | the idle frame: nothing playing, nothing selected, no input for ten seconds | deliberate, not empty; something is still happening or the stillness is composed |
| **Surprise budget** | count the moments that surprise on one screen | exactly one; zero is flat, two is noise |

The **silence test** is the one this project has failed most often: the empty
Pictures screen once showed `SUNSET AT THE PIER` — a sample pretending to be
content — and the idle Home screen has been a field with nothing in it.

## 3. Register: what the feeling words mean

A person's adjectives are compressible into properties, and properties are
buildable. Use their word, then name the property:

| their word | the property that produces it | where it lives |
|---|---|---|
| expensive | restraint, precise edges, one light source, generous negative space | materials, spacing |
| calm | low contrast between surfaces, slow motion, few accents | tokens, motion |
| alive | something moving that is not the content, at the edge of notice | motion, the room |
| dense | more than one thing per band, no dead zones | layout |
| cheap | many saturations, many outlines, everything at the same weight | palette, type |
| ours | one idea applied everywhere, nothing borrowed that could belong to another product | concept |

Two of these in one screen is a register. Four is a poster.

## 4. The one thing they would say

Every screen gets a sentence, written down, that a person could plausibly say
about it. If the sentence is a feature list ("it plays MP3s and has 18
visualizers") the experience was not designed — the capability was. If the
sentence is about the person ("I knew exactly where my music was") the screen has
a point of view.

This sentence goes in the report, along with the concept it came from. It is the
cheapest possible early warning: a screen whose sentence is embarrassing is
already wrong, before any measurement.

## 5. What this does not do

- It does not grade craft (`quality-bar`), find defects (`ps4-screen-critique`),
  decide the concept (`intent-to-concept`) or measure the console
  (`hardware-test-log`).
- It does not license adding effects to raise the score. The surprise budget is
  a **ceiling**, and moving a pass to a pass by adding motion is the failure this
  skill exists to name.
- It does not replace the owner's reaction. A proxy that passes and an owner who
  says "not us" means the proxy was measuring the wrong reader.

## 6. Stop rule

Four of the five tests pass, with at most one finding each, and the sentence in
§4 is not embarrassing: the work is good on this axis and the round continues.
Chasing further delight is scope expansion and needs the owner's yes — the same
rule as `definition-of-done`: polish without a failing criterion is not
completion.

If a test fails and the fix is not obvious, it goes to `self-correction` with the
frame that failed, not into a redesign.

## 7. Where this hands off

- **From:** `quality-bar` (the craft grade — this runs after it, never instead of
  it), `intent-to-concept` (the register words and the disappointment list),
  `ps4-screen-render` (the frames, including the idle one).
- **To:** `quality-bar` as the human column of the grade, `ui-screen-authoring`
  when a state is missing, `feature-spec` when the silence test reveals a state
  nobody specified, `round-closeout` (the sentence and the finding go in the
  report).
- **Blocks:** calling a round "impressive" on measurements alone.

## Evidence boundary

These are proxies taken on this host, by the builder, which is the weakest
possible reader: the builder knows what the screen is supposed to do and cannot
un-know it. They catch gross failures and they catch embarrassment. They prove
nothing about a real person on a real television, and that verdict belongs to the
owner alone.
