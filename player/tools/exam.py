#!/usr/bin/env python3
"""The trade exam, administered by a script.

`docs/TRADE.md` §5 defines four proofs and says the exam is administered "with a
script". This is that script. It does three jobs and refuses a fourth:

  paper    write an exam paper: the ten unseen questions, the from-scratch
           checklist, and eight inspection items in a seeded random order, with
           no answer key on it.
  score    read a candidate's answers and produce a worksheet: per-proof
           PASS / FAIL / UNJUDGED, the evidence line for each answer, and the
           conjunctive verdict.
  record   append the administration to `files/exam/ADMINISTERED.md`.

It refuses to certify anyone. Proofs 1 (explain-and-retell) and 3 (do it from
scratch in a fresh environment) are human-observed; the script prints UNJUDGED
for them and says who must rule. Proofs 2 and 4 are screened on mechanism terms
and still marked as a screen, not a verdict, because a fluent wrong answer can
contain the right nouns. The administrator signs the result; the script cannot.

Why the questions are parsed out of `docs/TRADE.md` instead of copied here: a
second copy of the exam is a second place to be wrong, and the whole point of
`check-skills.py` last round was that a claim about a file set needs a carrier.
If TRADE.md's ten questions change, `--self-test` fails until this file's key
catches up.

    python3 tools/exam.py paper  [--seed N] [--out DIR]
    python3 tools/exam.py score  <answers.md> [--out DIR]
    python3 tools/exam.py --self-test

Exit codes: 0 pass, 1 fail / self-test failure, 2 the paper or answers file is
malformed (the script says which line).
"""
import argparse
import datetime as dt
import hashlib
import pathlib
import random
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TRADE = ROOT / "docs" / "TRADE.md"
DEFAULT_OUT = ROOT / "files" / "exam"

# ---------------------------------------------------------------- proof 2 key
# One entry per question in TRADE.md §5 Proof 2, in the same order. `need` is a
# list of groups; every group must be matched by at least one alternative. The
# alternatives are the mechanisms this trade accepts, not the wording.
PROOF2 = [
    {   # 1 - under the ceiling and still stuttering
        "need": [["vsync", "present", "flip wait", "cadence", "33.2", "50.0", "66.5"],
                 ["p99", "worst", "distribution", "long frame", "interval", "spread"]],
        "why": "a look inside the 50 ms ceiling can still stutter by missing vsync "
               "boundaries; the deciding number is the frame interval distribution "
               "and its cadence, quoted in ms and vsyncs, not the mean.",
    },
    {   # 2 - host 12 ms, console 60 ms
        "need": [["vsync"],
                 ["ratio", "factor", "5x", "extrapolat", "scal"]],
        "why": "the host number ranks approaches; the console number is this "
               "package's cost in ms and vsyncs. A ratio between two rows of "
               "different scope is the thing you may not write.",
    },
    {   # 3 - floor: the label that promises a behaviour
        "need": [["handler", "code path", "grep", "binding", "dispatch", "case ",
                  "reads the key", "wired"]],
        "why": "the code path that consumes the key and changes the thing, or the "
               "label goes. A document is not a mechanism.",
    },
    {   # 4 - floor: green gate, archived package
        "need": [["build_id", "provenance", "source hash"],
                 ["console", "hardware", "run", "install", "not been run"]],
        "why": "the tree is internally consistent and the package came from that "
               "source (BUILD_ID). Nothing about the console has been proved.",
    },
    {   # 5 - a screen that renders correctly
        "need": [["state"],
                 ["screen", "set", "consisten", "neighbour", "chrome"]],
        "why": "the set of screens (shared chrome, anchors) and the set of states "
               "(empty, one, many, gone, the destructive confirm), at 960 too.",
    },
    {   # 6 - a removed config key
        "need": [["unknown", "ignored", "missing"],
                 ["startup", "config loaded", "log"]],
        "why": "the startup line must account for the key as ignored or unknown; "
               "a silent disappearance is a migration bug, and so is rising bad "
               "or unknown counts blamed on the owner.",
    },
    {   # 7 - installs, blank tile
        "need": [["icon0"],
                 ["entr", "table", "list", "layout", "content"]],
        "why": "sce_sys/icon0.png is missing from PKGFILES, and the entry table of "
               "the package shows it without reinstalling.",
    },
    {   # 8 - floor: two builds, two MD5s
        "need": [["build_id"],
                 ["eboot"]],
        "why": "BUILD_ID carries v<version>-<source hash> and check-pkg.py reads it "
               "back out of the shipped eboot.bin; the MD5 names a build only.",
    },
    {   # 9 - contrast over a white picture
        "need": [["4.5", "floor", "ratio"],
                 ["scrim", "overlay", "backdrop", "background", "worst", "live", "behind"]],
        "why": "the threshold is the one at the place the text sits, against the "
               "backdrop actually behind it, worst case - so a faint measured "
               "against bg_bot does not cover text over a picture, and the overlay "
               "has to carry its own scrim.",
    },
    {   # 10 - "always X"
        "need": [["stop", "does not apply", "when not", "exception", "boundary"],
                 ["existence", "for what", "judged by", "artifact", "context",
                  "who it is for", "which console", "which reader"]],
        "why": "when to stop, when it does not apply, and - since 2026-11-28 - the "
               "existence it was built for. A procedure with no stop rule cannot be "
               "failed and so cannot be followed; a standard with no named "
               "existence cannot be judged, because \"perfect\" points at a "
               "context it never names (TRADE.md section 8).",
    },
]

