# Build self-audit — the questions I was still paying the console to answer

2026-11-25. After the authority rule (G11), the standing question was "what is
still unknown, and how much of it could the build answer by itself?" This is that
account. Every verdict below is either **measured here** (a command whose output
is quoted) or **researched** (a source, cited), never assumed.

The rule that produced the list: a question that the repository, a host build or
a tool can answer is a defect in the round if it is put to the console instead
(R30, `docs/OPERATING-RULES.md`). The console is for what only the console knows.

## The findings

### 1. The binary did not say which build it was — **defect, fixed**

`#define BUILD_ID "v124"` was hand-typed in `src/main.c`. Eleven packages later
it still printed `v124`, so a console log could not be matched to a build, and
the trip sheet asked the owner for a version line that would have contradicted
the package. **Measured:** `grep BUILD_ID src/main.c`.

Now `BUILD_ID` is `"v" BUILD_VER "-" BUILD_SRC`, both supplied by
`tools/buildstamp.py` from the Makefile and a hash of the source tree. The boot
line reads `main entered (build v1.36-ca00ee89f3da)`, and that string is in the
shipped `eboot.bin` (`strings -a eboot.bin`).

### 2. A package is not a function of its source — **measured, and now checkable**

The Makefile comment claimed "identical source gives an identical package". It
does not. **Measured:** two packages built from the same source, same
`eboot.bin`: `pkg.gp4` `f4636fd1…` versus `a87a9b9d…`, package `3d3cfefccba9…`
versus `0c2c96b9bb64…`.

**Researched cause:** `create-gp4` writes `volume_ts` from `time.Now()`
(OpenOrbis `cmd/create-gp4/main.go`), and `PkgTool.Core` rewrites `PUBTOOLINFO`
with `c_date`/`c_time` from `DateTime.UtcNow` when the GP4 gives no date
(LibOrbisPkg `PKG/PkgBuilder.cs`). `create-fself` by itself is deterministic —
no clock, no random padding (`pkg/fself/FSELF.go`).

**Consequence:** an MD5 names a build, never a source state. What proves the
source is the `BUILD_SRC` hash, which `tools/check-pkg.py` now extracts from the
package's `eboot.bin` and compares with the tree it is being shipped from.

### 3. The documented gate never ran — **defect, fixed**

R23 says no package is handed over until `tools/check-pkg.py` passes. **Measured:**
the script had zero callers — not in the Makefile, not in `make check`, not in any
tool. The rule described a gate that did not exist.

It is now a prerequisite of every package build (after `pkg_build`) and of
`make handover` through a phony `pkgcheck`, so an already-built package is
re-checked on the way out.

### 4. A version bump did not reach the package — **defect, fixed**

`sce_sys/param.sfo:` had no prerequisites, so changing `VERSION` in the Makefile
left the old `APP_VER` in place. **Measured** on the first v135 build: the package
came out byte-identical to v134.

Fixed twice over: the SFO now depends on the `Makefile`, and it is written to
`.tmp` and renamed, so an interrupted build cannot leave the half-written file
that `make` then keeps — the BREW00102 "Corrupted Data" bug. `check-pkg.py` now
also compares `APP_VER` and `VERSION` against the Makefile and requires `PKGVER`
to be `VERSION` without the dot.

### 5. The SFO check asked for keys the console does not need — **defect, fixed**

The gate (which had never run) required a `FORMAT` entry and exactly 11 entries.
The real file has 13 and no `FORMAT`, and those packages install and run.
**Measured:** `read_sfo("sce_sys/param.sfo")` → 13 keys, `FORMAT` absent.

The expected set is now read from the Makefile's own `sfo_setentry` lines, so the
recipe and the check cannot drift; the hard list is reduced to the keys the
console is known to need (`TITLE`, `TITLE_ID`, `CONTENT_ID`, `APP_VER`,
`VERSION`, `CATEGORY`).

### 6. Changing a build flag recompiled nothing — **defect, fixed**

