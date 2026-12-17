# Generations: what this becomes, and what has to be true now for it to survive

Written 2026-11-29 at v173, at the owner's request: *"simulate several generations
of lifetimes in conceptualize what all of this would inevitably become and see if
that changes the way we look at things."*

A simulation is only worth the decisions it changes. So each horizon below states
what is still true, what has rotted, how the record would show it, and the one
change it implies - then the last sections name the changes that were made as a
result, the ones deliberately refused, and the predictions that would prove this
document wrong.

**What this document cannot claim.** It contains no measurement of the future. The
facts it cites are from this tree and from public records, and each is marked
either *measured here* (`MANIFEST.md` §2, `docs/LEDGER.md`) or *public record*
(`docs/COMPATIBILITY.md` §"Researched 2026-11-29"). Everything else is inference,
and is written as inference.

---

## H1 - One year: same desk, same console, one more firmware

**Still true.** The console is a PS4 Pro on 12.52 with GoldHEN; the package at
the package `Ultimate-Media-Player-v173.pkg` at the tree root is installable; the build id in
the built `eboot.bin` (a build output, not a repository file) proves which source produced it; `make check` still runs
offline because every checker is standard-library Python.

**What rots first.** Not code - *memory*. The reason a rule exists stops being
obvious: why `lip` is a role, why the contrast gate checks cards, why Circle never
quits. A year of small edits is enough for someone to "clean up" a rule whose
failure is no longer in anyone's head.

**How the record shows it.** A rule weakens while its evidence stays put:
`docs/LEDGER.md` rows keep citing a failure that the current code no longer
prevents. The signal is a rule edited without a matching ledger row.

**The change it implies.** Every rule needs an executable consequence, not a
paragraph. Two of those exist already - the contrast floor in
`tools/check-contrast.py`, the packaging gate in `tools/check-pkg.py` - and the
new `tools/check-refs.py` extends the same idea to documents: a claim that names
a file fails the gate when the file is gone.

## H2 - Three years: a different agent, and an owner who remembers the shape but not the details

**Still true.** The git history, `MANIFEST.md` §2, `AGENTS.md`, the 39 playbooks
and 50 rules, the package archive, the passports in `files/passport/`.

**What rots.** Context. A new agent inherits conclusions without the arguments
that produced them, and the most expensive failure mode is not ignorance - it is
confident wrongness: rebuilding a solved problem, or "improving" a value that was
tuned against a measured failure.

**How the record shows it.** The same defect returns with a new name. The project
has already seen this: the theme label existed twice (`MANIFEST.md` §2, v168 and
v171), and the Settings screen was once rebuilt from an old binary because a link
failed silently (`docs/skills/ps4-screen-render.md`).

**The change it implies.** A cold start must be a test, not a hope: a fresh
reader must be able to go from checkout to verified package using only the tree.
The artefacts that make that possible are the build commands in `AGENTS.md`, the
passport for the shipped release, and the fact that `make check` names what it
verified rather than asserting health.

## H3 - Eight years: the console this was built on is gone

**Still true.** Source, packages, passports, documentation, and the numbers that
were measured on hardware while it lived.

**What rots, in order of certainty:**

1. **The console.** A dead drive, a dead APU, or a firmware so new the exploit
   chain is gone. Public record: GoldHEN's GitHub release supports 5.05 through
   11.00, ko-fi builds go further, and nothing guarantees a 2026 console is
   exploitable in 2034.
2. **The toolchain.** `$HOME/.cache/ps4-toolchain` is already documented as
   wipe-able, and `$HOME/openorbis` is a working copy of an upstream project that
   can move or vanish. `tools/fetch-deps.sh` and the bootstrap script are the only
   things standing between the tree and an unbuildable archive.
3. **Every live service.** A log receiver, an update URL, a hosted anything. This
   is why `[net]` is empty by default in the shipped config and why the app has no
   account, no cloud and no required server.

**How the record shows it.** `make check` passes on a machine that cannot build a
package, because no gate step requires the console toolchain. That is by design
for day-to-day work and a trap for an archive: green checks do not prove the
package can still be produced.

**A gap this simulation found while writing it.** The status board is
generated *outside* the project folder, so an archive of the tree alone
loses it. That is acceptable because the board is a rendering of checks that
live inside the tree (`tools/status.py` runs them); the durable part is the
check, not the page.

**The change it implies.** The package is the primary artefact and the source is
the secondary one - not the reverse. A future reader must be able to install and
use what was shipped without compiling anything, which is why one package per
build and a rollback copy are delivery rules, and why the passport records the
toolchain *used*, not a toolchain required.

## H4 - Twenty years: nobody alive who ran it

**Still true.** A `.pkg` file, its MD5, a build id inside `eboot.bin`, a JSON
passport, and prose. Nothing else is guaranteed.

**What is knowable from those alone:**

- the package is intact (MD5 matches the passport),
- the package corresponds to a named source state (build id suffix = source hash),
- what the app did (the document describes screens and controls),
- what was verified and what was only assumed (the status tables in
  `docs/REMOTE.md` and `docs/COMPATIBILITY.md` were written for exactly this).

