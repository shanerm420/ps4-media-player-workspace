# Feature specs — what a feature must say before it is code

Written 2026-11-27. This file exists because four features have been named
across rounds and none of them had a written contract: shuffle and repeat,
network sources, resume, and the browser homebrew. Each round re-scoped them
from memory, which is how "SQ SHUFFLE" came to be drawn on the Music screen with
no shuffle anywhere in `src/`.

The procedure is `docs/skills/feature-spec.md`. This is the register and the
specs. **No code is written from this file until the owner says go**, and no
spec is accepted until it has an acceptance table whose rows are checkable.

## 1. The template

Every feature spec answers these, in this order, in at most two pages:

| section | what it must contain |
|---|---|
| Intent | one paragraph: what the person can do afterwards that they cannot now |
| Where it lives | the screen(s), the row(s), the key(s); the shell anchors it uses |
| States | every state it adds, and what it looks like empty, full, longest-text, refused |
| Data | `config.ini` keys (name, range, default, migration), files, or none |
| Log | the log lines that prove it worked, in the schema-2 format |
| Acceptance | a table of checks, each with a claim level it can reach |
| Screen impact | what on the finished screens must change, and what must not |
| Out of scope | what this explicitly is not, so the next round does not add it |
| Open questions | anything only the owner can decide, stated as a choice with a cost |

A spec with no acceptance table is a wish. A spec whose acceptance rows cannot
be run is a wish with a table.

## 2. The register

| feature | status | screen impact | what it is waiting on |
|---|---|---|---|
| Resume | **built (2026-12-02)** — the `[last]` block is written on a track or film change, on pause and on quit, restored at boot, and the Home card offers it: `CONTINUE <title>`, `RESUME AT m:ss`, and Cross carries on from the stored position. Rows: `resume: [last] survives save and reload`, `resume: Cross carries on to Now`, `resume: from the saved position`, `resume: a track that is gone is ignored`, `resume: Home still renders`. Corrected 2026-12-02: this row claimed the keys and the Continue row long before the code wrote or read them, and the audit found no `[last]` caller in `rebuild/` at all | Home; Music and Videos rows | the five timing rows in §6, which are hardware rows |
| Equaliser | **built (2026-12-02)** — `src/eq.c` was compiled into every build since the start and never reached a sample. The ten bands now filter the music and the film audio in the audio path, and Settings has the two rows that switch it and choose the curve. Rows: `settings: click the Equaliser row`, `settings: Cross turns the EQ on`, `settings: click the EQ preset row`, `settings: Cross changes the preset`, and `eq: 1 kHz tone changes under a preset`, which measures FLAT at unity and ROCK at a different level rather than trusting a name | Settings (AUDIO card) | a hardware listen, and per-band editing (the CUSTOM curve exists in `eq.c` with no editor) |
| Shuffle and repeat | **built, and the register below was stale** — §3. `make verify` asserts `queue: SQUARE turns shuffle on`, `queue: TRIANGLE cycles repeat`, `now: TRIANGLE plays the next` under shuffle and `now: L2 plays the previous` returning to the track left; the queue screen's prompts name the state (`T TURN SHUFFLE OFF`). Corrected 2026-12-02: this row said "specified" long after it shipped | Music; the queue; the prompt bar | a hardware row only |
| Network sources | **spec needed** — §4 names the questions | Files and Videos; a new state class (slow, partial, refused) | owner's answers to four questions |
| Browser homebrew | **spec needed** — §5 | possibly none in the player; a separate package | a decision on whether it is a second product |

## 3. Shuffle and repeat — specified, and the false prompt removed

**State, 2026-11-27:** the sheet below is **not built**. What was built is the
honest half: the `SQ SHUFFLE` prompt is gone from the Music screen, and the key
it named now does nothing there rather than lying there. The tag-without-reason
audit (`docs/skills/crossing-gate.md` §4) also caught its neighbour — `L1 RESCAN`
was `music_neighbour(-1)`, a previous-track key wearing a rescan label — and that
row now reads `L1 PREV` / `R1 NEXT`. When the sheet is built, the prompt returns
as `SQ MODES` and this paragraph is replaced by an acceptance row.

**Intent.** A person can play a folder in an order the app chose, and can make
one track or the whole folder repeat, without leaving the Music screen.

**Where it lives.** Music. `Square` opens a two-row mode sheet (SHUFFLE, REPEAT)
in the stage, because both are modes and a sheet can draw their current values;
one key, one job, and `Triangle` keeps "next visual". The prompt bar then reads
`SQ MODES`, and that prompt is true because the sheet exists.

**States.**

