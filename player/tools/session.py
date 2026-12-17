#!/usr/bin/env python3
"""session.py - the memory gate.

A context window is not memory, and a note is not evidence. This project keeps
three kinds of state, and each one is checked by something other than itself:

  docs/STATE.json    the values a gate can check: package, MD5, version, build
                     id, register counts, the console gap, the open items.
                     Written by hand, verified here.
  docs/PROGRESS.md   the prose a new session reads first. Its numbers must agree
                     with the tree, or this tool fails - a claim that cannot be
                     checked is not a claim, it is a hope.
  files/gates/       one receipt per gate per source hash: what was run, on
                     which code, with what result. A green with no receipt is a
                     memory, not a measurement.

Commands:

  start             the briefing: state, gate receipts, contradictions, the
                    open item and exactly what closes it. First command of a
                    session.
  check             the same verification without prose; exit 1 on any
                    contradiction. Wired into tools/status.py and three-green.
  prove NAME...     run a gate and record a receipt under the current source
                    hash. `prove all` runs the full set, slowest last.
  receipts          what is recorded, on which source.
  selftest          inject one fault per check and prove each check fires.

Why receipts: the package is not byte-reproducible (create-gp4 and PkgTool
stamp the clock), so an MD5 names a build, never a source. The source hash
compiled into the binary does name the source, and every check here is keyed by
it - so a green made before the last edit cannot be quoted for this code, and
the tool says so instead of trusting the sentence that remembers it.

Exit codes: 0 clean, 1 contradiction or failed gate, 2 the tool could not read
what it needs.
"""

import contextlib
import copy
import hashlib
import io
import json
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "tools")
STATE_PATH = os.path.join(ROOT, "docs", "STATE.json")
PROGRESS = os.path.join(ROOT, "docs", "PROGRESS.md")
LEDGER = os.path.join(ROOT, "docs", "LEDGER.md")
CSV = os.path.join(ROOT, "docs", "visualizers.csv")
RECEIPT_PATH = os.path.join(ROOT, "files", "gates", "RECEIPTS.json")
BUILD = os.path.join(ROOT, "rebuild")

# The gates a shipped package must carry a receipt for, and the command that
# makes one. Cheapest first so a broken tree fails in seconds, not minutes.
GATES = [
    ("pkg", ["python3", "tools/check-pkg.py", "."]),
    ("warnings", ["python3", "tools/check-warnings.py"]),
    ("visuals", ["python3", "tools/check-visuals.py"]),
    ("aaa", ["python3", "tools/aaa-bar.py"]),
    ("manifest", ["python3", "tools/check-manifest.py"]),
    ("drift", ["python3", "tools/gate-extra.py", "drift"]),
    ("scale", ["python3", "tools/gate-extra.py", "scale"]),
    ("guards", ["sh", "tools/prove-guards.sh", "960", "540"]),
]
GATE_MAP = dict(GATES)


# ---------------------------------------------------------------- small tools

def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def read_json(path, default=None):
    try:
        return json.loads(read(path))
    except (OSError, ValueError):
        return default


