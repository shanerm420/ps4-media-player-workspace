#!/usr/bin/env python3
"""sdk-surface.py - what the installed PS4 sysroot can actually do.

One question, answered from files: for each module, how many functions the
linker will accept, how many of those declarations are typed, and how many are
`void name();` placeholders. A placeholder links and is silently wrong about
every argument and every return value, so "we can call it" and "we know what it
does" must not be the same sentence. This tool keeps them apart.

    python3 tools/sdk-surface.py              # every module, worst first
    python3 tools/sdk-surface.py --find X     # where is sceX, and is it typed?
    python3 tools/sdk-surface.py --doc        # the markdown table for the repo

Read-only. The sysroot comes from $OO_PS4_TOOLCHAIN, or the default the
Makefiles use. No network, no console: it describes the SDK, not the machine
the code will run on.
"""

import json
import os
import re
import subprocess
import sys

DEFAULT = os.path.expanduser("~/openorbis/PS4Toolchain")
ROOT = os.environ.get("OO_PS4_TOOLCHAIN") or DEFAULT
INC = os.path.join(ROOT, "include", "orbis")
LIB = os.path.join(ROOT, "lib")
# Signatures researched from public sources, kept beside the docs so the answer
# to "what does this take?" travels with the repo instead of with a browser tab.
TYPES = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                     "docs", "api-types.json")


def researched():
    """{name: entry} from docs/api-types.json, or {} when it is absent."""
    try:
        with open(TYPES, encoding="utf-8") as f:
            return {t["name"]: t for t in json.load(f)["types"]}
    except (OSError, ValueError, KeyError):
        return {}

# A declaration: anything ending in `);` that names a function. The leading
# group is deliberately loose - the headers use `int32_t`, `void`, structs and
# sometimes nothing at all (K&R style), and a strict parser loses the very
# lines this tool exists to count.
DECL = re.compile(r"^\s*(?!//)\s*(?:[A-Za-z_][\w\s\*]*?[\s\*])?([A-Za-z_]\w*)\s*\(([^;{)]*)\)\s*;", re.M)
# The placeholder form: void name();  or  void name(void);
PLACEHOLDER = re.compile(r"^\s*void\s+([A-Za-z_]\w*)\s*\(\s*(?:void\s*)?\)\s*;", re.M)


def module_of(header):
    return os.path.splitext(os.path.basename(header))[0]


def typed_decls(path):
    """(total, placeholders, [(name, is_typed)]) for one header."""
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            txt = f.read()
    except OSError:
        return 0, 0, []
    ph = {m.group(1) for m in PLACEHOLDER.finditer(txt)}
    out = []
    for m in DECL.finditer(txt):
        name = m.group(1)
        if name in ("if", "for", "while", "switch", "return", "sizeof"):
            continue
        out.append((name, name not in ph))
    return len(out), len(ph), out


def exports(stub):
    """Function symbols a stub offers the linker, or None if nm cannot read it."""
    try:
        r = subprocess.run(["nm", "-D", "--defined-only", stub],
                           capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.SubprocessError):
        return None
    if r.returncode != 0:
        return None
    return sum(1 for line in r.stdout.splitlines()
               if line.split() and line.split()[-1].startswith("sce"))


def scan():
    rows = []
    for header in sorted(os.listdir(INC)):
        if not header.endswith(".h"):
            continue
        mod = module_of(header)
        total, ph, decls = typed_decls(os.path.join(INC, header))
        if not total:
            continue
        stub = os.path.join(LIB, "libSce%s.so" % mod)
        rows.append({
            "module": mod,
            "total": total,
            "typed": total - ph,
            "placeholder": ph,
            "exports": exports(stub) if os.path.exists(stub) else None,
            "decls": decls,
        })
    return rows


def main(argv):
    if not os.path.isdir(INC):
        print("no sysroot at %s - run sh tools/bootstrap-toolchain.sh" % ROOT)
        return 2
    rows = scan()
    known = researched()
    if "--types" in argv:
        if not known:
            print("no researched signatures: docs/api-types.json is missing")
            return 1
        print("%d signatures researched from public sources" % len(known))
        for name in sorted(known):
            t = known[name]
            print("\n%-36s %s" % (name, t["signature"]))
            print("    %s" % t["source"])
        return 0
    if "--find" in argv:
        want = argv[argv.index("--find") + 1]
        for name, t in known.items():
            if want.lower() in name.lower():
                print("researched  %s" % t["signature"])
                print("            source: %s" % t["source"])
        hits = [(r["module"], typed) for r in rows for n, typed in r["decls"]
                if want.lower() in n.lower()]
        if not hits:
            print("%s: not declared in the sysroot - it cannot be compiled "
                  "against without declaring it yourself" % want)
            return 1
        for mod, typed in hits:
            print("%-28s %-40s %s" % (mod, want,
                                      "typed" if typed else
                                      "PLACEHOLDER void f(); - links, tells you nothing"))
        return 0
    if "--doc" in argv:
        print("| Module | Functions declared | Typed | Placeholders | Exports |")
        print("|---|---:|---:|---:|---:|")
        for r in sorted(rows, key=lambda r: (-r["placeholder"], r["module"])):
            print("| `%s` | %d | %d | %d | %s |" % (
                r["module"], r["total"], r["typed"], r["placeholder"],
                "-" if r["exports"] is None else r["exports"]))
        return 0
    worst = sum(r["placeholder"] for r in rows)
    total = sum(r["total"] for r in rows)
    print("sysroot %s" % ROOT)
    print("%d headers, %d declarations, %d of them placeholders (%.0f%%)"
          % (len(rows), total, worst, 100.0 * worst / total if total else 0))
    print()
    print("%-28s %7s %7s %8s %8s" % ("module", "decls", "typed", "voidf()", "exports"))
    for r in sorted(rows, key=lambda r: (-r["placeholder"], r["module"]))[:15]:
        print("%-28s %7d %7d %8d %8s" % (
            r["module"], r["total"], r["typed"], r["placeholder"],
            "-" if r["exports"] is None else r["exports"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
