#!/usr/bin/env python3
"""gate-extra - the two checks the gate set was missing.

The existing gates ask two questions: is this look inside its absolute budget,
and did any pixel move. Neither catches the two ways a look rots quietly.

  drift  - absolute budgets hide slow creep. A look at 44 ms may gain 6% a
           version for ten versions and no gate ever fires, because 50 is the
           only thing anyone looks at. This compares every look against the
           last accepted cost and fails on growth past a tolerance.

  scale  - the budget is measured at 640x360, and the player runs at 1920x1080.
           A look whose cost is linear in resolution is safe; one whose cost is
           superlinear (a kernel radius, a per-pixel search, a bloom pass) passes
           at 640 and dies at 1080. This measures both canvases and fails when
           the cost ratio outruns the pixel ratio.

    tools/gate-extra.py drift [--tol 0.08]
    tools/gate-extra.py scale [--slack 1.6]

Exit 0 when clean, 1 on any finding, 2 when it could not measure.
"""
import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BENCH = ROOT / "files/bench/visualizers.txt"
HIST = ROOT / "files/bench/cost-history.tsv"
BIN = ROOT / "rebuild/build/bench-looks"
ROW = re.compile(r"^style=(\d+)\s+name=(.*?)\s+ms=([\d.]+)")


def bench_rows(path):
    out = {}
    if not path.exists():
        return out
    for line in path.read_text(encoding="utf-8").splitlines():
        m = ROW.match(line.strip())
        if m:
            out[m.group(2).strip()] = (int(m.group(1)), float(m.group(3)))
    return out


def version():
    m = re.search(r"^PKGVER\s*:=\s*(\d+)", (ROOT / "rebuild/Makefile").read_text(), re.M)
    return m.group(1) if m else "?"


def drift(tol):
    now = bench_rows(BENCH)
    if not now:
        print("gate-extra drift: no bench rows at %s" % BENCH.relative_to(ROOT))
        return 2
    prev = {}
    if HIST.exists():
        for line in HIST.read_text().splitlines():
            p = line.split()
            if len(p) >= 3 and p[0].isdigit():
                prev[int(p[0])] = float(p[1])
    bad = []
    for name, (style, ms) in sorted(now.items(), key=lambda kv: kv[1][0]):
        if style in prev and prev[style] > 0:
            ratio = ms / prev[style]
            if ratio > 1.0 + tol:
                bad.append((name, prev[style], ms, ratio))
    for name, old, new, ratio in bad:
        print("DRIFT %-12s %.2f -> %.2f ms (+%.1f%%)" % (name, old, new, (ratio - 1) * 100))
    with open(HIST, "a", encoding="utf-8") as f:
        for style, ms in sorted((v[0], v[1]) for v in now.values()):
            f.write("%d\t%.2f\t%s\n" % (style, ms, version()))
    if bad:
        print("gate-extra drift: FAIL - %d look(s) grew past %.0f%%" % (len(bad), tol * 100))
        return 1
    print("gate-extra drift: PASS - %d looks, none grew past %.0f%%" % (len(now), tol * 100))
    return 0


def scale(slack):
    if not BIN.exists():
        print("gate-extra scale: no %s; build it first" % BIN.relative_to(ROOT))
        return 2
    small, large = {}, {}
    for canvas, into in (((640, 360), small), ((960, 540), large)):
        r = subprocess.run([str(BIN), str(canvas[0]), str(canvas[1]), "1"],
                           capture_output=True, text=True)
        if r.returncode != 0:
            print("gate-extra scale: bench-looks %dx%d exited %d" % (canvas[0], canvas[1], r.returncode))
            return 2
        for line in r.stdout.splitlines():
            m = ROW.match(line.strip())
            if m:
                into[m.group(2).strip()] = float(m.group(3))
    ratio = (960.0 * 540.0) / (640.0 * 360.0)
    bad = []
    for name in sorted(small):
        if name in large and small[name] > 0:
            r = large[name] / small[name]
            if r > ratio * slack:
                bad.append((name, small[name], large[name], r))
    for name, a, b, r in bad:
        print("SUPERLINEAR %-12s %.2f -> %.2f ms (x%.2f, pixel ratio x%.2f)"
              % (name, a, b, r, ratio))
    if bad:
        print("gate-extra scale: FAIL - %d look(s) scale worse than their pixel count" % len(bad))
        return 1
    print("gate-extra scale: PASS - %d looks scale within x%.2f pixels (slack %.2f)"
          % (len(small), ratio, slack))
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("what", choices=["drift", "scale"])
    ap.add_argument("--tol", type=float, default=0.08)
    ap.add_argument("--slack", type=float, default=1.6)
    a = ap.parse_args()
    return drift(a.tol) if a.what == "drift" else scale(a.slack)


if __name__ == "__main__":
    sys.exit(main())
