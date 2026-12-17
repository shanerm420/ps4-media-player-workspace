---
name: round-closeout
description: End a round in the one order that keeps the gate green and the record true - freeze the change, run the gate, regenerate the status, append the three rows, then write a report in which every sentence was produced by a command this round. Use before replying at the end of any round that changed code, docs or a package.
---

# Closing a round

The work is the easy half. This is the half that decides whether the next agent
starts from a true record or from an optimistic one.

## The failure it prevents

Every item below has happened in this repository, and each one cost a round:

- **Status drift.** `files/STATUS.html` is generated from the rules and docs. Edit
  a doc after generating it and the gate fails with a complaint about
  `STATUS.html`, which reads like a broken generator and is really the ordering.
  The fix is always `make status` **then** `make check`, never the reverse.
- **A round verified but not recorded.** A build that passed 17/17 and was never
  written into the ledger is, for the next agent, a build that never happened.
- **Two packages in one round.** The archive keeps one package per build with its
  MD5. A second build in the same round without a version bump makes the row
  ambiguous and the hash meaningless.
- **A claim the round did not produce.** "Works on the console" from a build that
  never left the host. This is the report-side version of the same defect
  `build-proof` covers for artefacts.

## Procedure, in this order

1. **Freeze.** Stop editing. If the gate forces a fix afterwards, everything
   below re-runs from step 2 - a gate result older than the last edit is not a
   result.
2. **Gate.** `make check`, and read the counts, not only the exit code: tests,
   manifest, layout, rule index, visuals, links. Exit 0 with a skipped suite is
   not a pass.
3. **Status, then gate again.** If any doc, rule or skill changed this round:
   `make status` && `make check`. The generator has to see the final text.
4. **Append the record.** Three places, and only the ones that apply:
   - `docs/LEDGER.md` - one row: date, round, the request in the owner's words,
     the verdict, then the evidence and the files touched.
   - `MANIFEST.md` §4 - the dated build log row, same round, same numbers.
   - `AGENTS.md` - only when a rule, a skill or a hard fact changed. It has a
     line ceiling (G9); adding a row means the count sentence and the ceiling
     both move.
5. **One package per build.** If a package exists this round, its name, MD5,
   bytes, build id and gate count go in the row. If none exists, the row says
   **no build** - silence reads as a missing package.
6. **Stale-claim sweep.** Read the report you are about to send and delete or
   downgrade every sentence a command in *this* round did not produce. The
   permitted verbs are the ones you have evidence for: compiled, rendered,
   measured, passed the gate, ran on the console, was approved by the owner.
7. **Report the tier and the bar.** Name every task in the round with its
   `task-tiering` tier, the tier it ended at if it changed, and whether its
   `quality-bar` level was met. A Transcendent claim is written
   `transcendent (provisional)` and never as a fact.
8. **Report the concept and the sentence.** The one-sentence concept the round
   was built against (`intent-to-concept`), and the one thing a person would
   say about the work (`felt-experience` §4). Both are quoted, and both are
   marked `inferred` if the owner did not supply them.
9. **Report.** What runs, what is assumed, what is unknown; the **Workspace**
   line; and a **Logical next step** that carries its own instructions - file,
   MD5, install source, what to look at or send back - so acting needs no
   follow-up question.

## Known tells

- A ledger row whose evidence column cites a file the round did not touch.
- A version number in a filename that no package in `files/` carries.
- "Verified" describing something that was only compiled. Those are different
  rungs and the report should say which one.
- A gate run from before the last edit, quoted as if it were after.

## Evidence boundary

A clean closeout proves the round is recorded and the gate passed on the final
text. It proves nothing about the console, the owner's verdict, or the thing
looking right. Those are separate rungs and separate sentences.

## Where this hands off

- **From:** `hardware-test-log` — the row is written before the round is closed, never after.
- **To:** `release-checklist` when the round ships, and the next round's `task-tiering` otherwise.
- **The join:** a gate that fails on a stale `STATUS.html`, and a verified build that never got recorded because the round ended first.
- **Stop:** gate green plus the three appends (manifest block, history, ledger). A round with a red gate is not closed.
