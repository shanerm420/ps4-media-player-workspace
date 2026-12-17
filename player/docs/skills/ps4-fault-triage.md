---
name: ps4-fault-triage
description: Find the cause of a wrong frame, a wrong number or a failed console run before changing code - reproduce on the cheapest canvas that can show the fault, bisect host against console, one probe per run, and stop after three failed fixes. Use whenever something is wrong and the cause is not known, and when planning the next probe or package - an attempt that cannot fail informatively is a rehearsal.
---

# Cause before code

Everything else in `docs/skills/` assumes you know what you are doing. This is
for the other state: the frame is wrong, the run failed, the number moved, and
the reason is a guess.

## The failure it prevents, which this project has paid for

On this platform the evidence arrives late and expensive: edit, build, FTP,
install, run, read. So the instinct is to change the thing that looks wrong and
ship another package. Three guesses in one evening is three console trips, and
each guess makes the next one harder because now two things have changed.

Two concrete defeats are already in the record:

- The first "clean sanitizer run" was the **normal binary**. The cause was not in
  `src/` at all - `make` does not treat a changed `CFLAGS` as a prerequisite, so
  the instrumented build never happened and the evidence was from the wrong
  program. A triage step that proves *which binary produced the evidence* would
  have caught it in one `ldd`.
- The per-pass `glFinish` cost 13-14 ms, and it was found by measuring, not by
  reading. Four GPU traps in `ps4-gpu-piglet` were each one guess away from
  being "the driver is broken".

## Step 0 - which canvas can even show this?

Before a hypothesis, decide whether the fault is observable at all from where you
are standing. This is the localisation that saves the trip.

| symptom | host preview shows it? | first probe |
|---|---|---|
| layout, spacing, clipping, ellipsis | yes, and only if you render **both** canvases | `one <mode> 0 1920 1080` and `960 540` (`ps4-screen-render`) |
| colour, material, translucency, accent | yes, from the pixels | sample the frame (`ps4-screen-render` §6) |
| memory corruption, use-after-free | yes, under ASan | `ps4-host-sanitize`, and prove the flags took with `ldd` |
| frame time, present path, tearing | **no** - host numbers only rank approaches | console, three runs, drift control |
| decode, audio pull, controller input | **no** - the preview draws a `UiModel` | the console log (`ps4-console-loop`) and the matching playbook |
| a key that does nothing | **no** - the preview does not press buttons | read `main.c`'s key handling |

A fault in the bottom half of that table cannot be triaged on the host. Say so
and go to the log; do not "fix" a timing symptom with a layout change.

## Step 1 - reproduce, and quote the wrong output

One command, already run once, that shows the fault. For a frame that is the
`one` invocation and the pixels you object to, named by coordinate. For a console
run that is the log lines, pasted.

No reproduction means no cause, only a hypothesis. Write it down as one.

## Step 2 - bisect the two binaries

The host and the console compile the same `src/`. That gives a free bisection:

- **Wrong on the host, wrong on the console** → the drawing code. Fix it on the
  host, where the loop is twenty seconds.
- **Clean on the host, wrong on the console** → the difference is the platform:
  libc, the present path, timing, the GPU, or the packaged file set. The next
  probe is the log, not the code, and `src/` is probably innocent.
- **Wrong on the host, fine on the console** → the host is lying: a stale
  binary, a missing `-DUI_FONT_ATLAS`, a frame from a previous process. Check the
  identical-numbers tell below before believing either side.

## Step 3 - rank hypotheses, one probe each

Write three to five, each with a prediction: "if X is the cause, changing Y makes
it go away". Rank by cheapest to falsify, not by most likely. Then run **one**
probe per pass. A pass that changes the layout, the palette and the font has
three suspects and no data.

The assumption ledger is three columns and lives in the round's notes:
what you believe, whether it is verified, and what you checked. Chase the
cheapest to verify first - this project has spent console time on assumptions a
one-line `ldd` or a pixel sample would have settled.

## Step 4 - fix at the first wrong value

Fix the place where things first go wrong, not where it shows. Here that usually
means one of two things:

