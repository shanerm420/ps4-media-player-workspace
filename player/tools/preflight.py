#!/usr/bin/env python3
"""Preflight: put the state in front of the agent, and refuse what already failed.

Written 2026-11-27 because the rules were documented and still not followed. The
diagnosis, recorded rather than repeated: a rule in prose is read once and then
decays, while nothing at the point of action refuses the mistake. This file is
that refusal, for the two mistakes that cost this project real time:

  * a package built and handed over with no ledger row (G13), and
  * a cause asserted with no claim level (G16).

`python3 tools/preflight.py` prints the brief. `--gate` (part of `make check`)
also enforces the two checks above and exits non-zero.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)


def read(path):
    try:
        with open(path, encoding="utf-8") as f:
            return f.read()
    except OSError:
        return ""


def section(text, number):
    """The text of `## N. ...` up to the next `## ` heading."""
    m = re.search(r"^##\s+%s[.\s].*$" % re.escape(str(number)), text, re.M)
    if not m:
        return ""
    nxt = re.search(r"^##\s", text[m.end():], re.M)
    return text[m.end():m.end() + nxt.start()] if nxt else text[m.end():]


manifest = read("MANIFEST.md")
ledger = read("docs/LEDGER.md")
problems = read("APPENDIX-PROBLEMS.md")

rows = [r for r in ledger.splitlines() if r.startswith("| 20")]

print("=" * 72)
print("PREFLIGHT  -  the six questions, then the state")
print("=" * 72)
print("""1. What does MANIFEST.md 2 say the state is, and does this step change it?
2. Which recorded fact (9/K-numbers) or skill does this step test?
3. Has this failure happened before? Cite the ledger row and what it ruled out.
4. What single variable changes, and what result would refute it?
5. Claim level: verified here, verified elsewhere, or hypothesis?
6. What does the owner do, and is that one trip with something to enjoy?""")

print("\n-- state (MANIFEST 2) " + "-" * 50)
for line in section(manifest, 2).splitlines():
    if line.startswith("| Next action"):
        print(line[:400])

_nxt = [l for l in section(manifest, 2).splitlines() if l.startswith("| Next action")]
if _nxt:
    first = _nxt[0].strip("|").split("|")[1].strip()
    task = first[:200]
    import subprocess
    out = subprocess.run([sys.executable, "tools/skills-for.py", task],
                         capture_output=True, text=True).stdout.splitlines()
    print("\n-- skills for this step (tools/skills-for.py) " + "-" * 28)
    for l in out[1:6]:
        print("  " + l.strip()[:110])

print("\n-- last three ledger rows " + "-" * 46)
for r in rows[-3:]:
    cells = [c.strip() for c in r.strip("|").split("|")]
    print("  %s  %s" % (cells[0][:10], (cells[1] if len(cells) > 1 else "")[:90]))

print("\n-- causes already retracted (do not reuse) " + "-" * 30)
n_ret = 0
for line in problems.splitlines():
    if "RETRACTED" in line and line.startswith("|"):
        print("  " + line.split("|")[1].strip()[:110])
        n_ret += 1
if not n_ret:
    print("  (none)")

print("\n-- open questions in MANIFEST 10 " + "-" * 41)
q = re.findall(r"^(\d+[a-z]?)\.\s+\*\*(.+?)\*\*", section(manifest, 10), re.M)
for num, title in q:
    print("  %-4s %s" % (num, title[:90]))

failed = []

# 1. every package this manifest names has a ledger row carrying its MD5
md5s = set(re.findall(r"MD5 `([0-9a-f]{32})`", manifest))
for m in sorted(md5s):
    if m not in ledger:
        failed.append("package MD5 %s is in MANIFEST and not in docs/LEDGER.md" % m)

# 2. a cause asserted in the problem appendix carries a claim level
for line in problems.splitlines():
    if not line.startswith("|"):
        continue
    cells = [c.strip() for c in line.strip("|").split("|")]
    if len(cells) < 2 or cells[0].lower() in ("problem", "#", "---"):
        continue
    if re.search(r"\bcause\b|\bcaused by\b", cells[1], re.I):
        if "claim level" not in line.lower():
            failed.append("cause claim with no claim level: %s" % cells[0][:70])

print("\n-- result " + "-" * 61)
if failed:
    for f in failed:
        print("FAIL  " + f)
else:
    print("ok    state printed, no package off the books, every cause has a level")

if "--gate" in sys.argv and failed:
    sys.exit(1)
sys.exit(0)