Make does not treat compiler flags as prerequisites, so `make VIS_PLATE_FX=1` on
a tree previously built with plain `make` recompiled nothing and shipped a
package with the effects compiled out. **Measured after the fix:**
`make VIS_PLATE_FX=1` twice → 0 compiles the second time; `make` plain → 21
compiles, which is every object.

`build/.flags` holds the behaviour-changing flags and is rewritten only when they
change, so it forces exactly the rebuilds it should.

### 7. The hardware probe was silent whenever a tier was set — **defect, fixed**

`quality probe:` was logged only inside `if (tier == 0)`. The trip sheet asks for
that line, and anyone who sets `[quality] tier` would never see it. It now logs on
every run, and the tier is still only chosen from the probe when the config says
`auto` (`tier == 0`).

### 8. Does the console refuse a same-or-older `APP_VER`? — **not established**

**Researched, unresolved.** No documentation found for retail 12.x with GoldHEN
that compares `APP_VER` of a base package against the installed title and refuses
it. Community reports describe an overwrite prompt on reinstalling, and PSDevWiki
documents `APP_VER` as `XX.YY`, max 8 bytes, without an install-time comparison
rule. This stays an unknown, so the practice is unchanged: **bump the version
every handover** and treat a prompt as normal.

### 9. The icon claim is now checked, not remembered

`check-pkg.py` reads the PNG header and fails unless `sce_sys/icon0.png` is a
512×512 PNG. **Measured:** `512x512`, pass.

## What is still console-only, and why

| Question | Why no local answer exists |
|---|---|
| What `sceKernelIsNeoMode()` / `sceKernelGetCpuFrequency()` return here | They are the console's own readings; the host has no equivalent |
| Whether the ladder climbs back on this machine | Needs sustained frame times from the real present path |
| The present-path floor and per-style p95 | The host is ~4× faster and has no flip wait; host numbers only rank |
| Whether the plate effects look right | Eyes on a television; the preview is the same code, but not the same picture |
| Whether the install itself succeeds | FTP, Package Installer and the console's own versioning |

## What this changes in the method

The gate now checks the things that were previously remembered: the package's
version, its icon, its key set, its source hash, and the flags it was built with.
A package that is stale, mislabelled or built without the effects it claims cannot
leave the tree, whether or not anyone remembers to look.

---

# Second pass — the checks that promised more than they did

Same method, new target: every sentence in the docs that says something is
enforced, checked or proven, tested against the thing that is supposed to do it.
Nine more findings. Two were the same shape as `check-pkg`: a claim about a gate
that the gate did not implement.

### 10. Unmeasured visualizers passed the visualizer gate — **defect, fixed**

`tools/check-visuals.py` said, in its own docstring and in `docs/VISUALIZERS.md`,
that a rebuilt look with no bench line is "reported as unmeasured, never as
passing". **Measured:** the code appended a `note` and returned 0, and the run
printed `0 problems`. The docstring also cited `R35`, which does not exist.

A missing bench line is now a failure, citing G3, and the file's claim matches
its behaviour.

### 11. The bench was older than the renderer it claimed to measure — **defect, fixed**

**Measured:** `src/vis_art.c` mtime 1795643292 against `files/bench/visualizers.txt`
1795642381 — the drawing code had been edited after the numbers were taken, so the
line "11 looks inside budget" was about code that no longer existed. Nothing
compared the two dates.

`check-visuals.py` now fails when `src/vis_art.c` or `src/spectrum.c` is newer
than the bench. It failed on the first run, the bench was re-run, and the fresh
numbers are within a tenth of a millisecond of the old ones — the fix cost nothing
but proved the claim.

### 12. The rule index validated citations, not reachability — **defect, fixed**

Its docstring said a "measured" rule must name something we can check. In
practice 16 rules rested on console logs that are **not in the archive** — `find`
returns nothing for any of `gpu-bloom*.log`, `piglet-gpu-test-v3.log` or
`gpu-shader-cat.log` — and the tool printed a `note` and exited 0.