| state | what is drawn |
|---|---|
| both off | no mode line; the prompt bar reads `SQ MODES` |
| shuffle on | `SHUFFLE  ON` in the caption position, in the accent |
| repeat one | `REPEAT  1` |
| repeat all | `REPEAT  ALL` |
| one track in the folder | shuffle is refused with `SHUFFLE NEEDS MORE THAN ONE`, not silently ignored |
| empty folder | the sheet still opens; both rows are drawn read-only |

**Data.** `[player] shuffle = 0|1`, `[player] repeat = 0|1|2` (0 off, 1 one,
2 all), defaults 0. No migration: new keys, defaults logged once.

**Log.** `mode shuffle=1 repeat=2` on change; `track next index=7 of=35 shuffle=1`
on every automatic advance, so a shuffle bug is visible without a debugger.

**Acceptance.**

| check | level it can reach |
|---|---|
| shuffle never repeats a track before the folder is exhausted | verified in build (host test over a 35-item order) |
| repeat one restarts at 0.0 and logs `repeat one` | verified in build |
| a mode change survives a restart | verified in build (config write/read) |
| the mode line is legible at 960x540 | verified in build (render) |
| the sheet's keys do what the prompts say | verified on hardware (only the pad proves it) |

**Screen impact.** Music gains a caption line and a sheet; Home gains nothing.
The `SHUFFLE` prompt already drawn is removed in the same change as the sheet —
until then it is a lie and is reported as one.

**Out of scope.** A queue editor, drag ordering, "play next", cross-folder
shuffle, and remembering a shuffle order across a reboot.

## 4. Network sources — spec needed

Four questions must be answered before a spec can be written, because each one
changes the screen:

1. **Which protocol**: SMB, DLNA/UPnP, FTP, or WebDAV? FTP is already the
   project's proven path (`ps4-console-loop`); DLNA needs discovery and a browse
   tree; SMB needs a credential UI and therefore the on-screen keyboard.
2. **Credentials**: stored in `config.ini` in plain text (honest, but a secret in
   a file the owner edits), or asked each session (needs the IME every boot)?
3. **The slow state**: a source that takes 4 seconds to list shows what? The
   honest answer is a plate with the source name and a progress state — the
   Pictures screen has no such state today, and neither does Music.
4. **Failure**: a source that was there yesterday and is not there today is an
   error row, a removal, or a retry? The app's rule so far is "never fall back
   to a different file" (`SETTINGS-REFERENCE` `[last]`), which argues for an
   error row.

**Screen impact if it is built:** Files and Videos gain a source class; every
list gains a loading state and a refused state; the empty state gains a second
sentence. That is a rework of two finished screens, which is why it is specified
before it is coded.

## 5. Browser homebrew — spec needed

The player can already hand a URL to the system browser (`ps4-web-browser-dialog`)
and can host a page in an in-app dialog. What is not decided is whether a
*browser* is part of this product.

The question to answer: **is this a second package with its own `AGENTS.md`
(G10), or a screen inside the player?** The evidence points at a second package:
a browser's focus model, its address entry and its tabs are not the player's
seven sections, and putting them inside the player's spine would break
`ui-set-consistency` by design. Until the owner decides, no spec, no code, and
no menu row.

## 6. Resume — the spec that is mostly built

What exists (since 2026-12-02, and not before it): a track change, a pause and
a quit write `[last] track` and `[last] track_pos`; boot reads them back and the
Home card offers the item — `CONTINUE <title>`, `RESUME AT m:ss`, the bar drawn
at the stored position — and Cross on that card starts it there instead of
opening the library. A path that no longer exists is ignored, and the card falls
back to `START HERE`.

Still unproven, and what the next console run answers:

| check | today |
|---|---|
| resume lands within 1 second of the stored position | host rows prove the position reaches the player; the decoder's seek error is not measured |
| a finished file does not offer RESUME at its end | not verified |
| a video resume keeps audio and video in sync at the seek point | not verified (video `[last]` is written by the same call, but no row presses it) |
| the stored position is written on pause, on screen exit, and on quit | pause and quit are in the code and behind the rows above; the five-second cadence while playing is not measured |
| a corrupt `[last]` value is ignored and logged, never clamped to a wrong file | **verified** — `resume: a track that is gone is ignored` |

These five become the first hardware rows for the current build — they cost no
code if the behaviour is already right, and they are the cheapest possible test
of the resume path.

## 7. Where this hands off

- **From:** `docs/skills/feature-spec.md` (the procedure), the owner's request.
- **To:** `ui-screen-authoring` once a spec is accepted; `docs/skills/quality-bar.md`
  for the level the feature must reach; `hardware-test-log` for the rows.
- **Blocks:** any code for §3–§5 until the owner's go, and any release note that
  mentions a mode this file has not accepted.
