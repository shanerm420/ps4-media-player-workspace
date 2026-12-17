---
name: agent-brief
description: Write a brief another agent can execute without this conversation - role, inputs with hashes, exact commands, what done means in numbers, and what it must not do. Use when handing work to another agent or a person, or when a handoff has already bounced once.
---

# Briefing another agent

A brief is judged by one thing: can the recipient finish the job without asking
a question you could have answered. Everything below exists because a handoff
failed without it.

## The eight fields

1. **Role, one line.** What it is acting as, and what it is not.
2. **Goal, one sentence.** The artifact, not the activity. "A package that
   installs and runs", not "work on the build".
3. **Context it cannot infer.** The three documents to read, in order, by name -
   never "read the repo". A 130 KB manifest with no pointer is not context.
4. **Inputs, with identity.** One URL per file, a byte size and an MD5 or
   SHA-256 for each. A brief that says "the bundle" is a brief that will fetch
   the last one.
5. **Allowed.** Which branch to work on, which files it owns, what it may
   install.
6. **Forbidden.** Pushing to main. Rewriting published history. Replacing a
   document it did not write. Committing binaries. Guessing a number.
7. **Procedure.** Numbered, paste-able, exact commands in order. Every command
   must be one you have run yourself.
8. **Done, in numbers.** "Inside its recorded cost on `make bench-looks`, three runs", "check-pkg 17/17",
   "`make check` exits 0". If done cannot be measured, it is not done.

Plus a stop condition: what to do when blocked (report, do not improvise), and
what format to report in.

## Tag every claim

Write `verified`, `assumed` or `blocked` beside anything that matters, and say
what verified means - ran here, on this date, with this output. An untagged
claim reads as a fact to whoever picks the brief up.

## Delivery, assuming their tooling is worse than yours

- **Assume archives are refused.** One uploader in this project rejected `.zip`
  outright. Ship a paste-able numbered procedure plus a single file URL, and keep
  a plain HTML page as the fallback.
- **Verify the link by re-downloading it** and hashing what comes back, before
  the brief is sent. A URL that 404s after the recipient starts is a lost day.
- **Name the hash in the brief**, so they can tell a truncated download from a
  wrong one without asking.

## Do not hand over your history

A bundle that carries its own copy of a living document - a ledger, a changelog,
a checklist - will overwrite the one in the tree it is applied to. Say explicitly:
**absorb rows, never replace the file**. This project lost that argument once,
with a bundle whose ledger would have replaced fifty-five rows of history.

## What the brief may promise

Only what you ran. "This builds here, at this commit, with this toolchain" is a
promise. "This works" is not - and the recipient will quote it back to you when
it does not.

## Where this hands off

- **From:** `feature-spec` — the spec is the material the brief carries; a brief without one is a wish.
- **To:** the agent or person executing it, and back to `round-closeout` when the return is judged.
- **The join:** a brief that omits the file hash, the exact command and what "done" means in numbers hands over an opinion, and a returned artefact nobody can match to a source is not evidence (G16).
- **Stop:** one bounce: if the brief comes back wrong, rewrite the brief, not the executor. Two bounces means the job was not ready to hand over.