def md5_file(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def sha12(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        h.update(f.read())
    return h.hexdigest()[:12]


def norm_ver(text):
    """v138, 138, 1.38 and v1.38 all answer 1.38, so two files that spell the
    same version differently are not a false red."""
    s = str(text).strip().lstrip("vV")
    if "." in s:
        a, b = s.split(".", 1)
        return "%d.%02d" % (int(a), int(b))
    n = int(s)
    return "%d.%02d" % (n // 100, n % 100)


def tool_id(argv):
    """A receipt is only good for the gate that made it, so hash the gate's own
    file. Editing prove-guards.sh after it passed must invalidate its green -
    the workspace has been bitten by a gate that stopped checking years of
    rows without saying so."""
    for arg in argv:
        p = os.path.join(ROOT, arg)
        if arg.endswith((".py", ".sh")) and os.path.isfile(p):
            return sha12(p)
    return "?"


# ------------------------------------------------------------------- reading

def buildstamp_module():
    """The build's own source hash, imported rather than re-implemented. A
    second implementation is how check-pkg once called a package stale that its
    own build had just passed (2026-12-02)."""
    if TOOLS not in sys.path:
        sys.path.insert(0, TOOLS)
    with contextlib.redirect_stderr(io.StringIO()):
        import buildstamp
    return buildstamp


def current_source():
    return buildstamp_module().source_id(
        BUILD, (".", "../src", "../third_party"), ("Makefile",))


def makefile_version():
    txt = read(os.path.join(BUILD, "Makefile"))
    ver = re.search(r"^VERSION\s*:=\s*(\S+)", txt, re.M)
    pkg = re.search(r"^PKGVER\s*:=\s*(\d+)", txt, re.M)
    if not ver or not pkg:
        return None, None
    return ver.group(1), int(pkg.group(1))


def csv_counts():
    rows = 0
    rebuilt = 0
    reference = 0
    for line in read(CSV).splitlines():
        cells = [c.strip() for c in line.split(",")]
        if len(cells) < 3 or not cells[0].isdigit():
            continue
        rows += 1
        if cells[2] == "rebuilt":
            rebuilt += 1
        elif cells[2] == "reference":
            reference += 1
    return rows, rebuilt, reference


PROGRESS_PATTERNS = [
    ("package", r"`(files/Ultimate-Media-Player-v\d+\.pkg)`"),
    ("md5", r"MD5 `([0-9a-f]{32})`"),
    ("build_id", r"build id `(v[0-9][0-9.]*-[0-9a-f]+)`"),
    # The period inside the bold is PROGRESS's punctuation, not a value.
    ("register", r"\*\*(\d+) of (\d+) looks `rebuilt`\.?\*\*"),
    ("console", r"Last console-verified player is \*\*v(\d+)\s*\((\d{4}-\d{2}-\d{2})\)"),
]


def progress_claims():
    """Every number PROGRESS.md states about the build. Missing is a failure,
    not a skip: a claim quietly deleted is a claim nobody checks any more."""
    text = read(PROGRESS)
    out = {}
    for key, pattern in PROGRESS_PATTERNS:
        m = re.search(pattern, text)
        if not m:
            continue
        if key == "register":
            out["looks"], out["looks_rebuilt"] = int(m.group(2)), int(m.group(1))
        elif key == "console":
            out["console_version"] = norm_ver(m.group(1))
            out["console_date"] = m.group(2)
        else:
            out[key] = m.group(1)
    return out


def eboot_ids():
    """Build id found in each eboot copy that exists, keyed by relative path."""
    ids = {}
    for rel in ("eboot.bin", os.path.join("rebuild", "eboot.bin")):
        path = os.path.join(ROOT, rel)
        if not os.path.isfile(path):
            continue
        blob = open(path, "rb").read()
        m = re.search(rb"v[0-9][0-9.]*-[0-9a-f]{12}", blob)
        ids[rel] = m.group(0).decode() if m else ""
    return ids


def ledger_has(build_id, version):
    head = read(LEDGER)[:200000]
    return build_id in head and version in head


def last_ledger_rows(n=2):
    rows = []
    for line in read(LEDGER).splitlines():
        if not line.startswith("| 20") or line.startswith("| Date"):
            continue
        cells = [c.strip() for c in line.strip("|").split("|")]
        if len(cells) >= 2:
            rows.append((cells[0], cells[1].replace("**", "")[:96]))
        if len(rows) >= n:
            break
    return rows


def load_receipts():
    data = read_json(RECEIPT_PATH, None) or {}
    data.setdefault("schema", 1)
    data.setdefault("receipts", {})
    return data


def save_receipts(data):
    os.makedirs(os.path.dirname(RECEIPT_PATH), exist_ok=True)
    # Keep the last six sources: the working tree, the shipped build and a
    # short history - enough to explain a stale green, not a growing log.
    srcs = sorted(data["receipts"], key=lambda s: data["receipts"][s].get("_at", ""))
    for old in srcs[:-6]:
        del data["receipts"][old]
    tmp = RECEIPT_PATH + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write("\n")
    os.replace(tmp, RECEIPT_PATH)


# ------------------------------------------------------------------ gathering

def gather():
    """Everything the checks need, as plain data, so the selftest can corrupt a
    copy and prove each check still fires."""
    state = read_json(STATE_PATH, None)
    mver, pkgver = makefile_version()
    looks, rebuilt, reference = csv_counts()
    facts = {
        "state": state,
        "makefile_version": mver,
        "pkgver": pkgver,
        "source_id": current_source(),
        "csv": {"looks": looks, "rebuilt": rebuilt, "reference": reference},
        "progress": progress_claims(),
        "eboots": eboot_ids(),
        "receipts": load_receipts()["receipts"],
        "tool_ids": {name: tool_id(argv) for name, argv in GATES},
        "ledger_ok": False,
        "package": None,
        "package_exists": False,
        "md5": None,
    }
    shipped = (state or {}).get("shipped") or {}
    pkg = shipped.get("package")
    if pkg:
        facts["package"] = pkg
        path = os.path.join(ROOT, pkg)
        facts["package_exists"] = os.path.isfile(path)
        if facts["package_exists"]:
            facts["md5"] = md5_file(path)
    if shipped.get("build_id") and shipped.get("version"):
        facts["ledger_ok"] = ledger_has(shipped["build_id"], shipped["version"])
    return facts


# ------------------------------------------------------------------- judging

def evaluate(f):
    """One finding per rule. Each carries the diagnosis, because a red line
    that does not say what it means is another thing to remember."""
    out = []

    def ck(cid, ok, detail, fix):
        out.append({"id": cid, "ok": bool(ok), "detail": detail, "fix": fix})

    st = f.get("state")
    if not isinstance(st, dict):
        ck("state", False, "docs/STATE.json is missing or is not an object",
           "restore it; without it there is no state to verify, only a memory")
        return out

    shipped = st.get("shipped") or {}
    working = st.get("working")
    need = ("package", "md5", "version", "build_id", "source_id")
    missing = [k for k in need if not shipped.get(k)]
    ck("state", not missing,
       "docs/STATE.json shipped block names " + ", ".join(need) if not missing
       else "docs/STATE.json shipped block is missing: " + ", ".join(missing),
       "fill the block from `python3 tools/session.py start`'s computed values")

    ck("package-exists", f["package_exists"],
       "%s present" % f["package"] if f["package_exists"]
       else "%s is not on disk" % f["package"],
       "the archive is the rollback; restore it from the backup before quoting it")

    ck("package-md5", f["package_exists"] and f["md5"] == shipped.get("md5"),
       "MD5 %s" % f["md5"] if f["md5"] == shipped.get("md5")
       else "STATE says %s, the file is %s" % (shipped.get("md5"), f["md5"]),
       "the file wins: re-hash it and correct STATE.json, never the other way")

    # A version bump with no package yet is legitimate work; it is only
    # legitimate when the working block declares it, so the last package's
    # numbers are never quoted for this code by accident.
    declared = bool(working) and working.get("version") == f["makefile_version"]
    same = f["makefile_version"] == shipped.get("version")
    ck("version", same or declared,
       "Makefile %s = shipped %s" % (f["makefile_version"], shipped.get("version"))
       if same else
       "Makefile says %s, the last package is %s, and no working block declares %s"
       % (f["makefile_version"], shipped.get("version"), f["makefile_version"]),
       "either build and record the package, or set `working` in docs/STATE.json "
       "to {version, source_id, goal, started} so the tree is honestly mid-round")

    want = "v%s-%s" % (shipped.get("version"), shipped.get("source_id"))
    ck("build-id", shipped.get("build_id") == want,
       "%s" % want if shipped.get("build_id") == want
       else "STATE says %s, its own version+source give %s"
       % (shipped.get("build_id"), want),
       "the build id is a fact the binary carries; copy it from `check-pkg`'s line")

    allowed = {shipped.get("source_id")}
    if working:
        allowed.add(working.get("source_id"))
    ck("tree", f["source_id"] in allowed,
       "source %s%s" % (f["source_id"], " (shipped)" if f["source_id"] == shipped.get("source_id")
                        else " (working)") if f["source_id"] in allowed
       else "tree is %s; shipped %s; working %s"
       % (f["source_id"], shipped.get("source_id"),
          (working or {}).get("source_id", "none")),
       "the tree changed and the state did not: build the package that carries "
       "this source, or declare it as working. Until then every gate green on "
       "the last package is about other code")

    ck("working", not (working and working.get("version") == shipped.get("version")),
       "no working block" if not working else "working: %s %s"
       % (working.get("version"), working.get("source_id")),
       "a working block that names the shipped version is a leftover; remove it")

    bad = [rel for rel, bid in f["eboots"].items()
           if bid not in (shipped.get("build_id"), (working or {}).get("build_id"))]
    ck("eboot", bool(f["eboots"]) and not bad,
       ", ".join("%s %s" % (rel, bid) for rel, bid in f["eboots"].items())
       if f["eboots"] and not bad else
       ("no eboot.bin to read" if not f["eboots"]
        else "stale artefact: " + ", ".join(bad)),
       "copy the built eboot.bin and pkg.gp4 to the root again; the root gate "
       "reads those, and a root copy from an older build is how a package "
       "passes 27/27 while the tree it claims has moved")

    pr = f["progress"]
    checks = [
        ("package", "package name", pr.get("package"), shipped.get("package")),
        ("md5", "MD5", pr.get("md5"), shipped.get("md5")),
        ("build_id", "build id", pr.get("build_id"), shipped.get("build_id")),
    ]
    wrong = [("%s: PROGRESS says %s, STATE says %s" % (label, a, b))
             for _k, label, a, b in checks if a != b]
    ck("progress", not wrong,
       "PROGRESS agrees on package, MD5 and build id" if not wrong else
       "; ".join(wrong),
       "PROGRESS is what a new session believes first; correct it in the same "
       "turn as the build, or the first thing the next session reads is false")

    looks, rebuilt = f["csv"]["looks"], f["csv"]["rebuilt"]
    reg = st.get("register") or {}
    ck("register",
       reg.get("looks") == looks and reg.get("rebuilt") == rebuilt
       and pr.get("looks") == looks and pr.get("looks_rebuilt") == rebuilt,
       "register %d looks / %d rebuilt, STATE %s/%s, PROGRESS %s/%s"
       % (looks, rebuilt, reg.get("looks"), reg.get("rebuilt"),
          pr.get("looks"), pr.get("looks_rebuilt")),
       "docs/visualizers.csv is the register; count it, do not remember it")

    console = st.get("console") or {}
    cver = norm_ver(console.get("last_verified_version", "0"))
    ck("console", cver == pr.get("console_version"),
       "console last verified v%s on %s" % (cver, console.get("date"))
       if cver == pr.get("console_version") else
       "STATE says v%s, PROGRESS says v%s"
       % (cver, pr.get("console_version")),
       "the console line is the one claim nobody can re-measure here; it must "
       "be identical in both files or neither is trustworthy")

    open_items = st.get("open") or []
    console_open = any(i.get("gate") == "console" for i in open_items)
    gap = cver != norm_ver(shipped.get("version"))
    ck("console-open", gap == console_open,
       "console gap written down as %d open item(s)" % sum(
           1 for i in open_items if i.get("gate") == "console")
       if gap == console_open else
       ("the console has not run this version and no open item says so"
        if gap else "the console has run this version, but an open item still "
        "claims it has not"),
       "the gap is the only thing that cannot be closed in this workspace; if "
       "it is not the first line of `start`, it is the thing that gets forgotten")

    broken = [i.get("id", "?") for i in open_items
              if not all(i.get(k) for k in ("id", "gate", "needs", "text", "next", "accept"))]
    ck("open", not broken,
       "%d open item(s), each with a next step and an acceptance test"
       % len(open_items) if not broken
       else "open item(s) %s are missing next/accept" % ", ".join(broken),
       "an open item without `next` and `accept` is a mood, not a plan")

    ruled = st.get("ruled_out") or []
    hollow = [r.get("what", "?") for r in ruled if not (r.get("what") and r.get("why"))]
    ck("ruled", not hollow,
       "%d ruled-out attempts, each with its measured reason" % len(ruled)
       if not hollow else "no reason recorded for: " + "; ".join(hollow),
       "a rejected idea with no measurement beside it comes back as a fresh one; "
       "write the number that killed it")

    src = shipped.get("source_id")
    rec = (f["receipts"].get(src) or {})
    missing_g = [n for n, _a in GATES if n not in rec]
    failed = [n for n in rec if n in GATE_MAP and rec[n].get("exit")]
    changed = [n for n in rec if n in GATE_MAP
               and rec[n].get("tool_id") != f["tool_ids"].get(n)]
    ck("receipts", not missing_g and not failed and not changed,
       "%d/%d gates recorded at %s" % (len(GATES) - len(missing_g), len(GATES), src)
       if not (missing_g or failed or changed) else
       "; ".join(x for x in [
           "missing " + ", ".join(missing_g) if missing_g else "",
           "failed " + ", ".join(failed) if failed else "",
           "gate changed since it passed: " + ", ".join(changed) if changed else "",
       ] if x),
       "run `python3 tools/session.py prove all` - a green that is remembered "
       "rather than receipted is the exact failure this file exists to stop")

    ck("ledger", f["ledger_ok"],
       "the ledger names %s" % shipped.get("build_id") if f["ledger_ok"]
       else "no ledger row names %s" % shipped.get("build_id"),
       "G13: the attempt is written in the turn it happens, or it did not happen")

    return out


# ------------------------------------------------------------------- printing

GREEN = "\033[32m"
RED = "\033[31m"
DIM = "\033[2m"
OFF = "\033[0m"


def paint(text, color, stream=None):
    stream = stream or sys.stdout
    if stream.isatty():
        return color + text + OFF
    return text


def gate_rows(f):
    shipped = (f.get("state") or {}).get("shipped") or {}
    rec = f["receipts"].get(shipped.get("source_id")) or {}
    rows = []
    for name, _argv in GATES:
        r = rec.get(name)
        if not r:
            rows.append((name, "MISSING", ""))
        elif r.get("exit"):
            rows.append((name, "FAILED", r.get("at", "")))
        elif r.get("tool_id") != f["tool_ids"].get(name):
            rows.append((name, "STALE-TOOL", r.get("at", "")))
        else:
            rows.append((name, "OK", r.get("at", "")))
    return rows


def cmd_start(_args):
    f = gather()
    findings = evaluate(f)
    st = f.get("state") or {}
    shipped = st.get("shipped") or {}
    working = st.get("working") or {}
    bad = [x for x in findings if not x["ok"]]

    print("== the state the tree can prove ==")
    print("shipped   v%s  %s" % (shipped.get("version", "?"), shipped.get("package", "?")))
    print("          MD5 %s  build %s" % (shipped.get("md5", "?"),
                                          shipped.get("build_id", "?")))
    if working:
        print("working   v%s  source %s  (%s)" % (
            working.get("version", "?"), working.get("source_id", "?"),
            working.get("goal", "no goal written")))
    if f["source_id"] == shipped.get("source_id"):
        print("tree      source %s  = the shipped build" % f["source_id"])
    elif working and f["source_id"] == working.get("source_id"):
        print("tree      source %s  = the working tree, ahead of the package"
              % f["source_id"])
    else:
        print("tree      source %s  ! neither the package nor the working block"
              % f["source_id"])

    looks, rebuilt, reference = (f["csv"][k] for k in ("looks", "rebuilt", "reference"))
    print("register  %d looks: %d rebuilt, %d reference" % (looks, rebuilt, reference))

    con = st.get("console") or {}
    gap = norm_ver(con.get("last_verified_version", "0")) != norm_ver(
        shipped.get("version", "0"))
    print("console   last verified v%s on %s (%s)%s" % (
        con.get("last_verified_version", "?"), con.get("date", "?"),
        con.get("scope", "scope unstated"),
        "  <- the package has not run there" if gap else ""))

    rows = gate_rows(f)
    ok_n = sum(1 for _n, s, _a in rows if s == "OK")
    print("gates     %d/%d receipts at %s" % (ok_n, len(rows), shipped.get("source_id", "?")))
    line = ""
    for name, status, _at in rows:
        cell = "%-9s %-10s" % (name, status)
        line += cell
        if len(line) > 60:
            print("          " + line.rstrip())
            line = ""
    if line:
        print("          " + line.rstrip())

    for _date, text in last_ledger_rows(2):
        print("ledger    %s  %s" % (_date, text))

    ruled = st.get("ruled_out") or []
    if ruled:
        print("ruled out %d measured dead ends (do not re-try these as new ideas)"
              % len(ruled))
        for r in ruled:
            print("  %s  %s - %s" % (r.get("date", "?"), r.get("what", "?")[:62],
                                      r.get("why", "no reason recorded")[:96]))

    open_items = st.get("open") or []
    if open_items:
        print("open")
        for item in open_items:
            print("  %s %s [%s]  %s" % (item.get("id", "?"), item.get("gate", "?"),
                                         item.get("needs", "?"),
                                         item.get("text", "")))
            print("     next    %s" % item.get("next", ""))
            print("     accept  %s" % item.get("accept", ""))

    print()
    if bad:
        print("contradictions: %d" % len(bad))
        for x in bad:
            print("  " + paint("FAIL %s" % x["id"], RED) + "  " + x["detail"])
            print("       -> " + x["fix"])
        print()
        print("verdict   the memory and the tree disagree; the tree is right")
        return 1
    print("verdict   %d checks, 0 contradictions - the memory and the tree agree"
          % len(findings))
    return 0


def cmd_check(args):
    f = gather()
    findings = evaluate(f)
    bad = [x for x in findings if not x["ok"]]
    quiet = "--quiet" in args
    if quiet:
        if bad:
            print("session: %d contradiction(s) - run tools/session.py start"
                  % len(bad))
            return 1
        print("session: ok")
        return 0
    for x in findings:
        if x["ok"]:
            print("[OK]   %-14s %s" % (x["id"], x["detail"]))
        else:
            print("[FAIL] %-14s %s" % (x["id"], x["detail"]))
            print("       -> " + x["fix"])
    print("\nsession: %d checks, %d contradiction(s)"
          % (len(findings), len(bad)))
    return 1 if bad else 0


def cmd_prove(args):
    names = args or []
    if not names:
        print("prove: name a gate, or `all`: " + ", ".join(n for n, _a in GATES))
        return 2
    if names == ["all"]:
        names = [n for n, _a in GATES]
    unknown = [n for n in names if n not in GATE_MAP]
    if unknown:
        print("prove: unknown gate(s): " + ", ".join(unknown))
        return 2

    src = current_source()
    data = load_receipts()
    slot = data["receipts"].setdefault(src, {})
    slot["_at"] = utcnow()
    ok_all = True
    print("source %s" % src)
    for name in names:
        argv = GATE_MAP[name]
        t0 = time.time()
        try:
            p = subprocess.run(argv, cwd=ROOT, capture_output=True, text=True,
                               timeout=1800)
            code, out, err = p.returncode, p.stdout, p.stderr
        except subprocess.TimeoutExpired:
            code, out, err = 124, "", "timed out after 1800s"
        secs = time.time() - t0
        # stdout carries the verdict, stderr the diagnostics: keep them
        # separate, or the receipt's tail is a harmless note instead of the
        # line that says 27/27 and 22 looks / 0 differ.
        lines = [ln for ln in out.strip().splitlines() if ln.strip()]
        errs = [ln for ln in err.strip().splitlines() if ln.strip()]
        tail = "\n".join(lines[-12:])
        if errs:
            tail += "\n[stderr]\n" + "\n".join(errs[-8:])
        verdict = lines[-1] if lines else (errs[-1] if errs else "no output")
        slot[name] = {
            "command": " ".join(argv),
            "exit": code,
            "source_id": src,
            "tool_id": tool_id(argv),
            "at": utcnow(),
            "seconds": round(secs, 1),
            "tail": tail,
        }
        save_receipts(data)
        print("%-9s %-4s %7.1fs  %s" % (name, "OK" if code == 0 else "FAIL", secs,
                                         verdict))
        if code:
            print("\n".join("    " + ln for ln in tail.splitlines()[-14:]))
            ok_all = False
    print("\nprove: %d/%d gates green at %s" % (
        sum(1 for n in names if slot.get(n, {}).get("exit") == 0), len(names), src))
    return 0 if ok_all else 1


def cmd_receipts(_args):
    data = load_receipts()
    if not data["receipts"]:
        print("no receipts yet - run `python3 tools/session.py prove all`")
        return 0
    for src, gates in sorted(data["receipts"].items(),
                             key=lambda kv: kv[1].get("_at", ""), reverse=True):
        print("source %s  (%s)" % (src, gates.get("_at", "no date")))
        for name, _argv in GATES:
            r = gates.get(name)
            if r:
                print("  %-9s %-4s %6.1fs  %s  %s" % (
                    name, "OK" if not r["exit"] else "FAIL", r.get("seconds", 0),
                    r.get("at", ""), r.get("command", "")))
        print()
    return 0


def sample_facts():
    """A state that is green by construction.

    The selftest must test the checks, not the workspace: a self-test that only
    runs when the real state is already green cannot run in `make check` during
    a round, which is exactly when someone is about to trust it. Every field
    evaluate() reads is present and consistent here; each case below breaks
    exactly one of them.
    """
    src = "0123456789ab"
    build = "v9.99-" + src
    digest = "a" * 32
    tools_ = {name: "f" * 12 for name, _argv in GATES}
    rec = {name: {"exit": 0, "tool_id": tools_[name], "source_id": src,
                  "at": "2026-01-01T00:00:00Z", "seconds": 1.0}
           for name, _argv in GATES}
    return {
        "state": {
            "schema": 1,
            "shipped": {"package": "files/Ultimate-Media-Player-v999.pkg",
                        "md5": digest, "version": "9.99",
                        "build_id": build, "source_id": src},
            "working": None,
            "console": {"last_verified_version": "1.38",
                        "date": "2026-11-25", "scope": "home screen only"},
            "register": {"looks": 22, "rebuilt": 20, "reference": 2},
            "ruled_out": [{"what": "a measured dead end", "why": "it measured worse"}],
            "open": [{"id": "C1", "gate": "console", "needs": "owner",
                      "text": "the package has not run there",
                      "next": "install it", "accept": "a log"}],
        },
        "makefile_version": "9.99",
        "pkgver": 999,
        "source_id": src,
        "csv": {"looks": 22, "rebuilt": 20, "reference": 2},
        "progress": {"package": "files/Ultimate-Media-Player-v999.pkg",
                     "md5": digest, "build_id": build, "looks": 22,
                     "looks_rebuilt": 20, "console_version": "1.38",
                     "console_date": "2026-11-25"},
        "eboots": {"eboot.bin": build, "rebuild/eboot.bin": build},
        "receipts": {src: rec},
        "tool_ids": tools_,
        "ledger_ok": True,
        "package": "files/Ultimate-Media-Player-v999.pkg",
        "package_exists": True,
        "md5": digest,
    }


def cmd_selftest(_args):
    """A gate that cannot fail is not a gate. Every check is fired on purpose."""
    f = sample_facts()
    base = evaluate(f)
    red = [x["id"] for x in base if not x["ok"]]
    if red:
        print("selftest: the sample state is red (%s) - the checker is wrong"
              % ", ".join(red))
        return 2

    cases = []

    def case(cid, mutate, why):
        cases.append((cid, mutate, why))

    case("state", lambda g: g.__setitem__("state", None),
         "a STATE.json that cannot be read at all")
    case("package-md5", lambda g: g.__setitem__("md5", "0" * 32),
         "a package replaced after it was recorded")
    case("package-exists", lambda g: g.__setitem__("package_exists", False),
         "an archive deleted while still quoted")
    case("version", lambda g: g.__setitem__("makefile_version", "9.98"),
         "a version bump nobody finished")
    case("build-id", lambda g: g["state"]["shipped"].__setitem__("build_id", "v9.99-deadbeef0000"),
         "a build id that does not name its own source")
    case("tree", lambda g: g.__setitem__("source_id", "000000000000"),
         "code edited after the package was built, with nothing saying so")
    case("eboot", lambda g: g["eboots"].__setitem__("eboot.bin", "v1.00-000000000000"),
         "a root eboot left behind by an older build")
    case("progress", lambda g: g["progress"].__setitem__("md5", "0" * 32),
         "PROGRESS naming a package the archive does not have")
    case("register", lambda g: g["csv"].__setitem__("rebuilt", 19),
         "a look un-registered by a later edit")
    case("console", lambda g: g["state"]["console"].__setitem__("last_verified_version", "1.39"),
         "the console line edited in one file only")
    case("console-open", lambda g: g["state"].__setitem__("open", []),
         "the one thing left to do, forgotten")
    case("open", lambda g: g["state"]["open"][0].pop("accept", None),
         "an open item with no way to close it")
    case("receipts", lambda g: g["receipts"][g["state"]["shipped"]["source_id"]][
        "pkg"].__setitem__("exit", 1),
         "a gate that failed and was remembered as green")
    case("ledger", lambda g: g.__setitem__("ledger_ok", False),
         "a build with no row in the ledger")
    case("working", lambda g: g["state"].__setitem__(
        "working", {"version": "9.99", "source_id": "0123456789ab"}),
         "a working block left behind on the shipped version")
    case("ruled", lambda g: g["state"]["ruled_out"][0].pop("why", None),
         "a rejected idea with no number beside it")

    missed = []
    for cid, mutate, why in cases:
        g = copy.deepcopy(f)
        mutate(g)
        failed = {x["id"] for x in evaluate(g) if not x["ok"]}
        if cid not in failed:
            missed.append((cid, why, sorted(failed)))
    if missed:
        for cid, why, failed in missed:
            print("MISSED %-14s %s (fired: %s)" % (cid, why, ", ".join(failed) or "none"))
        print("selftest: %d/%d checks proved" % (len(cases) - len(missed), len(cases)))
        return 1
    print("selftest: %d/%d checks proved - each one fires on its own fault"
          % (len(cases), len(cases)))
    return 0


def utcnow():
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


USAGE = """session.py - the memory gate

  start               the briefing: state, receipts, contradictions, next step
  check [--quiet]     machine verdict; exit 1 on any contradiction
  prove NAME...|all   run gate(s) and record a receipt on this source hash
  receipts            what is recorded, on which source
  selftest            prove every check can fail
"""


def main(argv):
    if len(argv) < 2 or argv[1] in ("-h", "--help", "help"):
        print(USAGE)
        return 0 if len(argv) > 1 else 2
    cmd, args = argv[1], argv[2:]
    table = {
        "start": cmd_start,
        "check": cmd_check,
        "prove": cmd_prove,
        "receipts": cmd_receipts,
        "selftest": cmd_selftest,
    }
    if cmd not in table:
        print(USAGE)
        return 2
    return table[cmd](args)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
