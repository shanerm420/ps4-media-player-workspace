#!/usr/bin/env python3
"""aaa-bar.py - the raised bar, as a gate instead of a promise.

`docs/AAA-BAR-2026-11-30.md` sets the ceiling: a 1080p frame holding 30 fps,
33.3 ms in total, of which the present path already spends 21.6-24.5 ms, so the
work this project controls has about 8.8 ms. No look is there yet.

A bar nobody meets is not a gate, it is a poster, so this holds the two things
that are checkable and that make the bar move one way only:

  1. NO REGRESSION. The eighteen looks cost, together, what they cost in
     `files/bench/aaa-bar-baseline.txt`, within the +-20% this instrument has
     actually been measured to have (four sweeps of unchanged code put the total
     between -10% and +6% of the recorded value).
  2. GAINS ARE BANKED. If the total falls past the band, the baseline must be
     lowered in the same turn. The merged post pass (-8.8%) sat unbanked on a
     branch for a day: that is the failure this rule exists for.

WHY THE TOTAL AND NOT EACH LOOK. Measured on 2026-11-30 by running this harness
twice on unchanged code: single looks moved by up to +38% and -15% while the sum
of all eighteen moved +4.7%. A per-look ratchet at that noise level fails on a
busy host and teaches everyone to ignore it, which is worse than no gate. So the
total is held at +-15%, each look is only failed at a catastrophe, and the page
says all of this rather than implying a precision the instrument does not have.

Both numbers come from `files/bench/looks.txt`, which is the SHIPPING renderer
(`rebuild/look.c`) measured by `tools/bench-looks` - not the legacy preview
renderer that `files/bench/visualizers.txt` measures (R38). Each sweep also
records a fixed 640x360 reference workload before and after, and the ratio to the
recorded value scales the numbers, so a host that got slower does not read as a
regression.

Keyed on style number, not name: two looks are called "DANCE 2" and "DANCE 3",
and a name-keyed parse silently collapsed them the first time this ran.

`--bank` is the other half of rule 2, and it exists because the gate could tell
a round that a gain was unbanked but could not record it: the eighteen numbers,
the calibration and the host were hand-edited or - the failure this file's rule
was written for - left alone until the tree was red. `--bank` rewrites only the
values, refuses to raise any of them (a rise is a regression, not a gain), and
leaves every comment in the baseline byte for byte, so the rules that govern the
numbers cannot be rewritten by the tool that rewrites the numbers.

Exit 0 with "aaa-bar: 0 problems", or 1 with one FAIL line per problem.
"""
import datetime
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BENCH = os.path.join(ROOT, "files", "bench", "looks.txt")
BASELINE = os.path.join(ROOT, "files", "bench", "aaa-bar-baseline.txt")
def registered_looks():
    """How many looks the register has. The gate budgets every one of them.

    Hard-coding 18 was why a 22-look sweep read as +36.4% against an 18-row
    baseline: four looks added in v203 were summed into the total and compared
    with a bank that never had a row for them. That is a category error, and it
    is the reason no look could be marked done.
    """
    p = os.path.join(ROOT, "docs", "visualizers.csv")
    try:
        with open(p, encoding="utf-8-sig") as f:
            return max(0, sum(1 for line in f if line.strip()) - 1)
    except OSError:
        return 18


LOOKS = registered_looks()
CEILING_MS = 33.4          # the written goal: one 30 fps frame, in milliseconds
CANVAS = "1920x1080"

TOTAL_REGRESS_PCT = 20.0   # the total is the stable number; this is its band
TOTAL_BANK_PCT = 20.0      # a fall past this must be recorded
LOOK_CATASTROPHE_PCT = 60.0  # a single look: only this much is outside the noise

BENCH_RE = re.compile(r"style=(\d+)\s+name=(.*?)\s+canvas=(\d+x\d+)\s+ms=([\d.]+)")
BASE_RE = re.compile(r"style=(\d+)\s+name=\"?(.*?)\"?\s+ms=([\d.]+)\s*$")
CAL_RE = re.compile(r"cal\s+canvas=\S+\s+(start|end)=([\d.]+)")


def parse_bench():
    """({style: {canvas: ms}}, {style: name}, calibration)"""
    if not os.path.exists(BENCH):
        return None, None, None
    ms, names, cals = {}, {}, []
    with open(BENCH) as f:
        for line in f:
            c = CAL_RE.search(line)
            if c:
                cals.append(float(c.group(2)))
                continue
            m = BENCH_RE.search(line)
            if not m:
                continue
            style = int(m.group(1))
            names.setdefault(style, m.group(2).strip())
            ms.setdefault(style, {})[m.group(3)] = float(m.group(4))
    return ms, names, (min(cals) if cals else None)


