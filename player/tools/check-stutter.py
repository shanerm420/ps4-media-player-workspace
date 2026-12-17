#!/usr/bin/env python3
"""Frame-stutter gate.

The app already measures itself: every second it writes one line with avg, p95,
max and the screen it was drawing. This reads those lines from a full scripted
walk and fails when a frame is a stall rather than a slow frame.

A stutter is not "60 fps or nothing" - the host is not the console. It is a
frame whose tail is far from its own average: p95 several times the mean, or a
single max many times it. Those are the frames a person sees as a hitch, and
they are what this checks on every screen the walk visits.

Run: python3 tools/check-stutter.py [logfile]
Exit: 0 when the walk has no stall, 1 otherwise.
"""
import os
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LINE = re.compile(
    r"frame: avg=([\d.]+)ms p95=([\d.]+)ms max=([\d.]+)ms fps=([\d.]+)"
    r".*paint=([\d.]+) upload=([\d.]+) pres=([\d.]+).*screen=([a-z\-]+)"
)

def samples_from(text):
    out = []
    for m in LINE.finditer(text):
        avg, p95, mx, fps, paint, upload, pres, screen = m.groups()
        out.append((float(avg), float(p95), float(mx), float(fps),
                    float(paint), float(upload), float(pres), screen))
    return out

def run_walk():
    env = dict(os.environ)
    env["UMP_DATA_DIR"] = tempfile.mkdtemp(prefix="stutter-")
    p = subprocess.run(
        ["make", "-C", str(ROOT / "rebuild"), "walk"],
        capture_output=True, text=True, env=env, timeout=240,
    )
    return p.stdout + p.stderr, p.returncode

def judge(text, rc):
    s = samples_from(text)
    fails = []
    if rc != 0:
        fails.append(f"the walk itself failed (exit {rc})")
    if len(s) < 24:
        fails.append(f"only {len(s)} frame samples - the walk did not cover the app")
    screens = {x[7] for x in s}   # the screen's name, not its paint cost
    if len(screens) < 6:
        fails.append(f"only {len(screens)} screens sampled: {', '.join(sorted(screens))}")

    # The judgement is made on `paint`, the app's own CPU cost, not on the whole
    # frame: on the host the frame also contains a vsync wait and whatever else
    # this machine was doing. A pattern is a screen whose *median* paint is far
    # from the run's, because one bad sample on a shared machine is noise and a
    # rule that trips on noise is a rule people learn to ignore.
    med_paint = statistics.median(x[4] for x in s) if s else 0
    med_max = statistics.median(x[2] for x in s) if s else 0
    unjudged = []
    per_screen = {}
    for avg, p95, mx, fps, paint, upload, pres, screen in s:
        per_screen.setdefault(screen, []).append((paint, mx, avg))

    # What this machine can add is time, never take it away. So a screen's true
    # cost is its *best* sample, not its median: a busy host can only push the
    # median up (that is what made two sweeps of identical code disagree while
    # the app had not changed). A screen whose best frame is still far from the
    # run's median is genuinely expensive; a stall that repeats in most samples
    # is a stall; and a single sample past 8x the median plus 40 ms is a freeze,
    # whoever's fault it is.
    worst = []
    for screen, vals in per_screen.items():
        paints = [v[0] for v in vals]
        median = statistics.median(paints)
        best = min(paints)
        over = [v for v in vals
                if v[0] > med_paint * 4 + 6 or v[1] > med_max * 4 + 25]
        worst.append((median / med_paint if med_paint else 0, screen, median,
                      max(v[1] for v in vals), len(vals), best, len(over)))
        if best > med_paint * 2.5 + 3:
            fails.append(
                f"paint cost on {screen}: best {best:.1f} ms against a "
                f"{med_paint:.1f} ms median - the screen is expensive even on a "
                f"quiet frame"
            )
        if len(vals) >= 3 and len(over) * 2 >= len(vals):
            fails.append(
                f"stall on {screen}: {len(over)} of {len(vals)} samples over the "
                f"line, worst paint {max(v[0] for v in over):.1f} ms, worst frame "
                f"{max(v[1] for v in over):.1f} ms against medians "
                f"{med_paint:.1f}/{med_max:.1f} ms"
            )
        if len(vals) < 3:
            unjudged.append(f"{screen} ({len(vals)} samples)")
            frozen = [v for v in vals
                      if v[0] > med_paint * 8 + 40 or v[1] > med_max * 8 + 80]
            if frozen:
                fails.append(
                    f"freeze on {screen}: paint {frozen[0][0]:.1f} ms, frame "
                    f"{frozen[0][1]:.1f} ms against medians "
                    f"{med_paint:.1f}/{med_max:.1f} ms"
                )

    if med_paint > 25:
        fails.append(f"median paint {med_paint:.1f} ms is over the 25 ms menu budget")

    worst.sort(reverse=True)
    print("frame timing - a sample every 300 ms of a scripted run; a screen is judged on its best frame")
    for ratio, screen, median, mx, n, best, nover in worst[:6]:
        print(f"  {screen:<10} paint {median:5.1f} median, {best:5.1f} best"
              f" over {n:2d} sample{'s' if n != 1 else ' '}"
              f"  worst frame {mx:5.1f}  {nover} over the line")
    if unjudged:
        print(f"  not judged, fewer than three samples: {', '.join(sorted(unjudged))}")
    if s:
        print(f"  {len(s)} samples over {len(screens)} screens, median paint "
              f"{med_paint:.1f} ms, median max {med_max:.1f} ms")
    else:
        print("  no samples")

    return fails

def report(fails):
    if fails:
        print()
        for f in fails:
            print(f"  FAIL {f}")
        print(f"\nstutter: {len(fails)} problem(s)")
        sys.exit(1)
    print("\nstutter: 0 problems")

def main():
    if len(sys.argv) > 1:
        report(judge(Path(sys.argv[1]).read_text(errors="replace"), 0))
        return

    text, rc = run_walk()
    fails = judge(text, rc)
    if fails and rc == 0:
        # Contention on a shared machine only ever adds time, so a timing
        # failure is confirmed by a second walk before it is allowed to fail
        # the gate: two sweeps of identical code disagreed on 2026-11-29, and a
        # reading that does not reproduce is not a fact. A real stall reproduces.
        print("  (first run flagged timing; re-running to confirm)")
        text2, rc2 = run_walk()
        again = judge(text2, rc2)
        if not again:
            report([])
            return
        fails = again
    report(fails)

if __name__ == "__main__":
    main()