Now a measured rule must either reach its evidence from this archive (a build id
whose package is still in `files/`, an MD5, an existing source file, a log on
disk) or say plainly that the evidence is not archived. Thirteen rules gained the
id of the package that produced the reading (`BREW00093`–`BREW00099`); three
(R6, R8, R10) admit the gap in their own cell. The tool counts the admissions and
prints them: **3 rules**.

### 13. Two of the six host checks were missing from the status board — **defect, fixed**

`files/STATUS.html` said "every check below runs on this machine" and
`AGENTS.md` called it "every host check with its result". **Measured:** the board
ran four of `make check`'s six (the visualizer gate and the link checker were
absent). Both are steps on the board now: 6 steps.

### 14. The link checker ran nowhere — **defect, fixed**

`tools/check-links.py` reported "22 pages, 0 problems" and was not a prerequisite
of `make check` or of the CI job, so the claim was true only when someone
remembered to type it. It is inside `make check` now.

### 15. Three rules cited files that are not in the archive — **recorded**

`R6`, `R8` cite `files/round7/README.md`, which does not exist, and `R10` cites
`PigletApplication.cpp`, a toolchain sample that was never in the repository.
Their cells now say `(not archived here)`, and the rule index lists them as
admitted gaps rather than silent passes. Restoring the round-7 file would be
better than admitting its loss; it is not in this copy to restore.

### 16. R23 still described the SFO as "11 entries" — **fixed**

The recipe writes 13 and the package has always installed. The rule now says
"every key the recipe writes", which is what the checker derives.

### 17. The GPU package claimed a gate it never had — **fixed**

"package gated by `tools/check-pkg.py`" described BREW00103, built before the
script had a caller. It now says it was checked by hand, which is what happened.

### 18. A checklist gate named a build step that does not exist — **fixed**

`docs/BUILD-CHECKLIST.md` G4 said "plates packaged as textures — asset step in
`Makefile`". There is no asset step; `assets/` is copied as-is. The row says so
and stays open instead of implying a mechanism that was never written.

### 19. A Makefile-only change left a stale source hash in the binary — **defect, fixed**

Found by the new gate itself: adding `check-links` to `make check` changed the
hashed source, but no object rebuilt, so `eboot.bin` still carried the old hash
and `check-pkg` refused the package. `main.o` (the only file that compiles the
hash in) now depends on `build/.srcid`, which is rewritten when the hash moves.

## What this pass changes

Nineteen findings across two passes, all of the same shape: a sentence that
described a guarantee, and a mechanism that did not implement it. None were found
by reading harder — every one was found by running the thing the sentence named.
The method that works is the one written at the top of this file: **a claim is
only as good as the command that fails when it stops being true.**

### 20. The log could not say whether the effects were in the build — **fixed in v138**

The trip exists to judge the plate effects, and `app.log` carried the version, the
source hash and every frame split — but nothing said whether `VIS_PLATE_FX` was
compiled in. A tester could not tell a package with the effects from one without,
and both would have looked equally valid in the log. Found by asking the owner's
question back at the build: *does this package contain everything the test needs?*

Two smaller mismatches in the same file: the sheet asked for `pres` while the log
writes `present`, and it asked for `config.ini` as a second pull when the
effective settings are already logged by `cfg_log_diffs()` at boot. So the trip
now needs exactly one file.

The boot block reads:

    boot  main entered (build v1.38-fd440873e8a6)
    build v1.38-fd440873e8a6: plate effects IN, inter atlas
    build one file is the whole record: probe, tier, step, per-second paint/flush/present, style lines. No other file is needed

**Verified by construction, not by running:** the strings are in the shipped
`eboot.bin` (`strings -a | grep "plate effects IN"` → 1), the three lines are
unconditional in `main()`, and `app.log` has exactly one writer
(`log_open()` in `src/applog.c`). The claim that the file *reads* as expected on
the console is still a console claim.