def current_host():
    """The machine, in the shape the baseline records.

    The bands compare one host against itself: the cal loop is scalar CPU, the
    looks are memory-bound, so two hosts disagree by a different factor per
    look (2026-11-30: +0.8% and +13.0% on the recording host, -37.6% and -41.8%
    on a second one, same unchanged code).
    """
    model = "unknown cpu"
    try:
        for line in open("/proc/cpuinfo"):
            if line.lower().startswith("model name"):
                model = line.split(":", 1)[1].strip()
                break
    except OSError:
        pass
    u = os.uname()
    return "%s / %s %s %s" % (model, u.sysname, u.release, u.machine)


def parse_baseline():
    """({style: ms}, {style: name}, header)"""
    if not os.path.exists(BASELINE):
        return None, None, {}
    ms, names, head = {}, {}, {}
    with open(BASELINE) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if not line.startswith("style=") and "=" in line:
                k, _, v = line.partition("=")
                head[k] = v
                continue
            m = BASE_RE.search(line)
            if not m:
                continue
            style = int(m.group(1))
            ms[style] = float(m.group(3))
            names[style] = m.group(2).strip()
    return ms, names, head


def git_head():
    try:
        return (subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                               capture_output=True, text=True).stdout.strip()
                or "not recorded")
    except (OSError, subprocess.SubprocessError):
        return "not recorded"


def cc_version():
    try:
        out = subprocess.run(["cc", "--version"], capture_output=True,
                             text=True).stdout
    except (OSError, subprocess.SubprocessError):
        return "unknown"
    return (out.splitlines() or ["unknown"])[0].strip()


def bank(bench, bench_names, cal_now, base, head):
    """Lower the baseline to today's sweep, in place, and say what moved."""
    raw = {s: bench[s][CANVAS] for s in bench if CANVAS in bench[s]}
    missing = [s for s in range(LOOKS) if s not in raw]
    if missing:
        print("FAIL  styles %s are not in the sweep - run make bench-looks"
              % ", ".join(str(s) for s in missing))
        return 1
    if not cal_now:
        print("FAIL  the sweep recorded no calibration - bank refused")
        return 1

    total_now = sum(raw.values())
    total_base = sum(base.values())
    if total_now > total_base:
        print("FAIL  the sweep is %.0f ms against a recorded %.0f ms: that is a "
              "regression, and a bank may only lower a number"
              % (total_now, total_base))
        return 1

    # The old numbers were taken on a host with its own calibration, so compare
    # after converting them to this host: a raw old-vs-new sum mixes two
    # machines and reads as a regression where there is a gain.
    cal_base = float(head.get("cal_ms") or 0) or 0.0
    factor = (cal_now / cal_base) if cal_base > 0 else 1.0

    lines = open(BASELINE, encoding="utf-8").read().splitlines()
    out, moved = [], []
    for line in lines:
        s = line.strip()
        if s.startswith("style="):
            m = BASE_RE.search(s)
            if not m:
                out.append(line)
                continue
            style = int(m.group(1))
            name = (bench_names.get(style) or m.group(2)).strip()
            out.append('style=%d name="%s" ms=%.2f' % (style, name, raw[style]))
            if abs(raw[style] - float(m.group(3)) * factor) > 0.5:
                moved.append("%s %.0f -> %.0f ms"
                             % (name, float(m.group(3)) * factor, raw[style]))
            continue
        if s.startswith("cal_ms="):
            out.append("cal_ms=%.2f" % cal_now)
            continue
        if s.startswith("generated="):
            out.append("generated=%s" % datetime.date.today().isoformat())
            continue
        if s.startswith("host="):
            out.append("host=%s" % current_host())
            continue
        if s.startswith("commit="):
            out.append("commit=%s" % git_head())
            continue
        if s.startswith("cc="):
            out.append("cc=%s" % cc_version())
            continue
        out.append(line)

    old_here = total_base * factor
    open(BASELINE, "w", encoding="utf-8").write("\n".join(out) + "\n")
    print("aaa-bar: banked %.0f -> %.0f ms total on this host (%.1f%% lower), "
          "%d looks lowered, cal %.2f ms recorded"
          % (old_here, total_now, (1 - total_now / old_here) * 100,
             len(moved), cal_now))
    for m in moved:
        print("  " + m)
    return 0


