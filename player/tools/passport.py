#!/usr/bin/env python3
"""passport.py - the facts about a release that survive everyone who built it.

Written 2026-11-29 after the generational review (docs/GENERATIONS.md). The
question that produced it: in ten years, with no living memory of this project,
what could a stranger actually check? Not opinions, not a changelog - a package,
its hash, the build id burned into its binary, the source hash that build id
carries, and the toolchain that produced it.

    python3 tools/passport.py --emit 173     # write files/passport/v173.json
    python3 tools/passport.py --verify       # every passport still matches

Emit records what is true *now*: package size and MD5, the build id read back
out of eboot.bin, the source hash inside that id, the commit the tree was at, and
the compiler and Python versions that ran the build. Verify re-checks every
passport it can: a package that is present must still hash to its recorded MD5,
and a binary that is present must still carry its recorded build id.

An absent package is not a failure. Archives get pruned, checkouts are partial,
and a passport whose package is gone is still the record of what was shipped -
it reports `archive-only` and passes. What must never pass is a package that is
present and does not match: that is either corruption or a switched file, and
both are worth stopping a release for.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "files", "passport")
REQUIRED = ("version", "build_id", "source", "pkg", "bytes", "md5", "recorded")


def md5(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def build_id_from_eboot(path):
    data = open(path, "rb").read()
    m = re.findall(rb"v\d+\.\d+-[0-9a-f]{12}", data)
    return m[-1].decode() if m else None


def git_commit():
    try:
        return subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True,
            stderr=subprocess.DEVNULL).strip()
    except Exception:
        return None


def tool_version(cmd):
    try:
        out = subprocess.check_output(cmd, text=True, stderr=subprocess.STDOUT)
        return out.splitlines()[0].strip()
    except Exception:
        return None


def emit(version):
    pkg = os.path.join(ROOT, "Ultimate-Media-Player-v%d.pkg" % version)
    eboot = os.path.join(ROOT, "rebuild", "eboot.bin")
    if not os.path.exists(pkg):
        sys.exit("passport: no package at %s - copy it from the build first" % pkg)
    bid = build_id_from_eboot(eboot) if os.path.exists(eboot) else None
    if not bid:
        sys.exit("passport: cannot read a build id from %s" % eboot)
    doc = {
        "version": version,
        "build_id": bid,
        "source": bid.split("-", 1)[1] if "-" in bid else None,
        "pkg": os.path.basename(pkg),
        "bytes": os.path.getsize(pkg),
        "md5": md5(pkg),
        "recorded": datetime.datetime.now(datetime.timezone.utc)
                    .strftime("%Y-%m-%dT%H:%M:%SZ"),
        "commit": git_commit(),
        "toolchain": {
            "clang": tool_version(["clang", "--version"]),
            "python": sys.version.split()[0],
        },
        "note": ("The build id is read back out of eboot.bin; its suffix is the "
                 "source hash tools/buildstamp.py computes over the sources. The "
                 "package MD5 is not reproducible - create-gp4 and PkgTool stamp "
                 "timestamps - so the build id, not the MD5, is what proves the "
                 "source."),
    }
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, "v%d.json" % version)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=2)
        f.write("\n")
    print("passport: wrote %s  (%s, %s bytes, md5 %s)"
          % (os.path.relpath(path, ROOT), bid, doc["bytes"], doc["md5"][:12]))
    return 0


def verify():
    if not os.path.isdir(OUT):
        print("passport: no passports recorded yet, nothing to verify")
        return 0
    bad = 0
    files = sorted(n for n in os.listdir(OUT) if n.endswith(".json"))
    for name in files:
        path = os.path.join(OUT, name)
        try:
            doc = json.load(open(path, encoding="utf-8"))
        except ValueError as exc:
            print("FAIL  %s is not valid JSON: %s" % (name, exc))
            bad += 1
            continue
        missing = [k for k in REQUIRED if k not in doc]
        if missing:
            print("FAIL  %s is missing %s" % (name, ", ".join(missing)))
            bad += 1
            continue
        pkg = os.path.join(ROOT, doc["pkg"])
        if os.path.exists(pkg):
            got = md5(pkg)
            if got != doc["md5"]:
                print("FAIL  %s: %s hashes to %s, passport says %s"
                      % (name, doc["pkg"], got, doc["md5"]))
                bad += 1
                continue
            state = "package verified"
        else:
            state = "archive-only (package not in this checkout)"
        # Only the release currently in the Makefile can be checked against the
        # one binary in the tree. An older passport belongs to an archived
        # package whose binary was replaced by the next build; that is not a
        # mismatch, and calling it one would make every past release fail on
        # every rebuild.
        eboot = os.path.join(ROOT, "rebuild", "eboot.bin")
        current = None
        mk = os.path.join(ROOT, "rebuild", "Makefile")
        if os.path.exists(mk):
            m = re.search(r"^PKGVER\s*:=\s*(\d+)", open(mk, encoding="utf-8").read(), re.M)
            current = int(m.group(1)) if m else None
        if os.path.exists(eboot) and current is not None and doc["version"] == current:
            bid = build_id_from_eboot(eboot)
            if bid and bid == doc["build_id"]:
                state += ", binary matches"
            elif bid:
                print("FAIL  %s: eboot.bin carries %s, passport says %s"
                      % (name, bid, doc["build_id"]))
                bad += 1
                continue
        print("ok    %-8s v%-4s %-22s %s" % (name, doc["version"],
                                            doc["build_id"], state))
    print("passport: %d checked, %d failed" % (len(files), bad))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--emit", type=int, metavar="NNN")
    ap.add_argument("--verify", action="store_true")
    a = ap.parse_args()
    if a.emit:
        return emit(a.emit)
    if a.verify:
        return verify()
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