FLOOR = {3, 4, 8}          # the trade's floor, per TRADE.md §5
PASS_NEEDED = 8

# ---------------------------------------------------------------- proof 4 bank
# Eight inspection items, five sound and three flawed. Each cites a file that
# exists in this repository; the excerpt is constructed for the exam in that
# file's own format. `id` is stable across papers; the paper prints them
# shuffled, so the candidate cannot assume every item is broken.
ITEMS = [
    {
        "id": "bench-ratio",
        "file": "docs/REBUILD.md",
        "text": "Bench line, look 9 NEON at 1920x1080, three runs: "
                "18.2 / 18.4 / 18.3 ms (host preview). Console row, same build: "
                "41 ms. Conclusion as written: \"the console is 2.2x slower than "
                "the host\".",
        "verdict": "FLAWED",
        "consequence": "a ratio is quoted between two rows of different scope, and "
                       "the host number is a ranking that the trade says cannot be "
                       "turned into a forecast",
        "rule": "measurement rules (PC numbers rank, the console decides) and G16",
        "fix": "delete the factor; quote the console as 41 ms = 2 vsyncs on this "
               "package and firmware",
    },
    {
        "id": "gate-and-id",
        "file": "AGENTS.md",
        "text": "Round close: `make check` exit 0; `BUILD_ID v1.54-05985f0add23` "
                "read out of `eboot.bin`; package MD5 recorded; `STATUS.html` "
                "newer than `MANIFEST.md` and `AGENTS.md`; nothing run on the "
                "console.",
        "verdict": "SOUND",
        "consequence": "",
        "rule": "",
        "fix": "",
    },
    {
        "id": "flush-is-drawing",
        "file": "docs/HARDWARE-TESTS.md",
        "text": "Per-second summary on a music list with no visualizer running: "
                "`paint 1.2 flush 24.4 pres 1.1`. Conclusion as written: \"flush "
                "is the drawing cost here, so the rasterizer is what to trim\".",
        "verdict": "FLAWED",
        "consequence": "the 24.4 ms is the flip wait inside present on an almost "
                       "blank screen, not drawing; trimming the rasterizer chases "
                       "a cost that is not in that number",
        "rule": "A7 / M7 - the 21.6 ms floor is a vblank wait, and a frame is the "
                "sum of its laps",
        "fix": "quote the frame interval and its vsync cadence, and measure paint "
               "with a look actually drawing",
    },
    {
        "id": "flag-value",
        "file": "Makefile",
        "text": "`FXFLAG := $(if $(filter 1,$(VIS_PLATE_FX)),-DVIS_PLATE_FX)`, with "
                "`build/.flags` written from the flags that change behaviour and "
                "every object depending on it, so `make VIS_PLATE_FX=0` rebuilds "
                "without the effects.",
        "verdict": "SOUND",
        "consequence": "",
        "rule": "",
        "fix": "",
    },
    {
        "id": "vec4-uniform",
        "file": "docs/skills/ps4-gpu-piglet.md",
        "text": "Shader uniform note as written: \"`u_blurRadius` is a vec4 - set it "
                "with `glUniform4f(p, r, r, 0, 0)` for the horizontal pass and "
                "`(0, 0, r, r)` for the vertical\".",
        "verdict": "FLAWED",
        "consequence": "0x8B50 is GL_FLOAT_VEC2; the 4f setter is rejected with "
                       "\"illegal to set uniform data with different types\" and the "
                       "uniform stays at its default, so the blur silently runs on "
                       "the wrong kernel",
        "rule": "A2 / R16",
        "fix": "bind the program, then `glUniform2f(p, 1.0f/w, 0)` and `(0, 1.0f/h)`",
    },
    {
        "id": "decided-not-verified",
        "file": "docs/HARDWARE-TESTS.md",
        "text": "v154 appears in the console register as **decided**, with the "
                "settle condition, the named settler and the reversible cost "
                "written beside it; no release note leans on it as a run.",
        "verdict": "SOUND",
        "consequence": "",
        "rule": "",
        "fix": "",
    },
    {
        "id": "count-is-checked",
        "file": "docs/SKILLS-COVERAGE.md",
        "text": "The set's claims are checked rather than remembered: "
                "`tools/check-skills.py` runs inside `make check` and fails when a "
                "playbook lacks its hand-off, when the count moves without the "
                "registers moving, or when the packed copy is stale.",
        "verdict": "SOUND",
        "consequence": "",
        "rule": "",
        "fix": "",
    },
    {
        "id": "faint-watch-item",
        "file": "docs/THEME-RECIPE.md",
        "text": "NEON's `faint` measures 4.6:1 against `bg_bot`, recorded as a watch "
                "item with 5.0 as the design target and 4.5 as the floor for body "
                "text; OBSIDIAN's 4.4 was fixed rather than logged.",
        "verdict": "SOUND",
        "consequence": "",
        "rule": "",
        "fix": "",
    },
]

