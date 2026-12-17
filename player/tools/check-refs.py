#!/usr/bin/env python3
"""check-refs.py - the generational documents must name files that exist.

Written 2026-11-29. `docs/GENERATIONS.md` is a projection, and a projection is
where invented specifics hide: a path that was renamed, a tool that never
existed, a "this is enforced by X" with no X. Every path it mentions in
backticks is checked here, and every release passport must parse and carry its
required keys. If a document points at the tree, the tree either backs it or the
gate fails.

    python3 tools/check-refs.py
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, "docs", "GENERATIONS.md")
PREFIXES = ("docs/", "rebuild/", "src/", "tools/", "test/", "preview/",
            "third_party/", "files/")

bad = []
if not os.path.exists(DOC):
    print("FAIL  docs/GENERATIONS.md is missing")
    sys.exit(1)

text = open(DOC, encoding="utf-8").read()
# only backticked single tokens that look like a path in this tree
cands = set(re.findall(r"`([A-Za-z0-9_./-]+)`", text))
checked = 0
BARE = re.compile(r"^[A-Za-z0-9_.-]+\.(md|html|c|h|py|json)$")
for c in sorted(cands):
    if not c.startswith(PREFIXES):
        # A bare file name still promises a file: `STATUS.html`, `AGENTS.md`.
        # Without this, a document can point at a root file that is gone and
        # the gate says nothing - which is how the first version of this tool
        # missed two references of its own.
        if "/" not in c and (BARE.match(c) or c == "Makefile"):
            checked += 1
            if not os.path.exists(os.path.join(ROOT, c)):
                bad.append("docs/GENERATIONS.md names %s, which does not exist" % c)
        continue
    if "*" in c or c.endswith("/"):
        pattern = c.rstrip("/") + "/*"
        exists = bool(glob.glob(os.path.join(ROOT, pattern)))
    else:
        exists = os.path.exists(os.path.join(ROOT, c))
    checked += 1
    if not exists:
        bad.append("docs/GENERATIONS.md names %s, which does not exist" % c)

for path in sorted(glob.glob(os.path.join(ROOT, "files", "passport", "*.json"))):
    try:
        doc = json.load(open(path, encoding="utf-8"))
    except ValueError as exc:
        bad.append("%s is not valid JSON: %s" % (os.path.basename(path), exc))
        continue
    for key in ("version", "build_id", "md5", "pkg", "bytes"):
        if key not in doc:
            bad.append("%s has no %s" % (os.path.basename(path), key))
    bid = str(doc.get("build_id", ""))
    if not re.match(r"^v\d+\.\d+-[0-9a-f]{12}$", bid):
        bad.append("%s build id %r is not v<ver>-<12 hex>" % (os.path.basename(path), bid))

for b in bad:
    print("FAIL  " + b)
print("refs: %d paths in GENERATIONS.md checked, %d passports verified, %d bad"
      % (checked, len(glob.glob(os.path.join(ROOT, "files", "passport", "*.json"))),
         len(bad)))
sys.exit(1 if bad else 0)
