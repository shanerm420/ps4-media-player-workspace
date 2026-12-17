#!/usr/bin/env python3
"""bench-visuals.py - measure every rebuilt look in the renderer that ships.

Writes files/bench/visualizers.txt, one line per look, keyed by the register's
style number:

    style=3 name=PULSE     ms=11.3 fps=88.4 spread=11.3/11.4/11.7

Why the harness changed (2026-12-02): this file used to be produced by
`preview/build/preview`, which links `src/vis_art.c` - the *legacy* renderer. The
shipping looks live in `rebuild/look.c` and are drawn at a third of the output
canvas, so the old numbers were about code that is not in the package, measured
at a size the package does not use. `tools/bench-looks.c` links `rebuild/look.c`
and nothing else; it is the number a person's console work is made of.

Canvas: 640x360, which is the look buffer for a 1080p output (app.c draws
`look_render(s_look, out_w / 3, out_h / 3, ...)`). Host numbers rank approaches;
console numbers decide (R6/R24).
"""
import csv
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "tools", "bench-looks.c")
BIN = os.path.join(ROOT, "rebuild", "build", "bench-looks")
REGISTER = os.path.join(ROOT, "docs", "visualizers.csv")
OUT = os.path.join(ROOT, "files", "bench", "visualizers.txt")
CANVAS = ("640", "360")
RUNS = "3"


def build():
    deps = (SRC, os.path.join(ROOT, "rebuild", "look.c"),
            os.path.join(ROOT, "rebuild", "draw.c"),
            os.path.join(ROOT, "rebuild", "theme.c"))
    if os.path.exists(BIN) and os.path.getmtime(BIN) >= max(
            os.path.getmtime(d) for d in deps):
        return True
    cmd = ["cc", "-O2", "-std=c11", "-D_POSIX_C_SOURCE=200809L",
           "-I" + os.path.join(ROOT, "rebuild"),
           "-I" + os.path.join(ROOT, "src"),
           SRC,
           os.path.join(ROOT, "rebuild", "look.c"),
           os.path.join(ROOT, "rebuild", "draw.c"),
           os.path.join(ROOT, "rebuild", "theme.c"),
           "-lm", "-o", BIN]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("bench-visuals: FAIL - bench-looks did not build")
        print(r.stderr.strip()[:800])
        return False
    return True


def main():
    if not build():
        return 1
    with open(REGISTER, newline="") as f:
        rows = list(csv.DictReader(f))
    by_name = {(r["name"] or "").strip(): r for r in rows}

    # The same code measured 92.5 ms and then 76.0 ms at this canvas on
    # consecutive invocations: machine load moves a look's cost by a fifth,
    # which is wider than the budget it is judged against. Five passes, and a
    # look is judged on its fastest, the same convention aaa-bar uses.
    out = []
    for _ in range(5):
        r = subprocess.run([BIN, CANVAS[0], CANVAS[1], RUNS],
                           capture_output=True, text=True)
        if r.returncode != 0:
            print("bench-visuals: FAIL - bench-looks exited %d" % r.returncode)
            print(r.stderr.strip()[:800])
            return 1
        out.extend(r.stdout.splitlines())

    best = {}
    for line in out:
        if not line.startswith("style="):
            continue
        key = line.split()[0]
        try:
            ms = float(dict(re.findall(r"(\w+)=(.*?)(?=\s+\w+=|$)", line))["ms"])
        except Exception:
            continue
        if key not in best or ms < best[key][0]:
            best[key] = (ms, line)
    merged = "\n".join(v[1] for k, v in sorted(best.items()))

    lines, failures, seen = [], [], set()
    for line in merged.splitlines():
        if not line.startswith("style="):
            continue
        # a look name can contain a space ("DANCE 2", "RAVE DJ"), so the line
        # cannot be split on whitespace: take everything up to the next key
        parts = dict(re.findall(r"(\w+)=(.*?)(?=\s+\w+=|$)", line))
        name = parts.get("name", "").strip()
        row = by_name.get(name)
        if row is None:
            # bench-looks prints the name it has; the register is the truth
            cand = [r for n, r in by_name.items()
                    if n.startswith(name) or name.startswith(n)]
            row = cand[0] if len(cand) == 1 else None
        if row is None:
            failures.append("%s: measured but not in the register" % name)
            continue
        style = int(row["style"])
        seen.add(style)
        ms = float(parts["ms"])
        fps = 1000.0 / ms if ms > 0 else 0.0
        spread = parts.get("spread", "%.1f" % ms)
        lines.append("style=%d name=%-9s ms=%.2f fps=%.1f spread=%s"
                     % (style, name, ms, fps, spread))
        print("%-9s %6.2f ms  %5.1f fps   runs %s"
              % (name, ms, fps, spread.replace("/", " ")))

    for row in rows:
        if (row.get("status") or "").strip() != "rebuilt":
            continue
        if int(row["style"]) not in seen:
            failures.append("%s: the shipping renderer did not produce a frame"
                            % row["name"])

    lines.sort(key=lambda s: int(s.split()[0].split("=")[1]))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w") as f:
        f.write("# host bench, shipping renderer rebuild/look.c, canvas=%sx%s "
                "(the look buffer for 1080p), %s runs, fastest\n"
                % (CANVAS[0], CANVAS[1], RUNS))
        f.write("# host numbers rank approaches; console numbers decide (R6/R24)\n")
        f.write("\n".join(lines) + "\n")

    for msg in failures:
        print("FAIL  " + msg)
    print("bench-visuals: %d looks measured -> files/bench/visualizers.txt"
          % len(lines))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
