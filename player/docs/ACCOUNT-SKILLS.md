# The account tier — the skills that exist, and which of them this tree carries

Written 2026-11-27. Read with `docs/SKILLS-COVERAGE.md`, which registers the
playbooks in this tree, and with `docs/SKILLS-README.md`, which indexes them.

## Why this file exists

The project used to say "thirty-eight playbooks in six segments" as if that
were the whole skill set. It is not. **Thirty-nine skills are held at account
level and thirty-nine playbooks live in this tree; nineteen names are in both
and twenty exist only in the account.** Until this file, those twenty were
invisible: no register, no owner, no check, and no way for a person or an agent
inheriting this repository to know they were there at all.

That would be a filing problem if the missing twenty were general habits. They
are not. **Seven of them are the entire procedure for making a visualizer look**
— the composition read, the lighting, the exposure, the motion phrasing, the
flash limits, the overlay, and the music-analysis contract. The current work is
looks. So the one part of the set this tree did not carry was the part the work
is made of, and a look-building agent handed this repository would have received
the acceptance test (`ps4-look-review`) without the skills that make passing it
possible.

The second defect this fixes: `docs/skills/ps4-look-review.md` hands off to
`vis-art-layers`, a skill the project had no record of. A hand-off to a name the
register does not hold is the same class of failure as a label with no code path
behind it (G16). The check in `tools/check-skills.py` now resolves every skill
name the look documents use against this table.

## The two tiers, stated once

| tier | where it lives | who reads it | how it is kept true |
|---|---|---|---|
| **playbook** | `docs/skills/*.md`, in this tree, 38 of them | anyone with the repository | `tools/check-skills.py` in `make check`: count, frontmatter, hand-off section, both registers, packed copy current |
| **account** | the agent's own skill store, 38 of them | the agent working here, and any agent sharing the account | a person refreshes it in Settings → Skills; this file is the snapshot, dated, with the drift disclosed below |

Nineteen skills are in both tiers. **They are not proven identical.** The account
copy is the one an agent loads; the playbook is the one a reader with a checkout
receives. Both exist on purpose — one is delivered, one is delivered *with* the
repository — and this file records the pairing rather than claiming a sync
nobody checks. Where they disagree, the account copy is what an agent will
actually follow, and the difference is a defect to fix in the playbook.

## The register

`tier` is `both` (in the account and a playbook here), `playbook` (a playbook
here, not in the account) or `account` (in the account only). `seg` is the
segment it belongs to in
`docs/SKILLS-COVERAGE.md`: F Method, B Platform, C Craft, **V Look**, D
Judgement, E Assurance, A Delivery. A skill marked `account` in a segment has no
playbook here and the segment is covered by the account tier alone.