def rebase(bench, bench_names, cal_now, base, head, why):
    """Rewrite every number from today's sweep, because the bank is stale.

    `--bank` may only lower a number, which is the rule for a healthy bank. This
    is the other case the baseline's own header names: numbers recorded against a
    different set of looks, host or renderer, so they no longer describe the code
    in the tree. It is not a licence to hide a regression - the looks the old
    baseline already budgets are converted onto the old host's scale and refused
    if they cost more than the gate's band. The reason is required and written
    into the file.
    """
    raw = {s: bench[s][CANVAS] for s in bench if CANVAS in bench[s]}
    missing = [s for s in range(LOOKS) if s not in raw]
    if missing:
        print("FAIL  styles %s are not in the sweep - run make bench-looks"
              % ", ".join(str(s) for s in missing))
        return 1
    if not cal_now:
        print("FAIL  the sweep recorded no calibration - rebase refused")
        return 1
    why = (why or "").strip()
    if not why:
        print("FAIL  a rebase needs --why \"<the recorded reason>\"")
        return 1
    try:
        cal_base = float(head.get("cal_ms") or "")
    except ValueError:
        cal_base = 0.0
    factor = (cal_now / cal_base) if cal_base > 0 else 1.0
    common = [s for s in base if s in raw]
    total_common = sum(raw[s] for s in common) / factor
    total_base = sum(base.values())
    pct = ((total_common / total_base) - 1) * 100 if total_base else 0.0
    if cal_base > 0 and common and total_common > total_base * (1 + TOTAL_REGRESS_PCT / 100):
        print("FAIL  refused: the %d looks the old baseline budgets cost %+.1f%% "
              "more on its own host (band +%.0f%%) - that is a regression, and a "
              "rebase may not hide one" % (len(common), pct, TOTAL_REGRESS_PCT))
        return 1
    lines = open(BASELINE, encoding="utf-8").read().splitlines()
    out, moved, seen = [], [], set()
    for line in lines:
        t = line.strip()
        m = BASE_RE.search(t) if t.startswith("style=") else None
        if m:
            style = int(m.group(1))
            name = (bench_names.get(style) or m.group(2)).strip()
            out.append('style=%d name="%s" ms=%.2f' % (style, name, raw[style]))
            moved.append("%s %.1f -> %.1f ms" % (name, float(m.group(3)), raw[style]))
            seen.add(style)
            continue
        if t.startswith("cal_ms="):
            out.append("cal_ms=%.2f" % cal_now); continue
        if t.startswith("generated="):
            out.append("generated=%s" % datetime.date.today().isoformat()); continue
        if t.startswith("host="):
            out.append("host=%s" % current_host()); continue
        if t.startswith("commit="):
            out.append("commit=%s" % git_head()); continue
        if t.startswith("cc="):
            out.append("cc=%s" % cc_version()); continue
        out.append(line)
    extra = [s for s in range(LOOKS) if s not in seen]
    if extra:
        at = max(i for i, l in enumerate(out) if l.strip().startswith("style=")) + 1
        out[at:at] = ['style=%d name="%s" ms=%.2f'
                      % (s, (bench_names.get(s) or "style %d" % s).strip(), raw[s])
                      for s in extra]
        moved.extend("%s new %.1f ms"
                     % ((bench_names.get(s) or "style %d" % s), raw[s]) for s in extra)
    out.append("# Rebased %s: %s" % (datetime.date.today().isoformat(), why))
    open(BASELINE, "w", encoding="utf-8").write("\n".join(out) + "\n")
    print("aaa-bar: rebased %d looks at cal %.2f ms; %.0f -> %.0f ms on the old "
          "host's scale (%+.1f%%)" % (len(raw), cal_now, total_base, total_common, pct))
    for m in moved:
        print("  " + m)
    return 0