**What is not knowable.** Why the accent is that green. Whether the light theme
was judged on glass or only rendered. Which of the 39 skills were actually load-
bearing. That is the honest residue of any project, and the defence is that the
record says which questions it answered.

**The change it implies.** Facts must be separable from narrative. A stranger
cannot be asked to trust a changelog; they can be given a hash, a build id, and a
document that marks its own inferences.

---

## The invariants, and what enforces each

If this list is wrong, the document is decoration. Each row names the check that
fails when it stops being true.

| invariant | enforced by | if it breaks |
|---|---|---|
| the shipped package matches its recorded hash | `tools/passport.py --verify` in `make check` | corruption or a switched file stops the round |
| a build id names its source | `tools/check-pkg.py` | package is not evidence of the source |
| no theme text sinks into the surface it sits on | `tools/check-contrast.py` | a palette ships unreadable |
| a document that names a file is not lying | `tools/check-refs.py` | the projection drifts from the tree |
| rules keep their evidence | `tools/check-manifest.py`, `tools/rule-index.py` | a rule outlives its reason |
| the skills stay complete and hand off | `tools/check-skills.py`, `tools/skill-use.py` | knowledge leaves with an agent |
| a release is reproducible in shape, not bytes | `tools/buildstamp.py` | the MD5 is mistaken for proof |
| the app works with nothing configured | `[net]` empty by default, host walk | a service becomes a dependency |

## What changed today, because of this simulation

1. **`tools/passport.py`** - emits `files/passport/v173.json` (package size and
   MD5, build id, source hash, commit, compiler and Python versions) and verifies
   every passport in `make check`. A pruned package reports `archive-only` instead
   of failing; a present package that does not match fails hard.
2. **`tools/check-refs.py`** - every path this document names must exist, and
   every passport must parse and carry its keys. Added to `make check`.
3. **This document** - the projection, the invariants, the refusals, and the
   falsifiable predictions below.
4. **`MANIFEST.md` §9** - one pointer, so a future reader meets the invariants
   before the history.

## What the simulation says NOT to change

- **No server in the path of normal use.** v172's push is opt-in and empty by
  default; H3 says a live endpoint is the first thing to disappear. Playback must
  never wait on a network.
- **No database, no account, no cloud.** The console's own filesystem is the
  store, and the package is the distribution.
- **No byte-reproducibility ambition.** `create-gp4` and PkgTool stamp timestamps;
  the project already records that the build id, not the MD5, proves the source.
  Chasing byte equality would spend rounds for a property the format refuses.
- **No rewriting history to look consistent.** Superseded wording stays; the
  ledger is the point.

## Decisions and who owns them

| decision | reversible? | owner | status |
|---|---|---|---|
| passport per release becomes a gate step | yes, delete two lines | desk | **decided and enforced** |
| documents naming files are gated | yes | desk | **decided and enforced** |
| push telemetry stays off by default, opt-in per console | yes | owner | **decided** (v172) |
| a hosted receiver so the desk can read logs without the owner's PC | yes, unpublish | owner | **open - needs his yes** |
| Daylight becomes the default theme for new installs | yes | owner | **open - he judges it first** |
| any move to another console generation | no | owner | **not proposed** |

## Predictions that would prove this wrong

Written so they can fail:

1. By the end of 2027, at least one rule in `AGENTS.md` will have been edited
   without a matching `docs/LEDGER.md` row - if that has *not* happened, the
   rule-evidence invariant is stronger than this document assumes.
2. The first rebuild by someone who has not read this conversation will fail at
   packaging (signing or `libc.prx`), not at rendering - the packaging knowledge
   is the least transferable part of the tree.
   **Measured 2026-11-29:** it failed *earlier* than predicted - first at the
   gate's own first line (`test/` was never committed) and then at the
   dependency fetch (a hash pinned against a branch that had moved), and only
   then at the Sony modules. Directionally right, specifically wrong; the
   first two walls are fixed and `docs/COLD-START.md` records the third as
   unfixable by design. The attempt is `tools/coldstart.sh`.
3. `tools/check-contrast.py` will catch a regression the owner never reports,
   because unreadable text is felt before it is described.
4. If the console dies before the passports are used, the packages will still
   verify - and nothing else about the project will be checkable without them.

## Review triggers

Re-open this document when: a new console generation is proposed, the toolchain
can no longer be fetched, the shipped package changes hands, or a rule is edited
without evidence. Not before - a projection reviewed weekly becomes ceremony.

## References

Every path here is checked by `tools/check-refs.py`.

- Build and gate: `Makefile`, `AGENTS.md`, `tools/buildstamp.py`,
  `tools/check-pkg.py`, `tools/check-contrast.py`, `tools/check-refs.py`,
  `tools/passport.py`.
- State and history: `MANIFEST.md`, `docs/LEDGER.md`,
  `docs/COMPLETE-AS-OF-2026-11-29.md`, `tools/status.py` (the status board it writes).
- Design and platform: `docs/THEMES.md`, `docs/REMOTE.md`,
  `docs/COMPATIBILITY.md`, `docs/skills/theme-authoring.md`,
  `docs/skills/ps4-screen-render.md`.
- Artifacts: `files/passport/`, `Ultimate-Media-Player-v173.pkg`,
  `tools/remote/sink.py`, and the build id that a rebuild writes into eboot.bin.
