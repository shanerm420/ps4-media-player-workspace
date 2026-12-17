#!/usr/bin/env python3
"""mutate-selftest.py - do the linters still catch what they claim?

Thirteen faults are injected into a throwaway copy of the corpus, one at a time,
and the linter that is supposed to catch each one is run against it. A linter
that passes on broken input is worse than no linter, because every later green
run is a lie; the only way to know is to break the input on purpose.

The thirteenth guards `tools/aaa-bar.py --bank`: a sweep that costs more than the
recorded baseline must be refused, and refused without writing the rise in. A
bank that prints a refusal and raises the numbers anyway is the ratchet the rule
forbids, so that fault also checks the baseline is byte-identical afterwards.

    python3 tools/mutate-selftest.py            # table of ok/missed
    python3 tools/mutate-selftest.py -v         # also show what each run said

History: this lived at `_scratch/linttest/mutate.py` until 2026-11-27, when a
clean-out of the scratch trees deleted it and `make check` failed on a missing
file. It was a gate step living in a scratch folder, which is the same mistake
the status board made. It lives in `tools/` now, beside the checkers it tests.

Read-only with respect to the real tree: everything happens in a temp copy.
Exit 1 if any injected fault goes uncaught.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def archive_dir(root):
    """The archive folder, or the project's own files/ when there is none.

    Same decision as tools/check-manifest.py, tools/rule-index.py and
    tools/status.py, for the same reason: taking the parent directory without
    asking reads a directory that is not the project's in a repository checkout
    (found in a clean clone, 2026-12-02, where the copy had no HISTORY.md and the
    budget fault could not be injected at all).
    """
    parent = os.path.dirname(root)
    if os.path.exists(os.path.join(parent, "HISTORY.md")):
        return parent
    return os.path.join(root, "files")


FILES = archive_dir(ROOT)
# Faults whose anchor lives in the archive rather than in the tree. A copy
# without an archive cannot carry them, which is a missing fixture and not a
# missed check: it is reported as n/a with the reason, the way the MD5 fault is.
# The MD5 fault is separate: it needs a package, which an archive may lack too.
NEEDS_ARCHIVE = {"budget-exceeded", "measured-log-lost"}
ARCHIVE = os.path.exists(os.path.join(FILES, "HISTORY.md"))

MANIFEST = "MANIFEST.md"
AGENTS = "AGENTS.md"
KB = os.path.join("docs", "KNOWLEDGE-BASE.md")

# What the copy needs and what it does not. Packages go along because the MD5
# check skips itself entirely when the archive has no .pkg in it, and a skipped
# check cannot catch the fault this test injects.
SKIP_DIRS = {"_scratch", "build", ".git", "__pycache__", "design", "gputest"}
SKIP_EXT = (".png", ".jpg", ".bmp", ".ppm", ".o", ".oelf", ".elf", ".gp4")


def make_copy(dst):
    """A working copy of the corpus: rules, docs, tools, and a few packages."""
    player = os.path.join(dst, "files", "ps4-media-player")
    os.makedirs(player)

    def ignore(_dir, names):
        return [n for n in names
                if n in SKIP_DIRS or n.endswith(SKIP_EXT) or n == "STATUS.html"]

    for n in sorted(os.listdir(ROOT)):
        if n in SKIP_DIRS or n.endswith(SKIP_EXT):
            continue
        src, out = os.path.join(ROOT, n), os.path.join(player, n)
        if os.path.isdir(src):
            shutil.copytree(src, out, ignore=ignore)
        else:
            shutil.copy2(src, out)
    # The archive level: STATUS.html and HISTORY.md are part of the corpus (a
    # check reads each and a budget caps each), and one package, so the MD5 and
    # "newest package" checks actually run instead of skipping themselves. Only
    # the small files come along - the uploads and zips next to them do not.
    pkg_taken = False
    for n in sorted(os.listdir(FILES)):
        src = os.path.join(FILES, n)
        if not os.path.isfile(src) or os.path.getsize(src) >= 8 * 1024 * 1024:
            continue
        take = n.endswith((".md", ".html")) or n == "RULES.index"
        if n.endswith(".pkg") and not pkg_taken:
            take = pkg_taken = True
        if take:
            shutil.copy2(src, os.path.join(dst, "files", n))
    return player


def read(p):
    with open(p, encoding="utf-8") as f:
        return f.read()


def write(p, text):
    with open(p, "w", encoding="utf-8") as f:
        f.write(text)


def edit(p, fn):
    write(p, fn(read(p)))


def run(player, tool, args=()):
    r = subprocess.run([sys.executable, os.path.join("tools", tool)] + list(args),
                       cwd=player, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


# --- the faults ---------------------------------------------------------
# Each returns nothing; it edits the copy in place. The expectation is a check
# name (or a phrase from one of its failure messages) that must appear in the
# linter's output, because a linter can fail for the wrong reason.

def f_section_gap(p):
    edit(p + "/" + MANIFEST,
         lambda t: re.sub(r"^## 5\. .*$", "", t, count=1, flags=re.M))


def f_dup_rule_id(p):
    t = read(p + "/" + KB)
    row = re.search(r"^\| R1 \|.*$", t, re.M).group(0)
    write(p + "/" + KB, t.replace(row, row + "\n" + row, 1))


def f_dangling_ref(p):
    edit(p + "/" + MANIFEST, lambda t: t + "\nSee §99 for this.\n")


def f_md5_unknown(p):
    edit(p + "/" + MANIFEST,
         lambda t: t + "\nPackage MD5 `0123456789abcdef0123456789abcdef`.\n")


def f_ceiling_raise(p):
    # Enough lines to pass the ceiling from any file length: this mutant used to
    # add three, and on 2026-11-30 it stopped being caught because the rules file
    # had been compressed 17 lines below its ceiling. A mutant that depends on how
    # long the file happens to be tests the file, not the checker.
    t = read(p + "/" + AGENTS)
    m = re.search(r"(\d+)\s+lines\b", t)
    need = (int(m.group(1)) if m else 640) + 20
    edit(p + "/" + AGENTS, lambda s: s + "\nover the ceiling\n" * need)


def f_dup_bullet(p):
    t = read(p + "/" + AGENTS)
    b = next(l for l in t.split("\n") if l.startswith("- **") and len(l) > 40)
    write(p + "/" + AGENTS, t.replace(b, b + "\n" + b, 1))


def f_budget_exceeded(p):
    # HISTORY.md sits in the archive, one level above the player tree.
    edit(os.path.join(os.path.dirname(p), "HISTORY.md"),
         lambda t: t + "\n" + ("filler line\n" * 6000))


def f_uncited_figure(p):
    t = read(p + "/" + MANIFEST)
    fig = re.search(r"[0-9]+\.[0-9]+\s?(?:ms|fps|GB|MB|vsyncs?|%)", t).group(0)
    edit(p + "/" + AGENTS, lambda a: a + "\nThe budget was %s.\n" % fig)


def f_read_order_gone(p):
    edit(p + "/" + MANIFEST, lambda t: t.replace("**Read order:**", "", 1))


def _rule_row(t, rid, statement, status, evidence):
    row = "| %s | %s | %s | %s |" % (rid, statement, status, evidence)
    return re.sub(r"^\| %s \|.*$" % rid, row, t, count=1, flags=re.M)


def f_number_no_status(p):
    edit(p + "/" + KB,
         lambda t: _rule_row(t, "R2", "The frame budget is 16.7 ms.", "", ""))


def f_measured_no_evidence(p):
    edit(p + "/" + KB,
         lambda t: _rule_row(t, "R2", "Measured at 16.7 ms.", "measured", ""))


def f_measured_log_lost(p):
    edit(p + "/" + KB,
         lambda t: _rule_row(t, "R2", "Measured; see gpu-phantom.log.",
                             "measured", "gpu-phantom.log"))


def f_aaa_bank_raise(p):
    """Double every look's cost in the sweep, then ask the bank to record it.

    The rise goes into the sweep and not the baseline, so the fault is the one
    the rule names - a measured regression presented for banking - and the check
    that must fire is the refusal itself, not a band failure elsewhere.
    """
    edit(os.path.join(p, "files", "bench", "looks.txt"),
         lambda t: re.sub(r"\bms=([0-9.]+)",
                          lambda m: "ms=%.2f" % (float(m.group(1)) * 2.0), t))


FAULTS = [
    ("section-gap",          "check-manifest.py", f_section_gap,
     "sections numbered 1..N with no gaps"),
    ("dup-rule-id",          "check-manifest.py", f_dup_rule_id,
     "R rules unique"),
    ("dangling-ref",         "check-manifest.py", f_dangling_ref,
     "cross references exist"),
    ("md5-unknown-hash",     "check-manifest.py", f_md5_unknown,
     "every MD5 in the text matches"),
    ("ceiling-raise",        "check-manifest.py", f_ceiling_raise,
     "line ceiling"),
    ("dup-bullet",           "check-manifest.py", f_dup_bullet,
     "duplicated rule bullets"),
    ("budget-exceeded",      "check-manifest.py", f_budget_exceeded,
     "within its 96 KB budget"),
    ("uncited-figure",       "check-manifest.py", f_uncited_figure,
     "figures cite the section"),
    ("read-order-gone",      "check-manifest.py", f_read_order_gone,
     "states the read order"),
    ("number-no-status",     "rule-index.py", f_number_no_status,
     "quotes a number with no status word"),
    ("measured-no-evidence", "rule-index.py", f_measured_no_evidence,
     "claims measured but cites no log"),
    ("measured-log-lost",    "rule-index.py", f_measured_log_lost,
     "can be reached from this archive"),
    # args after the expectation, and one file that must not change: a refusal
    # that still writes is not a refusal.
    ("bank-refuses-rise",    "aaa-bar.py", f_aaa_bank_raise,
     "a bank may only lower a number", ["--bank"],
     os.path.join("files", "bench", "aaa-bar-baseline.txt")),
]


def main():
    verbose = "-v" in sys.argv
    caught, missed, skipped = [], [], []
    for entry in FAULTS:
        name, tool, fn, expect = entry[:4]
        args = entry[4] if len(entry) > 4 else ()
        watch = entry[5] if len(entry) > 5 else None
        with tempfile.TemporaryDirectory(prefix="mutate-") as tmp:
            player = make_copy(tmp)
            before = read(os.path.join(player, watch)) if watch else None
            has_pkg = any(n.endswith(".pkg") for n in os.listdir(FILES))
            skip_why = ""
            if name == "md5-unknown-hash" and not has_pkg:
                skip_why = "no .pkg in this copy's archive"
            elif name in NEEDS_ARCHIVE and not ARCHIVE:
                skip_why = "no archive beside this tree: the anchor is not here"
            if skip_why:
                skipped.append(name)
                print("n/a  %-20s %-16s %s" % (name, tool.replace(".py", ""), skip_why))
                continue
            try:
                fn(player)
            except Exception as exc:                    # noqa: BLE001
                print("BROKEN  %-20s could not inject: %s" % (name, exc))
                missed.append(name)
                continue
            code, out = run(player, tool, args)
            ok = code != 0 and expect in out
            wrote = bool(watch) and read(os.path.join(player, watch)) != before
            if wrote:
                ok = False
            # A linter that declares it skipped a rule in this copy cannot catch
            # that rule's fault. Counting that as a miss is a false failure, and
            # a gate that cries wolf is one people learn to ignore: the fault is
            # inapplicable here, not undetected. It is still required wherever
            # the rule actually runs.
            if not ok and name == "md5-unknown-hash" and not has_pkg:
                skipped.append(name)
                print("n/a  %-20s %-16s %s" %
                      (name, tool.replace(".py", ""),
                       "check-manifest skips MD5s when no .pkg is present"))
                continue
            (caught if ok else missed).append(name)
            why = ""
            if not ok:
                why = ("exit %d but %s was rewritten - a refusal that writes is "
                       "not a refusal" % (code, watch) if wrote
                       else "exit %d, expected %r" % (code, expect))
            print("%s %-20s %-16s %s" %
                  ("ok  " if ok else "MISS", name, tool.replace(".py", ""), why))
            if verbose or not ok:
                for line in out.split("\n"):
                    if line.startswith("FAIL"):
                        print("        " + line)
    total = len(FAULTS)
    if skipped:
        print("mutation self-test: %d/%d caught, %d not applicable here"
              % (len(caught), total, len(skipped)))
    else:
        print("mutation self-test: %d/%d caught" % (len(caught), total))
    if missed:
        print("missed: " + ", ".join(missed))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