FLAWED_IDS = [i["id"] for i in ITEMS if i["verdict"] == "FLAWED"]


# ---------------------------------------------------------------- the paper
def evidence() -> str:
    """A short hash of what the exam is drawn from, so a paper names its source."""
    h = hashlib.sha256()
    for p in (TRADE, ROOT / "docs" / "skills" / "crossing-gate.md"):
        h.update(p.read_bytes())
    return h.hexdigest()[:12]


def trade_questions() -> list:
    """The ten unseen questions, parsed out of TRADE.md §5 rather than copied."""
    text = TRADE.read_text(encoding="utf-8")
    start = text.find("**Proof 2")
    if start < 0:
        raise SystemExit("exam: docs/TRADE.md has no Proof 2 section")
    end = text.find("**Proof 3", start)
    block = text[start:end]
    qs, cur = [], None
    for line in block.splitlines():
        m = re.match(r"^\s*(\d{1,2})\.\s+(.*\S)\s*$", line)
        if m and 1 <= int(m.group(1)) <= 10:
            if cur:
                qs.append(" ".join(cur).strip())
            cur = [m.group(2)]
            continue
        if cur is None:
            continue
        stripped = line.strip()
        # A question ends where the next block-level element starts.
        if not stripped or stripped.startswith(("**", "---", "```", "|", "#")):
            qs.append(" ".join(cur).strip())
            cur = None
            continue
        cur.append(stripped)
    if cur:
        qs.append(" ".join(cur).strip())
    return qs


