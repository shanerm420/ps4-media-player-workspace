# Self-audit, 2026-11-28 — the agent's own error rate in the session that audited everything else

The owner's instruction: apply constructive perfection to the thing producing the
work. The doctrine says a standard is built for an existence and judged by whether
it holds there — so this page cannot be "I was careful". It has to be a count, with
the instrument that catches each defect, and a boundary.

One working session. Twenty-three ledger rows. **Fourteen distinct defects authored by
this agent, eighteen instances once repetitions are counted.** All fourteen were caught
here, before the owner found them, except one that was delivered in a message and
corrected in the next. One required restoring two build artefacts from safety
copies taken minutes earlier.

## The count

| # | The defect | Instances | Caught by | The instrument that catches it next time |
|---|---|---|---|---|
| 1 | Wrote `gate 19/19` for a 14-tool gate — a sub-tool's count quoted as the gate's | 13 rows | reading a rule against the tool that made the number | `docs/OPERATING-RULES.md` R-B; every count names its tool |
| 2 | A bulk find-and-replace rewrote the sentences that **quote** the bad wording, including rule R-B, which then read *"write X, never X"* — forbidding the correct form and permitting nothing | 4 | re-reading the rule after the replace | `notes-system`, `follow-the-rules`, R-B's wording now quotes the bad form inside a sentence that still works |
| 3 | Summarised a 17-row matrix as "ten of seventeen match"; the rows counted to seven | 2 | recounting by hand | `definition-of-done` rule 4 — a machine prints the number the prose uses |
| 4 | Put `right.sprx` at 4,096 bytes — the *directory* size from `ls -l sce_sys`, not the file (102,864) | 1 | the row checker FAILED the row | `docs/SDK-BASELINE.md` verifier compares the file, never a listing |
| 5 | Corrected a range in one document and left it stale in another (21-27 vs 22-27) because the edit's condition tested the wrong string | 1 | `grep` of both documents for the same number | the duplicate-fact check: after editing a fact, grep every carrier |
| 6 | `rm -f` on a list that included a directory aborted mid-chain **after** deleting `eboot.bin` and the package | 1 | the next `md5sum` returning nothing | use the project's own `clean` target; take safety copies before any deletion of a shipped artefact |
| 7 | Reported a console build that had not happened — `make` answered "up to date": exit 0, zero-byte log, unchanged package MD5 | 1 | `wc -c` of the log, and knowing the package is not reproducible | `build-proof` — exit 0 is not a build |
| 8 | Read an sfo with the type codes inverted, printing `CATEGORY = 25703` for `gd` and `TITLE = 1769237589` | 2 | looking at the values and asking whether they were plausible | `ps4-pkg-build` §11: `0x0204` string, `0x0404` integer |
| 9 | Presented a checker's noise as candidate findings — 24 digest "mismatches", 127 "missing files", none real | 2 sweeps | tracing each one to its cause | `notes-system`: report the false-positive count beside the findings |
| 10 | Recorded three earlier sessions' worth of duplicated registers, stale corpora and undated instructions as if they were current (this one predates the session; it is listed because it is the same author) | 6 | the class sweep | R-A through R-D |
| 11 | Added rule `R-E` into the `R-A`..`R-E` namespace, which `tools/rule-index.py` does **not** read — it builds `R1`-`R32` out of the knowledge base and `AGENTS.md`, so the new rule is machine-invisible while sitting where an indexed rule would sit | 1 | asking why the rule count stayed at 50 after a rule was added | the namespace note now printed above the five operating rules: two sets share the letter R and only one is indexed |
| 12 | Guessed the exact wording of rule R-D from memory to anchor an edit, instead of reading the file first — the edit missed and wrote nothing | 1 | the anchor printed `MISS` | never type an anchor from memory: `grep` it, then edit. Cheap, and the failure is silent otherwise |
| 13 | Typed `../../Ultimate-Media-Player-v160.pkg` from memory of the directory layout; the file is one level up, so `stat` failed | 1 | `stat: cannot statx` | never type a path: `ls` it first. Nine characters of guessing cost a failed command and a corrected claim |
| 14 | Declared `src/video_orbis.c:819` a defect (`pitch*vh` vs `pitch*align16(vh)`) after reading that one line, without reading the three lines above it, where `vh` is already `(h+15)&~15`. The defect was mine; the app was right. Cost: a false ledger row and a false open question, one turn | 1 | the other agent asked "does your height read 1080 or 1088?", which forced me to open the function | read the definition of every symbol in a line before calling the line wrong. One screen of context, once |

**Rows 12 to 14 were added after this page was first written**, one turn after it
claimed to be "counted, not remembered". That is the finding: a hand-tallied audit is
incomplete at the moment it is written, and the only reason these two surfaced is
that the commands failed loudly. A guessed path that happened to exist would have
left no trace at all.

## What the count says about the standard

**Fourteen defects in one session is not a good score, and it is not the number that
matters.** What matters is that thirteen of fourteen were caught by an *instrument* — a
checker that failed, a rule that contradicted itself, a log that was the wrong
size — rather than by memory or by feeling. The one that got through (the matrix
tally) was caught by recounting by hand, which is exactly the instrument the
record already says is weakest.

So the standard this agent should be judged by is not "makes no mistakes". It is:

1. **Every defect is caught before the owner has to catch it** — nine of ten holds;
   the tally did not, and is the reason rule 4 exists now.
2. **Every caught defect leaves an instrument** — a check that fails, a rule that
   reads correctly, a skill section that loads at the moment of use.
3. **The correction is recorded in the same turn** — twenty-three rows, ten of them
   carrying a defect of mine.

## The boundary — what this audit cannot check about itself

- **Whether the record is read.** Every instrument above lives in a file. Whether
  the next chat loads it is not something this chat can verify. The honest state is
  `written, not yet exercised`.
- **Whether a future session repeats these.** The prediction is falsifiable and
  belongs to the next session, not this one.
- **The one claim it cannot make.** That the agent is now less likely to err. What
  changed is that ten specific errors have a named catchers; nothing here says the
  eleventh error is anticipated.
- **Everything about the console**, as always.

## The sentence worth keeping

The owner said a thing is only as perfect as the existence it can be used in. For
this agent the existence is: no memory between conversations, one context, and a
record that outlives it. Judged against that existence, the only perfection
available is **a mistake the record catches** — and a rule left behind that catches
it for whoever comes next.
