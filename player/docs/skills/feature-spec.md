---
name: feature-spec
description: Write a feature down - intent, where it lives, every state, its config keys and log lines, an acceptance table with a claim level per row, screen impact and what it is not - before any code exists. Use when a feature is named in conversation, when a new config key or screen state appears, or when the same feature has been re-scoped more than once.
---

# A feature is a contract before it is code

Four features have been named across rounds with no written contract: shuffle
and repeat, network sources, resume, and the browser homebrew. Each round
re-scoped them from conversation, and one of them — shuffle — ended up drawn on
the Music screen as `SQ SHUFFLE` with no shuffle anywhere in `src/`. A screen
that promises a feature nobody specified is the visible end of a missing spec.

The register and the current specs are in `docs/FEATURE-SPECS.md`. This is the
procedure that fills it.

## The failure it prevents

- **A prompt with no feature.** `SQ SHUFFLE` shipped as a drawing. The cheapest
  possible spec — "what happens when Square is pressed here" — would have caught
  it before the frame was rendered.
- **A feature that reworks a finished screen.** Network sources add a loading
  state and a refused state to every list. Discovered during coding, the screen
  is rebuilt twice; discovered in a spec, it is designed once.
- **A config key nobody agreed on.** A range, a default and a migration written
  during coding drift from `SETTINGS-REFERENCE.md`, and the startup line's
  `bad`/`unknown` counters stop being a sensor.
- **Scope by accretion.** "Shuffle" becoming shuffle, repeat, queue editing and
  cross-folder order, one conversation at a time, with no line saying where it
  stops.
- **Acceptance invented afterwards.** A feature is "done" because the build
  passed, and the states nobody tried are discovered by the owner.

## 1. When a spec is required

Any of these, without exception:

- the owner names a behaviour that does not exist;
- a new `config.ini` key, or a changed range or default;
- a new screen state (empty, loading, refused, partial, very large);
- a new key mapping, or a change to what an existing key does;
- a feature named in two rounds without being built;
- anything that would change a screen that is already `good`.

A one-line behaviour can have a one-page spec. It cannot have none.

## 2. The nine sections

**The tier comes first.** Every spec opens by naming its `task-tiering` tier and
the criteria that put it there, because the tier decides how much of this
document is required: a Basic task does not get one at all, a Standard task
gets all nine sections, an Elevated task carries the pre-work from
`task-tiering` §2 beside it, and a Transcendent task is not accepted here until
its three candidates and its named inheritor exist.

In this order, at most two pages:

1. **Intent** — what the person can do afterwards. One paragraph, no mechanism.
2. **Where it lives** — screens, rows, keys, and the shell anchors it uses.
3. **States** — every state it adds, with what is drawn for empty, full,
   longest text, refused, and slow.
4. **Data** — config keys (name, range, default, migration per G6), files, or
   "none". A new key without a range is not specified.
5. **Log** — the schema-2 lines that prove it worked, and the line that names a
   failure.
6. **Acceptance** — a table of checks, each with the claim level it can reach
   (`built`, `verified in build`, `verified on hardware`), and a command or
   observation for each.
7. **Screen impact** — what must change on finished screens, and what must not.
8. **Out of scope** — what this is not, so the next round does not add it.
9. **Open questions** — only what the owner can decide, each as a choice with a
   cost and what it unlocks (R30: only visual choices are asked; technical ones
   are answered from the manifest).

## 3. The rules that make it usable

- **Every acceptance row must be able to fail.** "Works" is not a row. "Resume
  lands within 1 s of the stored position, measured from the log's seek line and
  the first decoded frame" is.
- **Every row names its level.** A row that can only be verified on hardware is
  written as pending, not as passed.
- **One key, one job.** If a key already does something on that screen, the spec
  says which job moves and where, or it picks a different key.
- **A new state is drawn in the spec.** The state table names the words on
  screen, not just the condition. This project has shipped a sample filename as
  an empty state; a spec is where that is caught.
- **The tier decides the depth**, as above: ceremony is a function of the task,
  not of habit.
- **No code before the acceptance table exists.** The spec may be accepted with
  open questions only if none of them changes a screen or a key.

## 4. The spec is live, and its status is honest

`docs/FEATURE-SPECS.md` carries a register with one of: `spec needed`,
`specified`, `built`, `verified in build`, `verified on hardware`, `rejected`.
A spec that changes after coding starts is amended with the reason; a spec that
is quietly abandoned is marked `rejected` with the one line that says why (the
`notes-system` rule-out).

## 5. Where this hands off

- **From:** the owner's request, `docs/MISSING-PIECES.md` (what is blocked),
  `ps4-sdk-api-surface` (what the machine can actually do — a spec that ignores
  it is fiction).
- **To:** `design-system` and `ui-screen-authoring` (the screen side),
  `ps4-audio-video-decode` / `ps4-net-http-ssl` / `ps4-web-browser-dialog` (the
  platform side), `quality-bar` (the level it must reach),
  `hardware-test-log` (the rows), `release-checklist` (the key and range check).
- **Not owned here:** the plan of record (`MANIFEST.md` §11) or the decision to
  build. The spec is written; the owner's go is what starts it.

## Evidence boundary

An accepted spec proves the feature is designed, not that it exists. Its status
word must match reality: `specified` means no code, and a report that calls a
specified feature built is the exact overclaim `hardware-test-log` exists to
prevent.