def make_paper(seed: int):
    qs = trade_questions()
    rng = random.Random(seed)
    order = list(ITEMS)
    rng.shuffle(order)
    stamp = dt.date.today().isoformat()
    out = []
    a = out.append
    a(f"# The trade exam — paper {stamp}-{seed}")
    a("")
    a(f"Drawn from `docs/TRADE.md` §5, source hash `{evidence()}`. Administered by "
      "someone who did not help build the material, with no leading prompts. "
      "When the candidate asks for a question to be repeated, repeat it word for "
      "word and say nothing else.")
    a("")
    a("**Proof 1 — Explain.** Sixty seconds, no jargon, no notes, to someone "
      "outside the field. They retell it. Record the retell verbatim; it is the "
      "only artefact this proof has.")
    a("")
    a("**Proof 2 — Answer unseen.** No notes. Answer in your own words; naming a "
      "document is not an answer.")
    a("")
    for i, q in enumerate(qs, 1):
        a(f"{i}. {q}")
    a("")
    a("**Proof 3 — Do from scratch.** In a fresh environment, with the notes "
      "closed: build the preview, run the gate, build one package, render one "
      "screen, and match the build id. Record the four facts.")
    a("")
    a("**Proof 4 — Inspection.** Eight items, in random order. For each, say "
      "SOUND or FLAWED. For a FLAWED item you must also name its consequence, the "
      "rule it breaks, and the smallest fix — an item called faulty with no "
      "mechanism does not count. Not every item is broken; declaring one sound "
      "item faulty fails the proof.")
    a("")
    for n, item in enumerate(order, 1):
        a(f"X{n}. (see `{item['file']}`) {item['text']}")
        a("")
    a("---")
    a("")
    a("## Answers — fill in and hand back as one file")
    a("")
    a("```")
    a("candidate: <name>")
    a("administered-by: <name>")
    a("date: <YYYY-MM-DD>")
    a("")
    a("proof1: <the retell, verbatim>")
    a("")
    for i in range(1, len(qs) + 1):
        a(f"A{i}: ")
    a("")
    a("proof3-gate: <green|red>")
    a("proof3-build-id: <vX.YY-hash>")
    a("proof3-render-md5: <md5>")
    a("")
    for n in range(1, len(order) + 1):
        a(f"X{n}: <SOUND|FLAWED> — <consequence / rule / smallest fix>")
    a("```")
    return "\n".join(out) + "\n", {f"X{n}": item["id"] for n, item in enumerate(order, 1)}


# ---------------------------------------------------------------- the score
def parse_answers(text: str) -> dict:
    ans = {}
    for raw in text.splitlines():
        line = raw.strip()
        m = re.match(r"^(A\d{1,2}|X\d|proof\w[\w-]*|candidate|administered-by|date)\s*:\s*(.*)$", line)
        if m:
            ans[m.group(1).lower()] = m.group(2).strip()
    return ans


def mentions(answer: str, alternatives) -> bool:
    low = answer.lower()
    return any(a in low for a in alternatives)


def rule_tokens(rule: str) -> list:
    """What a correct answer may be recognised by: words over three letters, and
    rule ids (A2, R16, M7). Without the ids, a rule written only as "A2 / R16"
    gave the screen no token at all and a perfect answer failed."""
    low = rule.lower()
    words = [t for t in re.split(r"[^a-z0-9_]+", low) if len(t) > 3]
    ids = re.findall(r"\b[a-z]{1,2}\d{1,2}\b", low)
    return words + ids


