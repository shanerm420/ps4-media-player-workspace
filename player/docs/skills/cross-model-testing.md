---
name: cross-model-testing
description: Test base PS4 and PS4 Pro as two machines - one row each, the same package and the same steps, the same numbers recorded in ms and vsyncs - and compare only what both rows measured, never quoting a factor from one row. Use before any release note that says "PS4", whenever a performance number is cited, and when deciding whether a quality step can be assumed across models.
---

# Two machines, two rows

Every number this project owns was measured on one PS4 Pro on 12.52. The goal
says the app works on every model, and the 62–82 ms figure may be a Pro figure
only. A row from one console is a measurement; a sentence about "PS4" from one
row is an assumption. This playbook keeps them apart.

It does not own the row format — `hardware-test-log` does. It owns the comparison:
what must be identical between the two runs, what must be recorded in both, and
what may be concluded only when both rows exist.

## The failure it prevents

- **The model assumption.** "It works on PS4" written from a Pro run. Published
  specs put the Pro's CPU clock about 30% higher and its GPU clock about 14%
  higher; this project has measured neither ratio on its own hardware, so a
  quoted factor would be borrowed, not measured.
- **A comparison of two different tests.** Base run on the music screen, Pro run
  on the visualizer, and a conclusion about the difference.
- **The quality ladder hiding a model difference.** A base console that cannot
  hold step 1 drops to step 3 and looks "fine" in a log whose steps are never
  compared. The Pro climbs back; the base may not.
- **A release note that will not say the second model's name.** "Tested on PS4"
  is not a model, a firmware or a date.

## 1. What must be identical

Both runs use:

- **the same package**, byte-identical: same MD5, same `BUILD_ID`, same gate;
- **the same console state**: same firmware major, same HEN version, Boost Mode
  stated either way;
- **the same steps**, in the same order, for the same duration, with the same
  file — a video session is not comparable to a photo session;
- **the same log settings** (`measure_level`), because a summary-only log cannot
  answer a question that needs phase detail.

If any of these differ, the runs are two rows and **not** a comparison.

## 2. What both rows must record

The full `hardware-test-log` row, plus these, because they are the comparison:

| figure | unit | why both |
|---|---|---|
| frame time per screen | ms **and** vsyncs | ms alone makes a 60 Hz target look met |
| quality step reached, and when | step + seconds | a base that settles at 3 is a different product from one at 1 |
| first decoded frame | ms from play to first picture/sound | the model difference shows here first |
| input latency | frames | G4's two-frame target is per model |
| worst frame in the run | ms + the screen it was on | the number a user feels |
| thermals | first vs last 60 s | G5: a drop over 5% is a sustained-clock question |

## 3. The comparison, and its limits

When both rows exist, the comparison is a table of **ratios of like for like**,
one line per figure, with the calculation shown:

```
music list, step 1: base 41.2 ms (2.5 vsyncs) / Pro 28.7 ms (1.7 vsyncs) = 1.44x
```

Rules:

- **No ratio from one row.** A single row yields "on this model, this package
  measured X". That is the whole sentence.
- **No ratio across different steps.** Compare the step each console actually
  ran at, and say which.
- **No ratio from a single run.** Three runs, medians; the spread is recorded.
- **A ratio is not a forecast.** It describes these two consoles on this date.
- **If the base row does not exist**, the release note says "not tested on base"
  — a complete and honest sentence — and no performance sentence mentions base.

## 4. Filling the base row without a base console

The register must not be blocked on hardware nobody has. Two honest options:

1. **An owner run.** One installation and one 30-second music session on a base
   or Slim console; the log format already records everything needed. This is
   `docs/MISSING-PIECES.md` §B and it is the only way to a real base row.
2. **A named placeholder.** `docs/HARDWARE-TESTS.md` keeps an explicit
   `base — not tested` block at the top, so the absence is visible in every
   report rather than being an empty space. The placeholder is never filled with
   a Pro number, and it never says "assumed".

What is not allowed: inferring base performance from the quality ladder, from
public specs, or from another project's port. Those may be *research notes*, and
they go in `MANIFEST.md` §9 marked `researched only` — never in a row.

## 5. Where this hands off

- **From:** `hardware-test-log` (the rows), `ps4-console-loop` (how each run is
  done and the log pulled), `ps4-pkg-build` (the package and its build id).
- **To:** `release-checklist` step 9 (models and firmware), `quality-bar`'s
  playback table (which needs both rows before "exceptional" is available),
  `self-correction` if a base run contradicts a Pro-derived rule.
- **Never:** a rule amended on one model's numbers, then cited for the other.

## Evidence boundary

Two rows prove each package ran on each named console on its date, with the steps
recorded. They do not prove a third console, a different firmware, or a future
build. A ratio proves the difference between these two machines for these steps
and nothing wider; the console's numbers remain the decider, and the base console
is the one this project has not seen.
