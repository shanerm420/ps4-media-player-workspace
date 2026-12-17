#!/usr/bin/env python3
"""buildstamp.py - print the -D flags that identify a build.

Two different jobs used to be confused here.

**A stable clock.** `eboot.bin` embeds `__DATE__` and `__TIME__`, so two builds
of identical source used to differ for no reason at all. The compiler now
receives a fixed stamp instead, so a rebuild of unchanged source is a fair
comparison.

    make                      -> the constant below
    SOURCE_DATE_EPOCH=0 make  -> 1970-01-01 00:00:00

**An identity.** The clock is not an identity, and this script used to claim the
package was reproducible: it is not. Measured 2026-11-25 - the same source, the
same `eboot.bin`, two packages, different MD5s - because `create-gp4` writes
`volume_ts` from the clock and PkgTool writes `PUBTOOLINFO c_date` from the
clock. So an MD5 names a build, never a source state.

What actually ties a package to its source is a hash of the source, compiled
into the binary as `BUILD_SRC` and printed in the boot line. `tools/check-pkg.py`
extracts it from the shipped `eboot.bin` and refuses a package whose hash does
not match the tree it is being shipped from.

Read-only, no state. Consumed by the Makefile as CFLAGS.
"""

import hashlib
import os
import re
import sys
import time

# Directories whose contents define "the source". Anything not listed here can
# change without changing the identity of the binary.
ROOTS = ("src", "third_party")
EXTRA = ("Makefile",)

# A second tool in this tree (gputest/) keeps its source outside src/, so the
# roots can be pointed at it without changing what the player hashes. Unset
# means the values above, exactly as before.
_env_roots = os.environ.get("STAMP_ROOTS")
if _env_roots:
    ROOTS = tuple(p for p in _env_roots.split(",") if p)
_env_extra = os.environ.get("STAMP_EXTRA")
if _env_extra is not None:
    EXTRA = tuple(p for p in _env_extra.split(",") if p)
SUFFIX = (".c", ".h")


def _build_half(path):
    """Only the build half of the Makefile is a compiled input.

    Measured 2026-11-27: adding one line to the `check:` recipe changed the
    source hash and made `check-pkg` call a good package stale. The check
    targets live after the build rules, so they are cut off here - a gate that
    cries wolf on tooling edits teaches everyone to ignore the gate.
    """
    with open(path, encoding="utf-8", errors="replace") as f:
        txt = f.read()
    # Variables decide the binary; a rule's recipe does not. Cut at the first
    # rule, so wiring a new linter into `check:` cannot call a good build stale.
    m = re.search(r"^[A-Za-z_.%/][^=\n]*:(?!=)", txt, re.M)
    return (txt[:m.start()] if m else txt).encode("utf-8")


def _note_roots():
    """Warn when a hand-run would print a hash the package build never used.

    The console build sets STAMP_ROOTS=.,../src,../third_party. A reader running
    this file directly gets the default roots and a different 12 hex digits,
    which looks exactly like "the package is stale". It is not; it is a
    different question. Found 2026-11-29 while auditing v174.
    """
    if not os.environ.get("STAMP_ROOTS"):
        sys.stderr.write("note: default roots (%s) - the package build hashes "
                         "rebuild/. as well; set STAMP_ROOTS to match it\n"
                         % ",".join(ROOTS))


def source_id(proj, roots=None, extra=None):
    """First 12 hex digits of a sha256 over the source tree, names included.

    `roots` and `extra` exist so a reader can ask the question the *build* asked.
    The console build runs in `rebuild/` with `STAMP_ROOTS=.,../src,../third_party`,
    so its relative paths are `../src/app.c` and `Makefile` means `rebuild/Makefile`.
    Hashing the repository root instead walks a different set of files and prints
    a hash no package ever carried - found 2026-12-02, when `tools/check-pkg.py .`
    failed two lines on a package its own build gate passed 27/27.
    """
    roots = ROOTS if roots is None else roots
    extra = EXTRA if extra is None else extra
    h = hashlib.sha256()
    files = []
    for root in roots:
        for base, dirs, names in os.walk(os.path.join(proj, root)):
            dirs.sort()
            for n in sorted(names):
                if n.endswith(SUFFIX):
                    files.append(os.path.join(base, n))
    for n in extra:
        p = os.path.join(proj, n)
        if os.path.isfile(p):
            files.append(p)
    for p in sorted(files):
        rel = os.path.relpath(p, proj).replace(os.sep, "/")
        h.update(rel.encode("utf-8") + b"\x00")
        if rel == "Makefile":
            h.update(_build_half(p))
            h.update(b"\x00")
            continue
        with open(p, "rb") as f:
            h.update(f.read())
        h.update(b"\x00")
    return h.hexdigest()[:12]


def main(argv):
    # With STAMP_ROOTS set, the tree being stamped is the current directory, not
    # the directory this script lives in: gputest/ keeps its source outside src/.
    # check-pkg.py stamps the directory it is given, so the two must agree.
    if os.environ.get("STAMP_ROOTS"):
        proj = os.getcwd()
    else:
        proj = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    version = argv[1] if len(argv) > 1 else "0.00"

    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if epoch and epoch.isdigit():
        d = time.strftime("%Y-%m-%d", time.gmtime(int(epoch)))
        t = time.strftime("%H:%M:%S", time.gmtime(int(epoch)))
    else:
        d, t = "2026-11-24", "00:00:00"

    # Single quotes outside, double quotes inside: make hands this line to the
    # shell, which strips the outer single quotes and leaves the compiler a
    # string literal. Printing plain "double quotes" here loses them to the
    # shell, so BUILD_TIME becomes the token sequence 00 : 00 : 00 (a compile
    # error) and BUILD_DATE silently becomes the integer 2026-11-24.
    print("-DBUILD_DATE='\"%s\"' -DBUILD_TIME='\"%s\"' "
          "-DBUILD_VER='\"%s\"' -DBUILD_SRC='\"%s\"'"
          % (d, t, version, source_id(proj)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

_note_roots()