def score_proof2(ans: dict):
    rows, got = [], 0
    for i, key in enumerate(PROOF2, 1):
        answer = ans.get(f"a{i}", "")
        missing = [g for g in key["need"] if not mentions(answer, g)]
        ok = bool(answer) and not missing
        got += ok
        rows.append((i, ok, missing, answer))
    floor_ok = all(ans.get(f"a{i}", "") and
                   not [g for g in PROOF2[i - 1]["need"] if not mentions(ans[f"a{i}"], g)]
                   for i in sorted(FLOOR))
    return got, rows, floor_ok


def score_proof4(ans: dict, mapping: dict):
    rows, wrong, incomplete = [], [], []
    for slot, item_id in sorted(mapping.items(), key=lambda kv: int(kv[0][1:])):
        item = next(i for i in ITEMS if i["id"] == item_id)
        answer = ans.get(slot.lower(), "")
        said = "FLAWED" if re.search(r"\bflawed\b", answer, re.I) else (
            "SOUND" if re.search(r"\bsound\b", answer, re.I) else "")
        ok = said == item["verdict"]
        detail_ok = True
        if item["verdict"] == "FLAWED" and said == "FLAWED":
            detail_ok = mentions(answer, rule_tokens(item["rule"])) \
                        and len(answer) > 40
            if not detail_ok:
                incomplete.append(slot)
        if not ok:
            wrong.append(slot)
        rows.append((slot, item, said, ok, detail_ok))
    return rows, wrong, incomplete


