# Which skills fired, and what changed because of them

The owner's question, 2026-11-27: *"I keep telling you to put skills in and I
can't tell if it's helping because I don't know if you're actually using them."*
That is a fair question and it had no answer, because a skill that fires leaves
no trace. This file is the trace. `tools/skill-use.py` fails `make check` when a
row names a skill that does not exist, cites an artefact that is not there, or
carries a verdict that is not one of the five below.

| when | skill | what changed (the artefact) | verdict |
|---|---|---|---|
| 2026-12-01 | `adapting-skills` | `docs/skills/ps4-fault-triage.md` - the attempt ladder, added after counting six probes built and three run; the rule is "amend the one you have, not a fortieth playbook" | amended |
| 2026-12-02 | `definition-of-done` | `tools/mutate-selftest.py`, `docs/visualizers.csv` - a red gate has to be one verdict, so the bank's refusal of a rise is now a machine test that also proves the baseline is untouched, and thirteen rows record a missing comp instead of failing the register | working |
| 2026-12-01 | `definition-of-done` | `tools/aaa-bar.py` - the gate could fail a round for an unbanked gain and offered no way to bank it, so the done it demanded was unreachable; `--bank` makes it a machine step | working |
| 2026-11-27 | `decision-making` | `APPENDIX-PROBLEMS.md` - the "loader killed it before main" cause struck through and replaced by the 54-byte json reading | working |
| 2026-11-27 | `adapting-skills` | `docs/SKILL-USE.md` - this table, which turns "are the skills helping" into a check | new |
| 2026-11-27 | `adapting-skills` | `docs/SKILL-ROUTING.md` - the table the router is audited against | working |
| 2026-11-27 | `follow-the-rules` | `docs/ACCOUNT-SKILLS.md` - the register said 34 account skills while the account held 36 | working |
| 2026-11-27 | `record-before-repair` | `APPENDIX-PROBLEMS.md`, `docs/LEDGER.md` - the failure and the retraction recorded before the next build | working |
| 2026-11-27 | `ps4-pkg-build` | `tools/check-pkg.py` - two checks that fail by name on a package with no `sce_module` | working |
| 2026-11-27 | `build-proof` | `MANIFEST.md` §2 - the build id read back out of `eboot.bin`, not the MD5 | working |
| 2026-11-27 | `root-cause-map` | `APPENDIX-PROBLEMS.md` - three candidate causes ranked instead of the first plausible one | partial |
| 2026-11-27 | `the-meaning-of-understanding` | `MANIFEST.md` §2 - the GPU package row states what was not proven as plainly as what was | working |
| 2026-11-28 | `control-walk` | `rebuild/app.c`, `tools/host-walk.sh` - the press-every-control pass and its fixture, which found the dead L3, the shuffle cut, the missing rescan handler and the skipped subtitle lookup | new |

## What this table is not

It is not a scoreboard, and a count is not evidence of help. The only column that
matters is the third: an artefact that would look different without the skill.
A skill with many rows and no artefact is theatre.

## Retiring

A skill that has not fired in ten rounds, or whose failure no longer exists, is
retired here with its reason, and the failure it was meant to prevent stays in
`APPENDIX-PROBLEMS.md`. A skill set that only grows is accumulating, not adapting.
