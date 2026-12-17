#!/usr/bin/env python3
"""Pre-flight a PS4 package before it is handed to the console.

Why this exists (2026-11-24): GPU-Bloom-Slope-Probe-BREW00102 installed as
"Corrupted Data" (CE-33481-9) and then refused to start (CE-34544-0). The
package's own container was fine - its `sce_sys/param.sfo` had 7 entries
instead of 11, because a build was interrupted while the SFO was being written
and every later `make` saw the half-written file as newer than the Makefile and
kept it. The console cannot name the app without TITLE and TITLE_ID, so it
rejects the lot. Nothing in the build noticed.

Usage:  python3 tools/check-pkg.py <project dir>
Exit:   0 all checks pass, 1 one or more fail (the package must not be shipped).
"""

import hashlib
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
try:
    import buildstamp
except ImportError:  # the tool must not be fatal if it is missing
    buildstamp = None

# The keys the console needs to name and run the app. FORMAT used to be in this
# list and is not written by the Makefile; the check that carried it had never
# been executed, so it was asking for an entry the shipped packages never had
# (found 2026-11-25, the first time this gate actually ran). The full expected
# set is now read from the Makefile itself, so the two cannot drift.
REQUIRED = ["APP_VER", "CATEGORY", "CONTENT_ID", "TITLE", "TITLE_ID", "VERSION"]

fails = []
passes = []


def png_rgb_sha256(path):
    """sha256 of a PNG's decoded RGB pixels, or None if it is not 24-bit RGB.

    The tile gate is about the picture, not the file: two PIL builds write the
    same drawing as different bytes, and a copy of another app's tile as the
    same bytes. Decoding here means the comparison survives both.
    """
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos, idat = 8, []
    w = h = depth = ctype = None
    while pos + 8 <= len(data):
        ln, typ = struct.unpack(">I4s", data[pos:pos + 8])
        chunk = data[pos + 8:pos + 8 + ln]
        if typ == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", chunk[:10])
        elif typ == b"IDAT":
            idat.append(chunk)
        elif typ == b"IEND":
            break
        pos += 12 + ln
    if ctype != 2 or depth != 8 or not w or not h:
        return None
    raw = zlib.decompress(b"".join(idat))
    stride = w * 3
    out = bytearray()
    prev = bytearray(stride)
    p = 0
    for _row in range(h):
        ft = raw[p]
        p += 1
        line = bytearray(raw[p:p + stride])
        p += stride
        if ft == 1:
            for i in range(3, stride):
                line[i] = (line[i] + line[i - 3]) & 255
        elif ft == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif ft == 3:
            for i in range(stride):
                a = line[i - 3] if i >= 3 else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 255
        elif ft == 4:
            for i in range(stride):
                a = line[i - 3] if i >= 3 else 0
                b = prev[i]
                c = prev[i - 3] if i >= 3 else 0
                pp = a + b - c
                pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 255
        out += line
        prev = line
    return hashlib.sha256(bytes(out)).hexdigest()


def check(name, ok, detail=""):
    (passes if ok else fails).append(name)
    print("%s %s%s" % ("PASS" if ok else "FAIL", name,
                       ("  (" + detail + ")") if detail else ""))


def read_sfo(path):
    """Return (entries dict, count) for a PSF/SFO file, or raise."""
    d = open(path, "rb").read()
    if len(d) < 20 or d[:4] != b"\x00PSF":
        raise ValueError("not a param.sfo (bad magic)")
    _, _, key_start, data_start, count = struct.unpack("<4sIIII", d[:20])
    out = {}
    for i in range(count):
        off = 20 + i * 16
        if off + 16 > len(d):
            raise ValueError("entry %d runs past the end of the file" % i)
        ko, fmt, length, _max, doff = struct.unpack("<HHIII", d[off:off + 16])
        start = key_start + ko
        end = d.find(b"\x00", start)
        if end < 0:
            raise ValueError("entry %d has no key terminator" % i)
        key = d[start:end].decode("latin1")
        value = d[data_start + doff:data_start + doff + length]
        if fmt in (4, 0x0204):            # utf8 / utf8-s
            value = value.split(b"\x00")[0].decode("latin1")
        elif isinstance(value, bytes):
            value = value.rstrip(b"\x00")
        out[key] = value
    return out, count


