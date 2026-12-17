#!/usr/bin/env python3
"""Check the skill-usage table: every use leaves an artefact, or it is not a use.

The owner asked whether the skills actually help. A skill that fires silently
cannot answer that, so `docs/SKILL-USE.md` records each firing against the file
it changed, and this fails `make check` when a row is unverifiable.
"""
import os, re, sys

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
VERDICTS = {"working", "partial", "new", "amended", "retired", "inert"}

use = open("docs/SKILL-USE.md", encoding="utf-8").read()
reg = open("docs/ACCOUNT-SKILLS.md", encoding="utf-8").read()
known = set(re.findall(r"^\| `([a-z0-9-]+)` \|", reg, re.M))
known |= {f[:-3] for f in os.listdir("docs/skills") if f.endswith(".md")}

rows, bad = [], []
for line in use.splitlines():
    if not line.startswith("| 20"):
        continue
    c = [x.strip() for x in line.strip("|").split("|")]
    if len(c) != 4:
        bad.append("row is not four cells: " + line[:60]); continue
    when, skill, art, verdict = c
    name = skill.strip("`")
    if name not in known:
        bad.append("unknown skill `%s`" % name)
    paths = re.findall(r"`([^`]+)`", art)
    if not paths:
        bad.append("`%s` cites no artefact" % name)
    elif not any(os.path.exists(p) for p in paths):
        bad.append("`%s` cites only missing files: %s" % (name, ", ".join(paths)))
    if verdict not in VERDICTS:
        bad.append("`%s` verdict %r is not one of %s" % (name, verdict, ", ".join(sorted(VERDICTS))))
    rows.append(name)

for b in bad:
    print("FAIL  " + b)
never = sorted(known - set(rows))
print("skill-use: %d uses recorded, %d distinct skills, %d never used (reported, not failed)"
      % (len(rows), len(set(rows)), len(never)))
sys.exit(1 if bad else 0)