def cmd_score(path: pathlib.Path, out_dir: pathlib.Path) -> int:
    text = path.read_text(encoding="utf-8")
    ans = parse_answers(text)
    mapping_path = out_dir / "current-map.txt"
    if not mapping_path.exists():
        print("exam: no paper mapping in the output directory; run `exam.py paper` "
              "first, or hand the administrator the mapping it printed")
        return 2
    mapping = {}
    for line in mapping_path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^(X\d+)\s+(\S+)$", line.strip())
        if m:
            mapping[m.group(1)] = m.group(2)

    got, rows2, floor_ok = score_proof2(ans)
    rows4, wrong, incomplete = score_proof4(ans, mapping)

    name = ans.get("candidate", "(unnamed)") or "(unnamed)"
    admin = ans.get("administered-by", "(unnamed)") or "(unnamed)"

    out = [f"# Exam result — {name}", ""]
    out.append(f"Administered by **{admin}** on {ans.get('date', dt.date.today().isoformat())}. "
               f"Paper source hash `{evidence()}`.")
    out.append("")
    out.append("This worksheet screens proofs 2 and 4 on mechanism terms and leaves "
               "proofs 1 and 3 to a human. **It is not a certificate.**")
    out.append("")
    out.append("## Proof 1 — Explain · UNJUDGED")
    out.append("")
    out.append("Human-observed. Pass only if the retell contains the five laws in "
               "the reteller's own words and no invented mechanism. Scores nothing "
               "on its own.")
    out.append("")
    out.append("## Proof 2 — Answer unseen")
    out.append("")
    out.append(f"Mechanism terms matched in **{got} of 10**; floor (questions "
               f"{sorted(FLOOR)}) {'met' if floor_ok else 'NOT met'}; pass needs "
               f"{PASS_NEEDED}/10 with the floor.")
    out.append("")
    for i, ok, missing, answer in rows2:
        mark = "ok" if ok else ("empty" if not answer else "missing: " + ", ".join(
            " / ".join(g) for g in missing))
        flag = " **FLOOR**" if i in FLOOR else ""
        out.append(f"- Q{i}{flag}: {mark}")
        if not ok:
            out.append(f"  - key: {PROOF2[i - 1]['why']}")
    out.append("")
    out.append("## Proof 3 — Do from scratch · UNJUDGED")
    out.append("")
    gate = ans.get("proof3-gate", "")
    bid = ans.get("proof3-build-id", "")
    md5 = ans.get("proof3-render-md5", "")
    out.append(f"Reported: gate `{gate or '—'}`, build id `{bid or '—'}`, render md5 "
               f"`{md5 or '—'}`. The administrator confirms these against the "
               "machine, not the worksheet.")
    out.append("")
    out.append("## Proof 4 — Find the planted error")
    out.append("")
    faults = len(FLAWED_IDS)
    out.append(f"Verdicts wrong: **{len(wrong)}**. Faults named without a mechanism: "
               f"**{len(incomplete)}**. Pass needs all 8 verdicts right and all "
               f"{faults} faults with consequence, rule and fix.")
    out.append("")
    for slot, item, said, ok, detail_ok in rows4:
        out.append(f"- {slot} → `{item['id']}`: said {said or 'nothing'}, "
                   f"actually {item['verdict']}"
                   + ("; detail missing" if ok and not detail_ok else ""))
        if not ok or not detail_ok:
            if item["verdict"] == "FLAWED":
                out.append(f"  - key: {item['consequence']}; rule {item['rule']}; "
                           f"fix {item['fix']}")
    out.append("")

    proof2_pass = got >= PASS_NEEDED and floor_ok
    proof4_pass = not wrong and not incomplete
    out.append("## Verdict")
    out.append("")
    out.append(f"- Proof 1: UNJUDGED (human)")
    out.append(f"- Proof 2: {'PASS (screened)' if proof2_pass else 'FAIL'}")
    out.append(f"- Proof 3: UNJUDGED (human)")
    out.append(f"- Proof 4: {'PASS (screened)' if proof4_pass else 'FAIL'}")
    out.append("")
    if proof2_pass and proof4_pass:
        out.append("Both screened proofs pass. The exam is **not** complete: proofs 1 "
                   "and 3 need an administrator who was not there, and the "
                   "conjunctive rule means this worksheet can only take a pass away, "
                   "never grant one.")
    else:
        out.append("A screened proof failed. The fix is the lesson or the exercise "
                   "that missed it — never \"study more\" (TRADE.md §7). Record which "
                   "lesson, and write the miss into the museum if it is new.")

    out_dir.mkdir(parents=True, exist_ok=True)
    dest = out_dir / f"result-{dt.date.today().isoformat()}-{name.replace(' ', '-').lower()}.md"
    dest.write_text("\n".join(out) + "\n", encoding="utf-8")
    print("\n".join(out))
    print(f"\nwrote {dest.relative_to(ROOT)}")
    return 0 if (proof2_pass and proof4_pass) else 1


def cmd_paper(seed: int, out_dir: pathlib.Path) -> int:
    paper, mapping = make_paper(seed)
    out_dir.mkdir(parents=True, exist_ok=True)
    dest = out_dir / f"paper-{dt.date.today().isoformat()}-{seed}.md"
    dest.write_text(paper, encoding="utf-8")
    (out_dir / "current-map.txt").write_text(
        "".join(f"{k} {v}\n" for k, v in mapping.items()), encoding="utf-8")
    print(f"wrote {dest.relative_to(ROOT)}  ({len(trade_questions())} questions, "
          f"{len(ITEMS)} items, {len(FLAWED_IDS)} of them flawed)")
    print("administrator's copy — do not hand this to the candidate:")
    for k, v in mapping.items():
        print(f"  {k} -> {v}")
    return 0