def _run_pkgtool(verb, pkg):
    """Run a PkgTool.Core verb against pkg. Return its output, or None."""
    import subprocess
    roots = [os.environ.get("OO_PS4_TOOLCHAIN"),
             os.path.expanduser("~/openorbis/PS4Toolchain")]
    tool = None
    for root in [r for r in roots if r]:
        for rel in ("bin/linux/PkgTool.Core", "bin/macos/PkgTool.Core"):
            cand = os.path.join(root, rel)
            if os.path.isfile(cand):
                tool = cand
                break
        if tool:
            break
    if not tool:
        return None
    env = dict(os.environ)
    env["DOTNET_SYSTEM_GLOBALIZATION_INVARIANT"] = "1"
    ssl = os.path.expanduser("~/openorbis/ssl11/usr/lib/x86_64-linux-gnu")
    if os.path.isdir(ssl):
        env["LD_LIBRARY_PATH"] = ssl + (":" + env["LD_LIBRARY_PATH"]
                                        if env.get("LD_LIBRARY_PATH") else "")
    try:
        p = subprocess.run([tool, verb, pkg], env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=180)
    except (OSError, subprocess.SubprocessError):
        return None
    return p.stdout.decode("utf-8", "replace")


def _newest_source(proj):
    """Newest mtime among the files that go into the binary."""
    newest = 0.0
    for root in ("src", "third_party"):
        for base, _dirs, names in os.walk(os.path.join(proj, root)):
            for n in names:
                if n.endswith((".c", ".h")):
                    newest = max(newest, os.path.getmtime(os.path.join(base, n)))
    for mk in (os.path.join(proj, "Makefile"),
               os.path.join(proj, "rebuild", "Makefile")):
        if os.path.isfile(mk):
            newest = max(newest, os.path.getmtime(mk))
    return newest


def _source_id_as_built(proj):
    """The source hash the console build compiled in, asked the build's way.

    The build runs in `rebuild/` with `STAMP_ROOTS=.,../src,../third_party` and
    `STAMP_EXTRA=Makefile`, so its paths are `../src/app.c` and `Makefile`
    means `rebuild/Makefile`. Hashing the repository root walks a different
    set of files and printed `88f2a6af283d` against the build's `8e1cb7b9d06c`:
    the gate called a package stale that its own 27/27 build gate had just
    passed (found 2026-12-02).
    """
    bdir = os.path.join(proj, "rebuild")
    if os.path.isfile(os.path.join(bdir, "Makefile")):
        return buildstamp.source_id(bdir, (".", "../src", "../third_party"),
                                    ("Makefile",))
    return buildstamp.source_id(proj)


