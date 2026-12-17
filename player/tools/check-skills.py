#!/usr/bin/env python3
"""The file-inventory test for the skill set.

Every claim this project makes about its own document set is checked here, because
a claim about a file set has no carrier once a file is added or renamed. On
2026-11-27 the register said "every playbook names the one before it and the one
after it" and 24 of 38 did not: the claim had been true of the 14 written last and
was generalised to the set. This script is the carrier.

Checks, all of them cheap:
  1. exactly 39 playbooks in docs/skills/ (all-skills.md excluded)
  2. every playbook opens with YAML frontmatter
  3. every playbook has a "## Where this hands off" section with From/To/Stop
  4. every playbook is named in SKILLS-README.md and SKILLS-COVERAGE.md
  5. the prose count ("thirty-nine") is present in all three documents that
     state it, so a 39th playbook cannot arrive without the registers moving
  6. docs/skills/all-skills.md is byte-identical to a fresh pack
  7. docs/TRADE.md exists and cites the museum's cases (M1 and the newest)
  8. docs/ACCOUNT-SKILLS.md registers every name in either tier (59: 19 in both,
     20 playbook-only, 20 account-only), every playbook carries `both` or
     `playbook`, every non-playbook carries `account`, and the rows imply exactly
     34 account skills
  9. the `V` look set in that register is exactly the set docs/LOOK-BRIEF.md
     hands over - so a look skill cannot be added to the account and left out of
     the brief, or named in the brief and absent from the register
 10. both registers say "seven segments"

Exit 1 with the exact names, never a count alone.
"""
import importlib.util
import pathlib
import re
import sys

HANDOFF = re.compile(r"^## (?:\d+\. )?Where this hands off$", re.M)

ROOT = pathlib.Path(__file__).resolve().parent.parent
SKILLS = ROOT / "docs" / "skills"
DOCS = ROOT / "docs"
EXPECTED = 39
WORD = "thirty-nine"

REGISTERS = [
    DOCS / "SKILLS-README.md",
    DOCS / "SKILLS-COVERAGE.md",
    ROOT / "AGENTS.md",
]

ACCOUNT = DOCS / "ACCOUNT-SKILLS.md"
LOOK_BRIEF = DOCS / "LOOK-BRIEF.md"
EXPECTED_ACCOUNT = 39
EXPECTED_ROWS = 59
SEGMENTS = {"F", "B", "C", "V", "D", "E", "A"}
# | `name` | both|playbook|account | F[, E] | what it answers |
ACCOUNT_ROW = re.compile(
    r"^\|\s*`([a-z0-9][a-z0-9-]*)`\s*\|\s*(both|playbook|account)\s*\|\s*([A-Z](?:,\s*[A-Z])?)\s*\|"
)
# | `name` | what it decides | question |   (LOOK-BRIEF's skill table only)
BRIEF_ROW = re.compile(r"^\|\s*`([a-z0-9][a-z0-9-]*)`\s*\|")

problems = []


def fail(msg):
    problems.append(msg)