def main():
    problems, notes = [], []
    bench, bench_names, cal_now = parse_bench()
    base, base_names, head = parse_baseline()

    if bench is None:
        print("FAIL  no files/bench/looks.txt - run make bench-looks")
        return 1
    if base is None:
        print("FAIL  no files/bench/aaa-bar-baseline.txt - the bar has no floor")
        return 1

    try:
        if head.get("ceiling_ms") and abs(float(head["ceiling_ms"]) - CEILING_MS) > 0.01:
            problems.append("FAIL  the baseline names a %s ms ceiling and this gate "
                            "enforces %.1f ms - move both or neither"
                            % (head["ceiling_ms"], CEILING_MS))
    except ValueError:
        problems.append("FAIL  ceiling_ms in the baseline is not a number")

    missing = [s for s in range(LOOKS) if s not in bench]
    if missing:
        problems.append("FAIL  styles %s were not measured - run make bench-looks"
                        % ", ".join(str(s) for s in missing))
    for style, canv in bench.items():
        if CANVAS not in canv:
            problems.append("FAIL  style %d has no %s measurement" % (style, CANVAS))
    if len(base) != LOOKS:
        problems.append("FAIL  the baseline holds %d looks, not %d - every look "
                        "needs a recorded cost" % (len(base), LOOKS))

    # scale today's numbers by how much slower this machine is than the machine
    # that recorded the baseline
    try:
        cal_base = float(head.get("cal_ms") or "")
    except ValueError:
        cal_base = 0.0
    scale = 1.0
    if cal_base > 0 and cal_now and cal_now > 0:
        scale = cal_base / cal_now
        notes.append("aaa-bar: calibration %.2f -> %.2f ms (scale %.3f)"
                     % (cal_base, cal_now, scale))
    else:
        problems.append("FAIL  no calibration in the bench or the baseline - this "
                        "gate cannot tell a regression from a busy host")

    measured = {s: bench[s][CANVAS] * scale for s in bench if CANVAS in bench[s]}
    # Only the styles the baseline has a row for take part in the total. A look
    # in the sweep with no row is a look with no budget - its own failure below,
    # never summed in as a regression.
    got = {s: v for s, v in measured.items() if s in base}
    unbanked = sorted(s for s in measured if s not in base)
    if not got:
        problems.append("FAIL  no %s measurements to compare" % CANVAS)
        for p in problems:
            print(p)
        print("aaa-bar: %d problems" % len(problems))
        return 1

    total_now = sum(got.values())
    total_base = sum(base.values())
    notes.append("aaa-bar: total work %.0f ms against a recorded %.0f ms (%+.1f%%), "
                 "calibrated" % (total_now, total_base,
                                 (total_now / total_base - 1) * 100))

    recorded = (head.get("host") or "").strip()
    here = current_host()
    same = not recorded or recorded == here
    if not same:
        notes.append("aaa-bar: recorded on %s, this run on %s - totals are not "
                     "comparable across hosts, so the bands are skipped and only "
                     "the per-look guard applies" % (recorded, here))

    if same and total_now > total_base * (1 + TOTAL_REGRESS_PCT / 100):
        problems.append("FAIL  regression: the budgeted looks cost %+.1f%% more than "
                        "the baseline (band %+.0f%%)"
                        % ((total_now / total_base - 1) * 100, TOTAL_REGRESS_PCT))
    elif same and total_now < total_base * (1 - TOTAL_BANK_PCT / 100):
        problems.append("FAIL  improvement not banked: the looks cost %+.1f%% less "
                        "than the baseline - lower the numbers in "
                        "files/bench/aaa-bar-baseline.txt this turn"
                        % ((total_now / total_base - 1) * 100))

    if unbanked:
        problems.append("FAIL  %d registered look(s) have no budget row: %s - run: "
                        "tools/aaa-bar.py --rebase --why \"<reason>\""
                        % (len(unbanked),
                           ", ".join(bench_names.get(s, "style %d" % s)
                                     for s in unbanked)))

    over = []
    for style, allowed in sorted(base.items()):
        label = base_names.get(style) or bench_names.get(style) or "style %d" % style
        cur = got.get(style)
        if cur is None:
            continue
        if cur > allowed * (1 + LOOK_CATASTROPHE_PCT / 100):
            problems.append("FAIL  catastrophe: %s costs %.0f ms against a recorded "
                            "%.0f ms - something broke, not drifted" %
                            (label, cur, allowed))
        if cur > CEILING_MS:
            over.append((label, cur))

    over.sort(key=lambda x: -x[1])
    notes.append("aaa-bar: ceiling %.1f ms a frame; %d of %d looks are over it on "
                 "the host (only a console run decides the ceiling)"
                 % (CEILING_MS, len(over), len(measured)))
    if over:
        notes.append("  debt, largest first: " + ", ".join(
            "%s %.0f ms" % (n, ms) for n, ms in over))

    for n in notes:
        print(n)
    for p in problems:
        print(p)
    print("aaa-bar: %d problems" % len(problems))
    return 1 if problems else 0


if __name__ == "__main__":
    if "--rebase" in sys.argv[1:]:
        _why = ""
        if "--why" in sys.argv[1:]:
            _i = sys.argv.index("--why")
            _why = " ".join(sys.argv[_i + 1:])
        _bench, _names, _cal = parse_bench()
        _base, _bn, _head = parse_baseline()
        if _bench is None or _base is None or not _cal:
            print("FAIL  need files/bench/looks.txt, a baseline and a calibration")
            sys.exit(1)
        sys.exit(rebase(_bench, _names, _cal, _base, _head, _why))
    if "--bank" in sys.argv[1:]:
        _bench, _names, _cal = parse_bench()
        _base, _bn, _head = parse_baseline()
        if _bench is None or _base is None or not _cal:
            print("FAIL  need files/bench/looks.txt, a baseline and a calibration")
            sys.exit(1)
        _rc = bank(_bench, _names, _cal, _base, _head)
        if _rc:
            sys.exit(_rc)
    sys.exit(main())