- A drawing call taking raw device pixels where it should take `px()`/`py()`.
  The clipped frame is one symptom; the other nine raw calls at 960 are the rest
  of the bug.
- One screen drawing its own version of something the shell already owns. The
  mismatch you can see is one of the copies.

## Step 5 - stop rule

After **three** fixes that did not work, stop. Revert to the state before them,
and report what was reproduced, what was ruled out, and what is still unknown.
Three failed fixes means the model of the fault is wrong, and a fourth guess
costs a console trip to learn the same thing.

## Known tells in this repository

- **Identical numbers.** If two renders come back byte-identical after a source
  edit, the rebuild did not happen. `make -C preview -B` or delete the binary.
- **State carried between frames.** The preview overwrites `one-shot.bmp`; a
  long-lived process can carry a baked background or a timing ladder into the
  next frame. One process per frame.
- **Mode numbers that lie.** Mode 4 is not the settings screen; mode 22 is. Read
  the `SHOT_*` enum instead of trusting the name.
- **A clean report from a stale artefact.** Any claim about a binary, its flags
  or its inputs is only as good as the check that it was the binary you think.

## Evidence boundary

Triage proves a cause for the case you reproduced, on the canvas you reproduced it
on. It does not prove the class of fault is gone, and a host cause does not
explain a console symptom. Say which of the three bisect outcomes above you
actually reached.

## The attempt ladder - a failure has to buy a narrower question (added 2026-12-01)

The triage above is for a fault. This is for the loop around it, and it exists
because of a count in this tree rather than an opinion: **six probe packages
were built for the background-audio question (v1.14 to v1.19) and three ran.**
v1.15, v1.18 and v1.19 were each gated, hashed, given a ledger row and never
installed, and v1.18's single arm was folded into v1.19 before either could be
run. That is not bad luck; it is what happens when a package is easier to build
than to run.

So an attempt is defined before it is built, in four lines, and it is not an
attempt until all four exist:

```
question:   does a fake-signed title get the suspend deferral?
prediction: granted - the launcher does not check the signature here
if wrong:   the deferral is a licensed-title privilege, so the next test is a
            different title category, not a different argument to the same call
costs:      one install, one run, one log pull
```

**1. A prediction that can be wrong.** v188's lesson applied to attempts: a
check that cannot fail is a rehearsal. "See what happens" is a run whose result
nobody can be surprised by, and it teaches nothing when it comes back.

**2. Bundle by install, one variable per run.** v1.19 carries three arms (power
lock, BGM state, suspend gate) because one install answers all three and none
can influence another. v1.18 carried one and cost the same trip. Questions that
share an install and cannot interact belong in one package; questions that can
interact stay in separate runs even when that costs a trip.

**3. Never build a package that no pending run will install.** This is the rule
the count above breaks. Before a build, name the run it is for; if the honest
answer is "the one after next", the package is not ready to exist.

**4. The failure has to narrow the space.** Write what the result ruled out. "No
handle came back" rules out nothing if three call shapes went untested, and a
result that rules nothing out was mis-designed - fix the design before the next
build, not the argument.

**5. The same question twice is a model error, not bad luck** (`AGENTS.md` R31).
When the same refusal returns, the next attempt changes the *kind* of evidence -
a different caller, a different title category, a read instead of a write - not
the value of the same argument.

**Stop rule.** Two unanswered attempts pending is the limit: stop building and
get a run, or withdraw the older package and say so in the ledger. A queued
package is a decision already made; a third one queued beside it is a decision
being avoided.

## Where this hands off

- **From:** `self-correction` when the fault may be yours, or a failed row from `hardware-test-log`.
- **To:** `hardware-test-log` — the probe becomes the row that records what the fault was.
- **The join:** a timing symptom does not exist on the host: chasing a console frame time in the preview measures a different machine and produces a fix for a defect nobody has.
- **Stop:** one variable per run, three fixes maximum (G2). Then stop and revert to the last known-good package.
- **To the ladder above:** when the failure is not a fault but a queue of
  attempts, this skill's step 5 stops the guessing and the ladder stops the
  building.