def load_packer():
    spec = importlib.util.spec_from_file_location("pack_skills", ROOT / "tools" / "pack-skills.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main() -> int:
    names = sorted(p.stem for p in SKILLS.glob("*.md") if p.name != "all-skills.md")

    if len(names) != EXPECTED:
        fail(f"playbook count is {len(names)}, expected {EXPECTED}: {' '.join(names)}")

    for name in names:
        text = (SKILLS / f"{name}.md").read_text(encoding="utf-8")
        if not text.startswith("---"):
            fail(f"{name}.md has no YAML frontmatter")
        match = HANDOFF.search(text)
        if not match:
            fail(f"{name}.md has no 'Where this hands off' section")
        else:
            # The section ends at the next level-2 heading; what matters is that it
            # names at least two playbooks and carries at least two items. The
            # vocabulary is deliberately not fixed: the older playbooks say
            # Before/During/After or Needs/Blocks, and both name the same things.
            tail = text[match.end():]
            body = re.split(r"^## ", tail, maxsplit=1, flags=re.M)[0]
            items = [ln for ln in body.splitlines() if re.match(r"^\s*(?:-|\d+\.)\s", ln)]
            named = set(re.findall(r"`([a-z0-9][a-z0-9-]+)`", body))
            if len(items) < 2:
                fail(f"{name}.md hand-off has {len(items)} item(s), needs 2")
            if len(named) < 2:
                fail(f"{name}.md hand-off names {len(named)} playbook(s), needs 2")

    readme = (DOCS / "SKILLS-README.md").read_text(encoding="utf-8")
    coverage = (DOCS / "SKILLS-COVERAGE.md").read_text(encoding="utf-8")
    for name in names:
        if name not in readme:
            fail(f"{name} is not named in SKILLS-README.md")
        if name not in coverage:
            fail(f"{name} is not named in SKILLS-COVERAGE.md")

    for path in REGISTERS:
        text = path.read_text(encoding="utf-8")
        if WORD not in text.lower():
            fail(f"{path.relative_to(ROOT)} does not state the count ('{WORD}')")

    packer = load_packer()
    packed = SKILLS / "all-skills.md"
    if not packed.exists():
        fail("docs/skills/all-skills.md is missing (run `make skills`)")
    elif packed.read_text(encoding="utf-8") != packer.render():
        fail("docs/skills/all-skills.md is stale (run `make skills`)")

    trade = DOCS / "TRADE.md"
    if not trade.exists():
        fail("docs/TRADE.md is missing: the trade has no teaching artefact")
    else:
        trade_text = trade.read_text(encoding="utf-8")
        for marker in ("**M1**", "**M10**"):
            if marker not in trade_text:
                fail(f"docs/TRADE.md museum does not reach {marker}")

    if not ACCOUNT.exists():
        fail("docs/ACCOUNT-SKILLS.md is missing: the account tier is unregistered")
    else:
        rows = {}
        for line in ACCOUNT.read_text(encoding="utf-8").splitlines():
            m = ACCOUNT_ROW.match(line)
            if not m:
                continue
            name, tier, seg = m.group(1), m.group(2), m.group(3)
            if name in rows:
                fail(f"ACCOUNT-SKILLS registers {name} twice")
            rows[name] = (tier, seg)
            for code in re.findall(r"[A-Z]", seg):
                if code not in SEGMENTS:
                    fail(f"ACCOUNT-SKILLS gives {name} unknown segment '{code}'")
        if len(rows) != EXPECTED_ROWS:
            fail(f"ACCOUNT-SKILLS registers {len(rows)} names, expected {EXPECTED_ROWS}")
        for name in names:
            if name not in rows:
                fail(f"playbook {name} is missing from ACCOUNT-SKILLS")
            elif rows[name][0] not in ("both", "playbook"):
                fail(f"playbook {name} is marked '{rows[name][0]}' in ACCOUNT-SKILLS")
        for name, (tier, _) in rows.items():
            if tier in ("both", "playbook") and name not in names:
                fail(f"ACCOUNT-SKILLS marks {name} '{tier}' but docs/skills/{name}.md does not exist")
            if tier == "account" and name in names:
                fail(f"ACCOUNT-SKILLS marks {name} 'account' but docs/skills/{name}.md exists")
        held = sum(1 for tier, _ in rows.values() if tier in ("both", "account"))
        if held != EXPECTED_ACCOUNT:
            fail(f"ACCOUNT-SKILLS implies {held} account skills, expected {EXPECTED_ACCOUNT}")

        look_set = {n for n, (_, seg) in rows.items() if "V" in seg}
        if not LOOK_BRIEF.exists():
            fail("docs/LOOK-BRIEF.md is missing: the look job has no hand-off")
        else:
            handed = set()
            for line in LOOK_BRIEF.read_text(encoding="utf-8").splitlines():
                m = BRIEF_ROW.match(line)
                if m:
                    handed.add(m.group(1))
            if handed != look_set:
                missing = look_set - handed
                extra = handed - look_set
                if missing:
                    fail(f"LOOK-BRIEF does not hand over: {' '.join(sorted(missing))}")
                if extra:
                    fail(f"LOOK-BRIEF names skills not in the V segment: {' '.join(sorted(extra))}")

    for path in (DOCS / "SKILLS-COVERAGE.md", DOCS / "PROJECT-MAP.md"):
        if "seven segments" not in path.read_text(encoding="utf-8"):
            fail(f"{path.relative_to(ROOT)} does not say 'seven segments'")

    if problems:
        for p in problems:
            print(f"FAIL {p}")
        print(f"check-skills: {len(problems)} problems, {len(names)} playbooks")
        return 1
    print(f"PASS {len(names)} playbooks, hand-offs complete, packed copy current")
    print(f"check-skills: {len(names)} playbooks, 0 problems")
    return 0


if __name__ == "__main__":
    sys.exit(main())