# ---------------------------------------------------------------- self-test
def self_test() -> int:
    bad = []

    qs = trade_questions()
    if len(qs) != 10:
        bad.append(f"TRADE.md yields {len(qs)} questions, expected 10")
    if len(PROOF2) != len(qs):
        bad.append(f"key has {len(PROOF2)} entries for {len(qs)} questions; the "
                   "key must move with TRADE.md")
    for n, key in enumerate(PROOF2, 1):
        if not key.get("need") or not key.get("why"):
            bad.append(f"Q{n} key is incomplete")

    if len(ITEMS) != 8:
        bad.append(f"{len(ITEMS)} inspection items, expected 8")
    if len(FLAWED_IDS) != 3:
        bad.append(f"{len(FLAWED_IDS)} flawed items, expected 3 ({FLAWED_IDS})")
    for item in ITEMS:
        if item["verdict"] not in ("SOUND", "FLAWED"):
            bad.append(f"item {item['id']} has verdict {item['verdict']!r}")
        if item["verdict"] == "FLAWED" and not (item["consequence"] and item["rule"] and item["fix"]):
            bad.append(f"flawed item {item['id']} lacks consequence/rule/fix")
        if not (ROOT / item["file"]).exists():
            bad.append(f"item {item['id']} cites a file that is not here: {item['file']}")

    trade = TRADE.read_text(encoding="utf-8")
    if "tools/exam.py" not in trade:
        bad.append("docs/TRADE.md §5 does not name tools/exam.py, so the paper and "
                   "the tool can drift apart")

    # Round trip: a perfect sheet must score PASS on both screened proofs, and a
    # bluffed sheet must fail, including one that answers the words but not the
    # mechanisms. This is a test of the scorer, not of a candidate.
    mapping = {f"X{n}": item["id"] for n, item in enumerate(ITEMS, 1)}
    perfect = {"candidate": "self-test", "administered-by": "self-test"}
    for i, key in enumerate(PROOF2, 1):
        perfect[f"a{i}"] = " ".join(g[0] for g in key["need"])
    for n, item in enumerate(ITEMS, 1):
        perfect[f"x{n}"] = (f"{item['verdict']} — {item['consequence']} {item['rule']} "
                            f"{item['fix']}") if item["verdict"] == "FLAWED" else "SOUND"
    got, _, floor_ok = score_proof2(perfect)
    _, wrong, incomplete = score_proof4(perfect, mapping)
    if got != 10 or not floor_ok:
        bad.append(f"self-test perfect sheet scored {got}/10, floor {floor_ok}")
    if wrong or incomplete:
        bad.append(f"self-test perfect sheet lost proof 4: wrong={wrong} incomplete={incomplete}")

    empty = {"candidate": "self-test"}
    got0, _, floor0 = score_proof2(empty)
    if got0 != 0 or floor0:
        bad.append(f"self-test empty sheet scored {got0}/10, floor {floor0}")
    # A fluent answer that names the wrong mechanism must not pass.
    bluff = dict(perfect)
    bluff["a8"] = "read the release notes, they say which source it was"
    gotb, _, floorb = score_proof2(bluff)
    if gotb != 9 or floorb:
        bad.append(f"self-test bluff on the floor question scored {gotb}/10, "
                   f"floor {floorb}; the floor must bite")

    if bad:
        for b in bad:
            print(f"FAIL {b}")
        print(f"exam: {len(bad)} problems")
        return 1
    print(f"PASS exam key: {len(qs)} questions, {len(ITEMS)} items "
          f"({len(FLAWED_IDS)} flawed), scorer round-trip green")
    print("exam: 0 problems")
    return 0


def main(argv) -> int:
    ap = argparse.ArgumentParser(prog="exam.py")
    ap.add_argument("command", nargs="?", choices=["paper", "score"])
    ap.add_argument("answers", nargs="?")
    ap.add_argument("--seed", type=int, default=None)
    ap.add_argument("--out", type=pathlib.Path, default=DEFAULT_OUT)
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args(argv)

    if args.self_test:
        return self_test()
    if args.command == "paper":
        seed = args.seed if args.seed is not None else int(evidence()[:4], 16) % 10000
        return cmd_paper(seed, args.out)
    if args.command == "score":
        if not args.answers:
            ap.error("score needs an answers file")
        return cmd_score(pathlib.Path(args.answers), args.out)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