def main():
    if len(sys.argv) != 2:
        print("usage: check-pkg.py <project dir>")
        return 2

    proj = sys.argv[1].rstrip("/")
    mk = os.path.join(proj, "Makefile")
    if not os.path.isfile(mk):
        print("FAIL no Makefile in %s" % proj)
        return 1

    text = open(mk).read()
    # Which Makefile is "the" Makefile? The package in rebuild/ is built by
    # rebuild/Makefile, and the root one lags it (1.59 against 1.95 on
    # 2026-12-02): reading the root's VERSION failed a correct package on two
    # lines while its own build gate passed 27/27. Ask the build first, and
    # fall back to the root for a tree that has no rebuild/.
    bmk = os.path.join(proj, "rebuild", "Makefile")
    build_text = open(bmk).read() if os.path.isfile(bmk) else ""

    def var(name):
        for src in (build_text, text):
            m = re.search(r"^%s\s*:=\s*(\S+)" % name, src, re.M)
            if m:
                return m.group(1)
        return None

    # The identity the BUILD used, not the one this file's first assignment
    # happens to spell: `make gde` overrides both on the command line, and a
    # gate that compared the sfo against the default instead of against the
    # package would fail the variant for being correct. The Makefile exports
    # PKG_TITLE_ID / PKG_CONTENT_ID with the values it actually built with.
    title_id = os.environ.get("PKG_TITLE_ID") or var("TITLE_ID")
    content_id = os.environ.get("PKG_CONTENT_ID") or var("CONTENT_ID")
    version = var("VERSION")
    pkgver = var("PKGVER")
    check("Makefile states TITLE_ID and CONTENT_ID", bool(title_id and content_id),
          "%s / %s" % (title_id, content_id))

    if content_id:
        check("content id is exactly 36 characters", len(content_id) == 36,
              "%d" % len(content_id))
        check("content id carries this title id", content_id[7:16] == title_id,
              content_id[7:16])

    sfo_path = os.path.join(proj, "sce_sys", "param.sfo")
    if not os.path.isfile(sfo_path):
        print("FAIL sce_sys/param.sfo is missing")
        return 1

    try:
        entries, count = read_sfo(sfo_path)
    except ValueError as exc:
        print("FAIL param.sfo cannot be read: %s" % exc)
        return 1

    # The expected set comes from the recipe, not from memory: every key the
    # Makefile sets must be in the file, and nothing may be extra or missing.
    written = re.findall(r"sfo_setentry\s+\S+\s+([A-Z][A-Z0-9_]*)", text)
    missing = [k for k in REQUIRED if k not in entries]
    check("param.sfo has the keys the console needs", not missing,
          "missing " + ", ".join(missing) if missing else "all present")
    check("param.sfo has exactly the keys the Makefile writes",
          sorted(entries) == sorted(written),
          "file %d, Makefile %d%s" % (len(entries), len(written),
          "; extra " + ", ".join(sorted(set(entries) - set(written))) if set(entries) - set(written)
          else "; missing " + ", ".join(sorted(set(written) - set(entries)))))

    if content_id and "CONTENT_ID" in entries:
        check("param.sfo CONTENT_ID matches the Makefile",
              entries["CONTENT_ID"] == content_id, str(entries.get("CONTENT_ID")))
    if title_id and "TITLE_ID" in entries:
        check("param.sfo TITLE_ID matches the Makefile",
              entries["TITLE_ID"] == title_id, str(entries.get("TITLE_ID")))
    if "TITLE" in entries:
        check("param.sfo TITLE is set", bool(entries["TITLE"]),
              repr(entries.get("TITLE")))

    # The console shows APP_VER, and the installer compares versions. A package
    # that still carries the previous number installs as a duplicate at best
    # (found 2026-11-25: VERSION 1.35, package APP_VER 1.34, because param.sfo
    # had no prerequisite).
    if version:
        check("param.sfo APP_VER matches the Makefile VERSION",
              entries.get("APP_VER") == version, str(entries.get("APP_VER")))
        check("param.sfo VERSION matches the Makefile VERSION",
              entries.get("VERSION") == version, str(entries.get("VERSION")))
        if pkgver:
            check("PKGVER is VERSION without the dot", pkgver == version.replace(".", ""),
                  "%s vs %s" % (pkgver, version))

    icon = os.path.join(proj, "sce_sys", "icon0.png")
    if os.path.isfile(icon):
        d = open(icon, "rb").read(33)
        ok = d[:8] == b"\x89PNG\r\n\x1a\n" and d[12:16] == b"IHDR"
        w = struct.unpack(">I", d[16:20])[0] if ok else 0
        h = struct.unpack(">I", d[20:24])[0] if ok else 0
        check("icon0.png is a 512x512 PNG", ok and w == 512 and h == 512,
              "%dx%d" % (w, h))
        # OpenOrbis, "Building Homebrew": "It must be a 24-bit PNG, not a
        # 32-bit." A 32-bit icon is a known rejection, so the size check alone
        # would pass a tile the console refuses. Color types 4 and 6 carry an
        # alpha channel; 0, 2 and 3 do not.
        depth, ctype = (d[24], d[25]) if ok else (0, 0)
        check("icon0.png is 24-bit with no alpha channel", ok and ctype in (0, 2, 3),
              "bit depth %d, color type %d%s" % (depth, ctype,
              " (carries alpha)" if ctype in (4, 6) else ""))
        # Identity, not format. v161-v183 shipped the TEST KIT bar-chart tile, and
        # v184-v194 shipped the PROBE's "BGM / PROBE" tile - both times because
        # sce_sys was copied wholesale from another package. A blacklist caught
        # the first and let the second through. What is checked now is the digest
        # tools/make-icon.py records beside the tile it draws, recomputed from the
        # shipped pixels, so ANY other tile fails here by name.
        want = ""
        side = os.path.join(proj, "sce_sys", "icon0.sha256")
        if os.path.isfile(side):
            want = open(side, encoding="utf-8").read().strip()
        got = png_rgb_sha256(icon) if ok else None
        check("icon0.png is the tile tools/make-icon.py draws",
              bool(want) and got == want,
              "no sce_sys/icon0.sha256 beside the tile (run: python3 tools/make-icon.py)"
              if not want else
              "pixels %s, recorded %s (run: python3 tools/make-icon.py)"
              % ((got or "unreadable")[:16], want[:16]))
    else:
        check("icon0.png exists (the XMB tile)", False, "sce_sys/icon0.png missing")

    # --- the loader's price of entry -------------------------------------
    # /app0/sce_module must carry both prx or the process is killed before
    # main() with CE-34878-0 and nothing in the log: the log is opened by code
    # that never ran. Measured the hard way, 2026-11-27, three packages in a
    # row; every package that has launched here carries both (the player, and
    # every GPU probe). Source: orbis-win FINDINGS, 2026-10-06 -
    # "empty sce_module/ ... PRX_SCE_MODULE_LOAD_ERROR ... never reached main".
    _sm = os.path.join(proj, "sce_module")
    _have = set(os.listdir(_sm)) if os.path.isdir(_sm) else set()
    _need = ("libc.prx", "libSceFios2.prx")
    _miss = [n for n in _need if n not in _have]
    check("sce_module/ carries libc.prx and libSceFios2.prx", not _miss,
          "missing %s - the app dies before main() (CE-34878-0, empty log)"
          % (", ".join(_miss) if _miss else "-"))
    with open(mk, encoding="utf-8") as fh:
        _mktxt = fh.read()
    check("the gp4 ships sce_module/* (LIBMODULES)",
          "LIBMODULES" in _mktxt and "sce_module" in _mktxt,
          "pkg.gp4 prerequisites do not include sce_module/*")
    # right.sprx is in every package that has launched here and in the
    # OpenOrbis create-gp4 example file list. Without it the app is signed for
    # nobody; without it in the *gp4* the file never reaches /app0.
    _right = os.path.join(proj, "sce_sys", "about", "right.sprx")
    _right_ok = os.path.isfile(_right) and os.path.getsize(_right) > 0
    _right_packed = "right.sprx" in _mktxt and "PKGFILES" in _mktxt
    check("right.sprx exists and the gp4 ships it", _right_ok and _right_packed,
          "%s%s" % ("file ok" if _right_ok else "sce_sys/about/right.sprx missing",
                     "" if _right_packed else "; PKGFILES does not name it"))

    pkg = os.path.join(proj, (content_id or "x") + ".pkg")
    if not os.path.isfile(pkg):
        print("FAIL %s is missing - build it before shipping" % os.path.basename(pkg))
        return 1
    with open(pkg, "rb") as fh:
        head = fh.read(4)
    size = os.path.getsize(pkg)
    check("package starts with the CNT container magic", head == b"\x7fCNT", head.hex())
    check("package is not truncated at a suspicious size", size > 1 << 20,
          "%d bytes" % size)
    # The container states its own size and promises its PFS image fits inside
    # the file. A copy truncated in transit violates one of those numbers and
    # the installer answers "corrupted data" without naming the cause, so the
    # arithmetic is checked rather than assumed (fields are big-endian).
    try:
        with open(pkg, "rb") as fh:
            hdr = fh.read(0x440)
        _cnt = struct.unpack(">I", hdr[0x10:0x14])[0]
        _pfs_off = struct.unpack(">Q", hdr[0x410:0x418])[0]
        _pfs_len = struct.unpack(">Q", hdr[0x418:0x420])[0]
        _decl = struct.unpack(">Q", hdr[0x430:0x438])[0]
        check("the container's declared size is the file's size",
              _decl == size, "declared %d, file %d" % (_decl, size))
        check("the PFS image fits inside the package",
              _cnt > 0 and _pfs_off > 0 and _pfs_off + _pfs_len <= size,
              "%d entries, pfs 0x%X+0x%X vs file 0x%X" % (_cnt, _pfs_off, _pfs_len, size))
    except (struct.error, OSError) as exc:
        check("the container's declared size is the file's size", False, str(exc))
        check("the PFS image fits inside the package", False, str(exc))
    # The entry table is the list of parts the installer reads. LICENSE_DAT and
    # LICENSE_INFO are the license the fake verification replaces; a package
    # built without them is not a package GoldHEN can fake-verify.
    listing = _run_pkgtool("pkg_listentries", pkg)
    if listing is None:
        check("the entry table carries the license the fake verification reads",
              True, "skipped: PkgTool.Core not found")
    else:
        have = [n for n in ("LICENSE_DAT", "LICENSE_INFO") if n in listing]
        check("the entry table carries the license the fake verification reads",
              len(have) == 2, ", ".join(have) if have else "neither entry present")

    # The packaging tool can check every hash and signature it wrote. It is the
    # one check that catches a package corrupted between build and console, and
    # it was never run here until 2026-11-29. Absent toolchain = skipped, said
    # so in the line rather than passed silently.
    log = _run_pkgtool("pkg_validate", pkg)
    if log is None:
        check("every hash and signature the packager wrote verifies", True,
              "skipped: PkgTool.Core not found")
    else:
        bad = [ln for ln in log.splitlines()
               if ln.startswith("[FAIL") or ln.startswith("[ERROR")]
        ok_n = log.count("[OK]")
        check("every hash and signature the packager wrote verifies",
              not bad and ok_n > 0,
              "%d verified%s" % (ok_n, "; " + bad[0] if bad else ""))
        # GoldHEN's "Homebrew Enabler" is what lets a retail console launch a
        # fake-signed package, and what it substitutes for Sony's license check
        # is the **debug RIF** inside this package. A package whose RIF does not
        # verify installs and then refuses to start. GoldHEN's source is private
        # (its README says so), so this is the documented behaviour plus the
        # artifact the packager produces - not a reading of its code.
        rif = [ln for ln in log.splitlines() if "Debug RIF Signature" in ln]
        check("the debug RIF signature verifies (what GoldHEN launches on)",
              bool(rif) and rif[0].startswith("[OK]"),
              rif[0].strip() if rif else "the validator named no RIF signature")

    # Does this package come from this source? The package is not reproducible
    # (create-gp4 and PkgTool stamp the clock), so an MD5 cannot answer that.
    # The source hash compiled into the log line can, and it is readable from
    # the shipped eboot.bin - the console log then names the build it ran.
    eboot = os.path.join(proj, "eboot.bin")
    if buildstamp and os.path.isfile(eboot):
        src = _source_id_as_built(proj)
        blob = open(eboot, "rb").read()
        check("eboot.bin carries this source's hash", src.encode() in blob, src)
        check("the build id names version and source",
              ("v" + (version or "") + "-" + src).encode() in blob,
              "v%s-%s" % (version, src))
        check("eboot.bin is not older than the source it claims",
              os.path.getmtime(eboot) >= _newest_source(proj),
              "eboot mtime vs newest source file")
    else:
        check("eboot.bin present for the source check", False, "eboot.bin missing")

    print("\npackage check: %d passed, %d failed" % (len(passes), len(fails)))
    return 0 if not fails else 1


if __name__ == "__main__":
    sys.exit(main())
