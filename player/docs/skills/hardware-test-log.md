---
name: hardware-test-log
description: Record every real-console test in one place with the model, firmware, package hash and numbers, and use the three claim levels - built, verified in build, verified on hardware - so no sentence in a report is higher than its evidence. Use whenever a build reaches the console, and before writing any status line about it.
---

# What was actually run

Assurance stopped at the source: the sanitizer proves the drawing code is clean
under this libc, the gate proves the package, the renders prove the layout — and
nothing proved the thing runs. From v140 to v153 that is exactly the state:
fourteen packages built, zero console tests, and every report correctly saying
"built, not run" because there was no place to put a test.

## The failure it prevents

- **The invisible gap.** A build that is verified on the host is reported as
  working, and the sentence survives three rounds until the owner installs it.
- **A model assumption.** "It works on PS4" from one Pro run. The Pro is not the
  base machine: published specs put its CPU clock about 30% higher and its GPU
  clock about 14% higher, and this project has measured neither ratio on its own
  hardware.
- **A test with no numbers.** "Runs fine" cannot be compared to the next build,
  and a 3-frame regression passes as fine.
- **A failure that starts from zero.** Without the log row, a fault's first
  question ("what changed?") has no answer.

## 1. The three claim levels

Use these words and no others. A sentence may never be a level higher than the
evidence behind it.

| level | what it means | what it may be said about |
|---|---|---|
| **built** | it compiled and the package gate passed | the archive, the file set, the build id |
| **verified in build** | a host render, a host test, a sanitizer run or a measurement on this machine passed | layout, ramp, focus drawing, memory safety of the drawing code, host frame cost as a ranking |
| **verified on hardware** | a row below exists, with model, firmware, package hash and what was tried | what the row names, on the machine the row names, on that date |
| **decided** | it was acted on, nobody has verified it, and it is still worth shipping | the pending list, the archive, the plan — never a release note |

A host render is never "looks right on the television". A gate is never "installs
correctly". Only the row is.

**The fourth word is not a fourth level of evidence; it is the honest name for
most of this project's output.** Fourteen packages went to the archive with no
row, and calling them "built" made that read like debt and tempted everyone to
call the next one done. **Decided** states it properly and costs three fields:

- a **settle condition** — the exact check that would move it to verified or
  failed ("install on the Pro, open Music, press Square, read the log");
- a **named settler with standing** — the owner, a second agent with the file
  and no transcript, a base-console run; never "someone";
- a **reversible cost** — the package, the config key and the data path can all
  go back, so shipping it now risks nothing that cannot be undone.

No settle condition means no verdict. "Decided" without those three is the same
silence as "done", with better manners. The doctrine behind the word, and why
the maker's own run does not settle anything, is `crossing-gate`.

## 2. The row template

One row per test in `docs/HARDWARE-TESTS.md`, newest first. Every field is
required; "n/a" is an answer, an empty cell is not.

| field | example |
|---|---|
| date | `2026-11-27` |
| console | `CUH-7xxx (Pro)` or `CUH-12xx (base)` — model number, never just "PS4" |
| firmware | `12.52` |
| HEN | `GoldHEN v2.4b18.14` |
| package | `Ultimate-Media-Player-vNNN.pkg`, bytes, MD5, build id |
| what was tried | the exact screens and inputs, in order |
| what happened | what was seen, with the log lines that say it |
| numbers | frame time per screen (ms **and** vsyncs), ladder steps, decode start, load time, memory class, input latency in frames |
| not tested | everything the run did not cover, named |
| level | verified on hardware / failed / decided |

Store the pulled log beside the row's date in `files/` if it is small, or name
the file it went to. The log is the evidence; the row is the summary.

## 3. Base and Pro are two machines

- **One row per model.** Results never carry over, in either direction.
- **A separate row for a re-run** after any change, even a config change.
- **Record the model in the release notes** (`release-checklist` reads this
  file): "verified on CUH-7xxx, 12.52" and "not tested on base" is a complete,
  honest sentence.
- **Comparing the two models is `cross-model-testing`.** It owns what must be
  identical between the runs, what both rows record, and the rule that no ratio
  comes from one row. This file owns the row; that one owns the comparison.
- **Measure rather than quote the difference.** A Pro/base comparison is two
  rows with the same package and the same steps; the project's own numbers are
  the only ones that count, and no factor is quoted until both rows exist.

Long runs also carry G5: state whether the last minute was slower than the first,
and if the drop is over 5%, the row records it as a sustained-clock question
instead of smoothing it away.

## 4. A failed row hands off, it does not escalate

- A failure becomes **one probe per run** in `ps4-fault-triage`: name three to
  five candidate causes, test one variable, read the log, and stop after three
  failed fixes instead of a fourth console trip.
- The row is written **the same turn**, with the level `failed` and the log line
  that shows it. A failed test recorded is worth more than a passed test
  remembered.
- Do not reinstall repeatedly to "see if it happens again". One variable per run
  is the rule (G2).

## 5. A passed row promotes once

A row at **verified on hardware** that names the checks in the release plan is
what allows `package-rollback` to promote that package to known-good. A row that
covers one screen promotes nothing beyond that screen — say which screens were
covered, and leave the rest on the pending list.

## 6. The pending list

`docs/HARDWARE-TESTS.md` keeps three groups at the top:

1. **Pending** — built things nobody has run, newest first, with the exact checks
   wanted and what would close each one. Every row here is **decided**, and says
   its settle condition and its settler; a pending row without both is a wish.
2. **Blocked** — things that cannot be tried yet and what unblocks them (a
   console trip, an owner decision, a toolchain part).
3. **Done** — promoted rows, linking to the known-good entry.

A screen added this round goes on the pending list in the same turn it is
rendered, or it will be forgotten by the next one.

## 7. Where this hands off

- **From:** `ui-screen-authoring` and `ps4-screen-render` (what could not be
  seen on the host becomes a pending row), `ps4-pkg-build` (the package and its
  build id), `ps4-console-loop` (how the run is done and the log pulled).
- **To:** `ps4-fault-triage` on a failure; `package-rollback` on a pass;
  `release-checklist` for the models-and-firmware section of the notes.
- The words in every report come from this file's three levels, which is also
  what `round-closeout`'s stale-claim sweep enforces.

## Evidence boundary

A pending list proves what has not been run. A passed row proves one package ran
on one console, on one date, with the checks it names. Neither proves the next
build works, and neither substitutes for the owner's own verdict on how it looks
on their television.