| skill | tier | seg | what it answers |
|---|---|---|---|
| `task-tiering` | playbook | F | how much a task deserves, before anything else |
| `intent-to-concept` | playbook | F | the picture the person is holding, turned into something testable |
| `feature-spec` | playbook | F | what a round is for, as an acceptance table |
| `agent-brief` | both | F | handing a job to another agent or a person without this conversation |
| `ps4-fault-triage` | playbook | F | a wrong frame or failed run, bisected |
| `self-correction` | playbook | F | noticing mid-work that you are the cause |
| `round-closeout` | playbook | F | ending a round so the record stays true |
| `hardware-test-log` | playbook | F, E | what a console test lets you claim, and when the claim ages |
| `ps4-sdk-api-surface` | both | B | whether a system function exists, links, and its real arguments |
| `ps4-pad-input` | both | B | DualShock 4 bits, axes, and when input is suppressed |
| `ps4-fs-paths` | both | B | writable directories, `app0`, and a log that survives a crash |
| `ps4-dialogs-ime` | both | B | message dialogs, the on-screen keyboard, notifications |
| `ps4-net-http-ssl` | both | B | networking, HTTPS, range requests, in the order that works |
| `ps4-app-install-tiles` | both | B | installing and querying packages from inside an app |
| `ps4-audio-video-decode` | both | B | AvPlayer lifecycle, NV12, the codec ceiling |
| `ps4-web-browser-dialog` | both | B | showing a page, system browser or in-app dialog |
| `ps4-web-engine-ceiling` | both | B | what the console's WebKit can render |
| `ps4-gpu-piglet` | both | B | the GPU path, its capabilities and its four traps |
| `ps4-linux-build` | both | B | PS4 Linux kernels and a homebrew PKG installer |
| `design-system` | playbook | C | one token set for colour, type, space, motion |
| `ui-screen-authoring` | playbook | C | composing a screen from this shell's anchors |
| `theme-authoring` | playbook | C | a skin against measured contrast |
| `ps4-screen-render` | both | C | rendering any screen on the host and reading the pixels |
| `ps4-wordmark-lettering` | both | C | a fixed name set as lettering, not type |
| `logotype-hierarchy` | playbook | C | which line of a lockup leads |
| `ps4-visualizer-music` | account | V | the analysis contract: what a look is allowed to react to |
| `art-fundamentals` | account | V | notan, five values, focal hierarchy, edges - the composition read before building a look |
| `vis-art-layers` | account | V | a visualizer design comp as a stack of layers, judged by value and hue, not pixel statistics |
| `look-lighting` | account | V | key/fill/back, a motivated source, colour-temperature separation |
| `exposure-values` | account | V | luminance to pixel, black point, clipping budget, gamma - when a look is too bright or too flat |
| `motion-phrasing` | account | V | counts and phrases, accents, stillness - motion in a visualizer look that reads as noise |
| `photosensitive-safe` | account | V | the flash, area, saturated-red and stripe thresholds |
| `fullscreen-osd` | account | V | the transient overlay over full-bleed art |
| `quality-bar` | playbook | D | acceptable, good, exceptional, and what separates them |
| `crossing-gate` | playbook | D | what a result lets you claim, and whether a label is backed |
| `felt-experience` | playbook | D | whether a person would want it |
| `ps4-screen-critique` | both | D | a screen judged the same way every time |
| `ps4-look-review` | both | V, D | accepting or rejecting a rebuilt look |
| `ui-set-consistency` | playbook | D | whether the screens are one designed set |
| `ps4-state-matrix` | playbook | D | a screen judged on its states, not its fixture |
| `definition-of-done` | account | D | done as a machine verdict before handing over a build: killer checks, a gate, a stop rule |
| `critique-loop` | account | D | intent, evidence, the largest gap, the smallest fix |
| `root-cause-map` | account | D | the cause instead of the first plausible one: candidates ranked by base rate, one variable per test |
| `ps4-host-sanitize` | both | E | memory bugs found on the host, not the console |
| `cross-model-testing` | playbook | E | base and Pro as two machines, one ratio only when both rows exist |
| `control-walk` | playbook | E | every control pressed through the app's handlers, and three green runs before "complete" |
| `build-proof` | account | E | proving the artefact came from the source you just edited |
| `constructive-perfection` | account | D | done as fitness to a named existence, not an absolute |
| `ps4-pkg-build` | both | A | build, gate and decide whether a package may be installed |
| `ps4-console-loop` | both | A | FTP, install, run, pull the log, read it |
| `package-rollback` | playbook | A | getting back to a previous build |
| `release-checklist` | playbook | A | publishing without overclaiming |
| `notes-system` | account | A | notes that end in a decision and a ruled-out line |
| `the-meaning-of-understanding` | account | A | the artefact a real person can use, and the two-round ship rule |
| `teach-the-trade` | account | A | testing mastery by teaching it |
| `record-before-repair` | account | F | the failure in the record before a line of the fix changes; reading a console log for fault |
| `follow-the-rules` | account | F | record a failure, retract a claim, cite the manifest section - and the self-audit |
| `decision-making` | account | D | deciding why something failed: five-part record, candidates by base rate, one variable, kill criterion |
| `adapting-skills` | account | F | skills that predict something, leave a trace, and get retired |

