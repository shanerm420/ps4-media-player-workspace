#!/usr/bin/env python3
"""fetch-types.py - grow docs/api-types.json from public typed headers.

Reads the emulator's HLE headers (shadPS4, GPL-2.0) over HTTPS, keeps every
`sce*` declaration written with a real parameter list, and merges them with the
curated entries already in docs/api-types.json (those keep their notes).

    python3 tools/fetch-types.py            # fetch, merge, write
    python3 tools/fetch-types.py --check    # report counts, write nothing

Why this source: it is public, it is in C, and its authors had the same problem
this repo has - 95% of the vendor headers are `void f()` - so they typed what
they implemented. A signature from here is a signature to TRY, not a fact about
firmware; the ledger is where the console's answer belongs.

No leaked Sony SDK material is read or written by this script.
"""

import json
import os
import re
import sys
import urllib.request

REPO = "shadps4-emu/shadPS4"
BRANCH = "main"
API = "https://api.github.com/repos/%s/git/trees/%s?recursive=1" % (REPO, BRANCH)
RAW = "https://raw.githubusercontent.com/%s/%s/" % (REPO, BRANCH)
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                   "docs", "api-types.json")
CACHE = os.path.expanduser("~/.cache/ps4-types")

DECL = re.compile(r"([A-Za-z_][\w:<>,\s\*&]*?)\s+PS4_SYSV_ABI\s+(sce\w+)\s*\(([^;]*?)\)\s*;",
                  re.S)


def get(url, binary=False):
    with urllib.request.urlopen(url, timeout=60) as r:
        data = r.read()
    return data if binary else data.decode("utf-8", "replace")


def header_list():
    tree = json.loads(get(API))
    return [x["path"] for x in tree["tree"]
            if x["path"].startswith("src/core/libraries/") and x["path"].endswith(".h")]


def signature(ret, args):
    ret = " ".join(ret.split())
    args = " ".join(args.split()) or "void"
    return "%s %s(%s)" % (ret, "%s", args)


def collect(paths):
    found = {}
    for i, path in enumerate(paths, 1):
        local = os.path.join(CACHE, path.replace("/", "__"))
        try:
            if os.path.exists(local):
                txt = open(local, encoding="utf-8", errors="replace").read()
            else:
                txt = get(RAW + path)
                os.makedirs(CACHE, exist_ok=True)
                with open(local, "w", encoding="utf-8") as f:
                    f.write(txt)
        except Exception as e:                                    # noqa: BLE001
            print("  skip %-50s %s" % (path, e))
            continue
        module = path.split("/")[3] if len(path.split("/")) > 3 else "?"
        for m in DECL.finditer(txt):
            ret, name, args = m.group(1), m.group(2), m.group(3)
            args = " ".join(args.split())
            # A declaration with no parameters is not more knowledge than the
            # vendor's own placeholder, so it only fills a gap, never a typed slot.
            prior = found.get(name)
            if prior and (prior["_typed"] or not args):
                continue
            found[name] = {
                "name": name,
                "signature": "%s %s(%s)" % (" ".join(ret.split()), name, args or "void"),
                "module": module,
                "source": RAW + path,
                "_typed": bool(args) and args != "void",
            }
        if i % 50 == 0:
            print("  %d/%d headers, %d names" % (i, len(paths), len(found)))
    return found


def main(argv):
    curated = {}
    if os.path.exists(OUT):
        with open(OUT, encoding="utf-8") as f:
            old = json.load(f)
        curated = {t["name"]: t for t in old.get("types", [])}
    print("fetching the header list ...")
    paths = header_list()
    print("%d headers" % len(paths))
    found = collect(paths)
    typed = sum(1 for v in found.values() if v["_typed"])
    print("%d sce names, %d with a real parameter list" % (len(found), typed))
    if "--check" in argv:
        return 0
    entries = []
    for name in sorted(found):
        e = found[name]
        if e["_typed"]:
            entries.append({"name": name, "signature": e["signature"],
                            "module": e["module"], "source": e["source"]})
    # Curated entries win: they carry the note and the primary source, and the
    # fetched duplicate would otherwise drop both.
    merged = dict((e["name"], e) for e in entries)
    for name, e in curated.items():
        merged[name] = e
    out = {
        "_note": ("Researched signatures for PS4 system functions. Collected from "
                  "public sources only - the shadPS4 emulator's HLE headers "
                  "(GPL-2.0), public PS4 homebrew projects, OpenOrbis headers and "
                  "ps4libdoc - each entry naming the URL it came from. No leaked "
                  "Sony SDK material. A signature here is what to TRY on a console; "
                  "the ledger records what the console said. Regenerate with "
                  "tools/fetch-types.py."),
        "_counts": {"entries": len(merged),
                    "from_shadps4": len(entries),
                    "curated": len(curated)},
        "types": [merged[n] for n in sorted(merged)],
    }
    with open(OUT, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=2)
        f.write("\n")
    print("wrote %s: %d entries (%d fetched, %d curated)"
          % (OUT, len(merged), len(entries), len(curated)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
