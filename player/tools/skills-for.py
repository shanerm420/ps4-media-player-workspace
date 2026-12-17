#!/usr/bin/env python3
"""skills-for: look a skill up when the task calls for one.

The library existed and was not being queried. This is the query, and
`docs/SKILL-ROUTING.md` is the table it is audited against:

  python3 tools/skills-for.py "the package will not install"
  python3 tools/skills-for.py --next      # skills for the current next action
  python3 tools/skills-for.py --audit     # the routing table, tested

Scoring is deliberately boring: a word in the skill's name counts three, a word
in what it answers counts one. A router nobody can predict is a router nobody
trusts, and an unpredictable answer is worse than a list.
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

STOP = set("""a an and any are as at be been before by can do does for from had has
have how if in into is it its of on or our so than that the their them then there
these this to was we were what when where which while who why will with without
you your not no but all one two """.split())


def words(text):
    return [w for w in re.findall(r"[a-z0-9]+", text.lower()) if w not in STOP and len(w) > 2]


def load_register():
    """>>> [(name, source, what_it_answers)]"""
    out = []
    try:
        reg = open("docs/ACCOUNT-SKILLS.md", encoding="utf-8").read()
    except OSError:
        reg = ""
    for line in reg.splitlines():
        if not line.startswith("| `"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 4:
            continue
        name = cells[0].strip("`")
        if not re.fullmatch(r"[a-z0-9-]+", name):
            continue
        out.append((name, "account", cells[3]))
    for fn in sorted(os.listdir("docs/skills")):
        if not fn.endswith(".md"):
            continue
        text = open(os.path.join("docs/skills", fn), encoding="utf-8").read()
        m = re.search(r"^---\n(.*?)\n---", text, re.S)
        desc = ""
        if m:
            d = re.search(r"^description:\s*(.+?)(?=^\w+:|\Z)", m.group(1), re.S | re.M)
            if d:
                desc = " ".join(d.group(1).split())
        if not desc:
            body = re.sub(r"^---.*?---", "", text, flags=re.S)
            body = "\n".join(l for l in body.splitlines() if l.strip() and not l.startswith("#"))
            desc = " ".join(body.split())[:300]
        out.append((fn[:-3], "playbook", desc))
    return out


REG = load_register()


def stem(t):
    """A four-letter key, so failed/failure/fails still meet. Crude on purpose."""
    return t[:4] if len(t) > 4 else t


INDEX = []          # (name, src, desc, name_keys, text_keys)
DF = {}
for _n, _s, _d in REG:
    _nk = {stem(w) for w in words(_n.replace("-", " "))}
    _tk = _nk | {stem(w) for w in words(_d)}
    INDEX.append((_n, _s, _d, _nk, _tk))
    for _k in _tk:
        DF[_k] = DF.get(_k, 0) + 1
N = max(len(INDEX), 1)
# A word in most skills discriminates nothing: package, console, skill, work.
GENERIC = {k for k, v in DF.items() if v > N * 0.22}


ROUTES = []          # (phrase_stems, [skill names]) from docs/SKILL-ROUTING.md
try:
    for _l in open("docs/SKILL-ROUTING.md", encoding="utf-8").read().splitlines():
        if _l.startswith("| ") and "`" in _l and not _l.startswith("|---"):
            _c = [x.strip() for x in _l.strip("|").split("|")]
            if len(_c) != 2:
                continue
            _names = re.findall(r"`([a-z0-9-]+)`", _c[1])
            if _names:
                ROUTES.append(({stem(w) for w in words(_c[0])}, _names))
except OSError:
    pass


def curated(task):
    """The table is the index: a task of a known type gets its skills, first."""
    q = {stem(w) for w in words(task)}
    best, out = 0.0, []
    for phrase, names in ROUTES:
        if not phrase:
            continue
        overlap = len(q & phrase) / float(len(phrase))
        if overlap > best:
            best, out = overlap, names
    return out if best >= 0.5 else []


def route(task, k=6):
    q = [stem(w) for w in words(task)]
    if not q:
        return []
    scored = []
    for name, src, desc, nk, tk in INDEX:
        score = 0.0
        for w in set(q):
            import math
            idf = math.log(1.0 + N / max(DF.get(w, 1), 1))
            # A generic word still counts, at a fifth: dropping it outright made
            # "why did it fail" unable to reach the skill about failures.
            damp = 0.2 if w in GENERIC else 1.0
            if w in nk:
                score += 3.0 * idf * damp
            elif w in tk:
                score += 1.0 * idf * damp
        if score:
            scored.append((score, name, src, desc))
    scored.sort(key=lambda t: (-t[0], t[1], t[2]))
    seen, out = set(), []
    for name in curated(task):                 # curated first, then text matches
        for sc, n2, src, desc in scored:
            if n2 == name:
                seen.add(name); out.append((sc + 100, name, src, desc)); break
        else:
            for n2, src, desc in REG:
                if n2 == name:
                    seen.add(name); out.append((100.0, name, src, desc)); break
                if len(out) >= k:
                    break
        if len(out) >= k:
            break
    for sc, name, src, desc in scored:
        if name in seen:          # the same skill in both tiers is one skill
            continue
        seen.add(name)
        out.append((round(sc, 1), name, src, desc))
        if len(out) == k:
            break
    return out


def next_action():
    man = open("MANIFEST.md", encoding="utf-8").read()
    rows = [l for l in man.splitlines() if l.startswith("| Next action")]
    return " ".join(rows)


def main():
    args = sys.argv[1:]
    if "--audit" in args:
        return audit()
    task = next_action() if "--next" in args else " ".join(a for a in args if not a.startswith("--"))
    if not task.strip():
        print("usage: skills-for.py \"<task>\" | --next | --audit")
        return 2
    hits = route(task, 6)
    print("task: " + " ".join(task.split())[:160])
    if not hits:
        print("no skill matches - that is a gap in the library, and it is reported, not hidden")
        return 1
    for score, name, src, desc in hits:
        where = "docs/skills/%s.md" % name if src == "playbook" else "account"
        print("  %-26s %-9s %-4d %s" % (name, "[%s]" % src[0], score, where))
        print("     " + desc[:110])
    return 0


def audit():
    try:
        table = open("docs/SKILL-ROUTING.md", encoding="utf-8").read()
    except OSError:
        print("FAIL  docs/SKILL-ROUTING.md is missing")
        return 1
    known = {n for n, _, _ in REG}
    rows = [l for l in table.splitlines() if l.startswith("| ") and "`" in l and not l.startswith("|---")]
    bad, n = [], 0
    for line in rows:
        cells = [c.strip() for c in line.strip("|").split("|")]
        if len(cells) != 2:
            continue
        task, names = cells
        want = re.findall(r"`([a-z0-9-]+)`", names)
        if not want:
            continue
        n += 1
        ranked = route(task, 12)
        hits = {n for sc, n, _s, _d in ranked}
        for w in want:
            if w not in known:
                bad.append("\"%s\": names unknown skill `%s`" % (task, w))
            elif w not in hits:
                bad.append("\"%s\": router does not return `%s` (it returns %s)"
                           % (task, w, ", ".join(sorted(hits)) or "nothing"))
    for b in bad:
        print("FAIL  " + b)
    print("skill-routing: %d tasks, %d routing failures" % (n, len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
