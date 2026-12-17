#!/usr/bin/env python3
"""check-warnings.py - no warning from our own files survives the gate.

Written 2026-11-29, because seven warnings had been sitting in a tree that
`make check` called green, and two of them were real: a log line silently cut
before it reached the remote push, and a help caption cut mid-sentence. A
warning nobody reads is a check that does not exist.

What it compiles, and why both:
  `make -C rebuild host`        - the shared sources plus the app, for the desk
  `make -C rebuild shots-host`  - the renderer's own entry point

A clean host compiler is not the console compiler, so a warning here is a lower
bound, not a guarantee: the console objects are a separate build and cannot run
without the Sony modules. Stated, not implied.

Skips cleanly when SDL is not installed (a CI runner, a fresh clone without the
host dependencies): that is a missing instrument, not a passing check, and the
message says so.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGETS = (("host",), ("shots-host",))


def run(target):
    return subprocess.run(["make", "-C", "rebuild"] + list(target),
                          cwd=ROOT, capture_output=True, text=True, timeout=600)


def main():
    text = []
    for target in TARGETS:
        p = run(target)
        out = p.stdout + p.stderr
        if "SDL.h: No such file" in out or "SDL2/SDL.h: No such file" in out:
            print("check-warnings: SKIP - SDL headers absent (host build "
                  "unavailable); the warnings it would catch are not checked")
            return 0
        if p.returncode != 0:
            print("check-warnings: FAIL - the %s build failed" % target[0])
            for line in out.splitlines():
                if "error:" in line:
                    print("  " + line.strip())
            return 1
        text.extend(out.splitlines())

    ours = [l.strip() for l in text
            if "warning:" in l and "hostdeps" not in l and "openorbis" not in l]
    if ours:
        print("check-warnings: %d warning(s) from this project's own files" % len(ours))
        for l in ours:
            print("  " + l)
        print("  A warning here is a bug not yet worked out. Fix it, or record in")
        print("  the ledger why it is not one.")
        return 1
    print("check-warnings: both host builds compile with no warning from our files")
    return 0


if __name__ == "__main__":
    sys.exit(main())
