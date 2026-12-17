#!/usr/bin/env python3
"""look-loop - one look, one verdict, no prose.

This is the harness for the remaining visualizer work: the loop is in the
repository rather than in a conversation, so a session reset cannot lose it and
no step can be reported as done without the command that says so.

    tools/look-loop.py "RAVE DJ" --budget 50            # measure, then verify
    tools/look-loop.py "RAVE DJ" --budget 50 --no-bench # judge the stored bench
    tools/look-loop.py --list                            # every look and its line

Exit status: 0 only when the look is inside its budget AND the guard run reports
zero differing pixels. Anything else is 1, including "could not measure".
"""
import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BENCH = ROOT / "files/bench/visualizers.txt"

ROW = re.compile(r"^style=(\d+)\s+name=(.*?)\s+ms=([\d.]+)\s+fps=([\d.]+)\s+spread=(\S+)\s*$")


def rows():
    out = []
    for line in BENCH.read_text(encoding="utf-8").splitlines():
        m = ROW.match(line.strip())
        if m:
            out.append((int(m.group(1)), m.group(2).strip(), float(m.group(3)),
                        float(m.group(4)), m.group(5)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("look", nargs="?")
    ap.add_argument("--budget", type=float, default=50.0)
    ap.add_argument("--no-bench", action="store_true")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()

    if a.list:
        for style, name, ms, fps, _ in rows():
            print("%-12s %6.2f ms  %5.1f fps" % (name, ms, fps))
        return 0

    if not a.look:
        print("look-loop: name a look, or use --list")
        return 1

    if not a.no_bench:
        r = subprocess.run(["make", "bench-vis"], cwd=ROOT,
                           capture_output=True, text=True)
        if r.returncode != 0:
            print("look-loop: FAIL - bench-vis exited %d" % r.returncode)
            print((r.stderr or r.stdout).strip()[-600:])
            return 1

    hit = [t for t in rows() if t[1] == a.look]
    if not hit:
        print("look-loop: FAIL - %r is not in %s; nothing was measured"
              % (a.look, BENCH.relative_to(ROOT)))
        return 1
    style, name, ms, fps, spread = hit[0]

    print("%s  style=%d  %.2f ms  %.1f fps  line %.0f ms  runs %s"
          % (name, style, ms, fps, a.budget, spread))

    g = subprocess.run(["tools/prove-guards.sh", "960", "540"], cwd=ROOT,
                       capture_output=True, text=True)
    tail = (g.stdout or "").strip().splitlines()[-1:] or ["(no guard output)"]
    guard_zero = g.returncode == 0 and "0 differ" in tail[-1]
    print("guards: %s" % tail[-1])

    over = ms > a.budget
    if over or not guard_zero:
        why = []
        if over:
            why.append("over line by %.1f ms (%.2fx)" % (ms - a.budget, ms / a.budget))
        if not guard_zero:
            why.append("guards did not report zero differing pixels")
        print("VERDICT: FAIL - " + "; ".join(why))
        return 1
    print("VERDICT: PASS - inside %.0f ms with pixels unchanged" % a.budget)
    return 0


if __name__ == "__main__":
    sys.exit(main())