**Count: 59 rows — every name in either tier, so nothing is held twice by
accident and nothing is missing from both. 19 `both`, 20 `playbook`, 20
`account`; the account holds 39, this tree holds 39.**

## The look set, named as one thing

These nine are what `docs/LOOK-BRIEF.md` hands to whoever builds a look. Eight
are account-only; the ninth, `ps4-look-review`, is also a playbook here because
the acceptance test has to travel with the repository.

`art-fundamentals` → `vis-art-layers` → `look-lighting` → `exposure-values` →
`motion-phrasing` → `ps4-visualizer-music` (the contract for what may drive the
picture) → `photosensitive-safe` → `fullscreen-osd` → `ps4-look-review`.

The order is not administrative. A look rebuilt with the lighting skill and not
the composition skill reads as a lit object with no subject; one built with the
composition and not the exposure skill clips its own highlights. The two
failures have both happened here.

## The seven that were unreferenced

`ps4-visualizer-music`, `art-fundamentals`, `look-lighting`, `exposure-values`,
`notes-system`, `fullscreen-osd`, `the-meaning-of-understanding` appeared in no
project document at all before this file. All seven are now owned by a segment
and six of them by `LOOK-BRIEF.md`; `notes-system` and
`the-meaning-of-understanding` are working methods with no artefact of their own
and are named here so they are not rediscovered as new.

## What this file does not prove

- **That the account still holds these thirty-nine.** It is a snapshot taken
  2026-11-27. A skill added, renamed or removed in the account after that date is
  invisible here until someone refreshes this table. Refresh: Skills → Skills
  list, compare names, edit this table, run `make check`.
- **That a `both` pair is textually the same.** Only the name is checked.
- **That a skill is any good.** The admission test and its evidence live in
  `SKILLS-COVERAGE.md`; this table is an inventory, not a grade.

## Where this hands off

- **From:** `docs/SKILLS-COVERAGE.md` — the segments and load order this table
  indexes by.
- **To:** `docs/LOOK-BRIEF.md` for the look job, and `docs/SKILLS-README.md` for
  the one-line index a reader starts from.
- **The join:** a hand-off that names a skill no register holds — the
  `ps4-look-review` → `vis-art-layers` join that had nowhere to point until now.
- **Stop:** when the table is complete against the account list and `make check`
  resolves every name. Do not grow it with descriptions; that is what the skill
  itself is for.

## Amended 2026-11-28 — thirty-nine, and one of them is general

The count in this file was thirty-eight on 2026-11-27. It is now **thirty-nine**:
`constructive-perfection` was added, at the owner's instruction, as the general form
of what this project's audit produced — "perfection" restated as a standard
constructed for the existence the thing will be used in, and judged by whether it
holds there.

Its five checks are the five failures a seven-day audit of this record actually
produced, none of which is specific to a PS4: pair a claim with its own artifact,
repeat until the output is byte-identical, let a machine count rather than tally by
hand, write the boundary into the standard, and never let a bulk fix rewrite the
rule it was fixing.

Also amended on the same day, with dated sections rather than rewrites:
`build-proof`, `ps4-pkg-build`, `definition-of-done`, `notes-system`,
`adapting-skills`, `follow-the-rules`. The two that exist as playbooks here —
`build-proof` does not, `ps4-pkg-build` does — were synced into this tree in the
same turn, because an account copy and a repo copy that disagree are two truths,
which is the defect this whole audit was about.

## Amended 2026-11-28 — the register caught up, and gained the pass that presses everything

The amendment above named `constructive-perfection` but wrote no row for it, so the
table still held 38 account-held names while the prose said thirty-nine. The table
was the half that was wrong. This round adds that row (`account`, D) and
`control-walk` (`playbook`, E) — the procedure v169 produced: every control
pressed through the app's own handlers, and three identical green runs before
"complete" is written. **59 rows: 19 `both`, 20 `playbook`, 20 `account`; both
tiers hold 39.** The opening paragraph's "fifteen" was also wrong when it was
written — there were nineteen account-only names, now twenty — and
`tools/check-skills.py` counts rows rather than prose, which is how the prose
could drift while the check stayed green.
