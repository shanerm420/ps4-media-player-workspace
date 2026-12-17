#!/usr/bin/env python3
"""look-witness - two questions about the rendered looks, kept apart.

Section 1 REGRESSION compares the current frame with a recorded baseline for the
same look. The renderer is deterministic, so byte identity is the natural test;
when the pixels differ, the seven signed deltas say where. A baseline entry is
either `captured` (recorded, not approved) or `accepted` (the owner signed that
frame). A changed accepted look is a regression and can fail. A changed captured
look is a fact and is reported without failing.

Section 2 MOOD compares the frame with its concept art. The comps define mood
and subject, not composition, so this section never passes or fails a look: it
prints the same seven numbers and a direction note, and nothing else.

The split exists because a byte change and a distance from a drawing are not the
same kind of claim. Mixing them produced the first comp table, where 22 looks
were "outside" bands that had been derived from concept art - a verdict the
artwork cannot support.

Descriptor, unchanged from comp-likeness, on a 480x270 LANCZOS luma grid:

    dark    percent with luma < 66
    mid     percent with 66 <= luma < 164 (100 - dark - light)
    light   percent with luma >= 164
    mean    mean luma, 0-255
    peak    highest 8x8 block mean, blocks stepped 4 px
    x, y    that block's centre divided by the grid size (0-1)

Comps come in two kinds: 12 PNG mockups at 1920x1080 (cropped to the look box
110,252,1790,828) and 10 JPEG artworks at 1392x752 (used whole). Matching is by
normalised name, never by the leading number.

Baseline storage: files/design/baseline.json holds, per look, the status, the
source hash it was recorded from, the date, the MD5 of each canvas's pixel bytes,
and the seven descriptor values at each canvas. It deliberately does not archive
the 44 frames: a changed look's deltas need only the stored descriptor, and the
size columns therefore read `same`/`diff` rather than a differing-byte count.

Exit codes: 0 when no accepted look differs (a captured change does not fail),
1 when an accepted look differs or --strict is given and any look differs,
2 when it cannot measure.
"""

import argparse
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "tools")
COMPS = os.path.join(ROOT, "files", "design", "comps")
BUILD = os.path.join(ROOT, "rebuild")
BENCH_SRC = os.path.join("tools", "bench-looks.c")
SOURCES = ["rebuild/look.c", "rebuild/draw.c", "rebuild/theme.c"]
BASELINE = os.path.join(ROOT, "files", "design", "baseline.json")
RECORD = os.path.join(ROOT, "files", "bench", "look-witness.txt")

BANNER = ("LOOK WITNESS - section 1 can fail; section 2 cannot.\n"
          "Section 1 compares frames with a recorded baseline. Section 2 describes distance\n"
          "from concept art, which sets mood and subject, not composition.")
MOOD_FOOTER = ("Descriptive only: no band, no pass/fail, no ordering. The comps are concept art,\n"
               "not composition targets; this section is a note beside the regression, not a verdict.")

GRID = (480, 270)
DARK_THRESHOLD = 66
LIGHT_THRESHOLD = 164
CROP_1920 = (110, 252, 1790, 828)
MOCKUP_SIZE = (1920, 1080)
LOOK_COUNT = 23
SIZES = ((1920, 1080), (960, 540))
KEYS = ("dark", "mid", "light", "mean", "peak", "x", "y")


class MeasureError(Exception):
    pass


def normalize(stem):
    return re.sub(r"^\d+[-_]", "", stem).replace("-", " ").strip().lower()


def source_id():
    if TOOLS not in sys.path:
        sys.path.insert(0, TOOLS)
    with contextlib.redirect_stderr(io.StringIO()):
        import buildstamp
    return buildstamp.source_id(BUILD, (".", "../src", "../third_party"), ("Makefile",))


def build_bench(tmp):
    exe = os.path.join(tmp, "bench-looks")
    cmd = ["cc", "-O2", "-std=c11", "-D_POSIX_C_SOURCE=200809L",
           "-Irebuild", "-Isrc", BENCH_SRC] + SOURCES + ["-lm", "-o", exe]
    try:
        p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    except FileNotFoundError:
        raise MeasureError("cc is not on PATH; cannot build the bench")
    if p.returncode != 0:
        raise MeasureError("bench-looks did not compile:\n" + (p.stderr or "")[-800:])
    return exe


def render(exe, w, h, dump):
    try:
        p = subprocess.run([exe, str(w), str(h), "1", dump],
                           cwd=ROOT, capture_output=True, text=True, timeout=1200)
    except subprocess.TimeoutExpired:
        raise MeasureError("bench-looks timed out at %dx%d" % (w, h))
    if p.returncode != 0:
        raise MeasureError("bench-looks failed at %dx%d:\n%s" % (w, h, (p.stderr or "")[-800:]))
    rows = []
    for line in p.stdout.splitlines():
        m = re.match(r"style=(\d+) name=(.+?) canvas=(\d+)x(\d+) ms=", line)
        if m:
            rows.append((int(m.group(1)), m.group(2), int(m.group(3)), int(m.group(4))))
    if len(rows) != LOOK_COUNT:
        raise MeasureError("bench-looks reported %d looks at %dx%d, expected %d"
                           % (len(rows), w, h, LOOK_COUNT))
    return rows


def load_rgb(path):
    from PIL import Image
    try:
        return Image.open(path).convert("RGB")
    except (OSError, ValueError) as exc:
        raise MeasureError("cannot read %s: %s" % (os.path.relpath(path, ROOT), exc))


def descriptor(luma):
    px = luma.tobytes()
    w, h = luma.size
    n = w * h
    dark = 100.0 * sum(1 for v in px if v < DARK_THRESHOLD) / n
    light = 100.0 * sum(1 for v in px if v >= LIGHT_THRESHOLD) / n
    mid = 100.0 - dark - light
    mean = sum(px) / n
    best = -1.0
    bx = by = 0
    for y in range(0, h - 7, 4):
        for x in range(0, w - 7, 4):
            s = 0
            for yy in range(8):
                row = (y + yy) * w + x
                s += sum(px[row:row + 8])
            m = s / 64.0
            if m > best:
                best, bx, by = m, x, y
    return {"dark": dark, "mid": mid, "light": light, "mean": mean,
            "peak": best, "x": (bx + 4.0) / w, "y": (by + 4.0) / h}


def luma_of(im, crop=None):
    if crop:
        if im.size != MOCKUP_SIZE:
            raise MeasureError("a PNG comp is %dx%d, expected %dx%d for the look-box crop"
                               % (im.size[0], im.size[1], MOCKUP_SIZE[0], MOCKUP_SIZE[1]))
        im = im.crop(crop)
    from PIL import Image
    return im.resize(GRID, Image.LANCZOS).convert("L")


def pixel_md5(im):
    return hashlib.md5(im.tobytes()).hexdigest()


def comps():
    if not os.path.isdir(COMPS):
        raise MeasureError("no comps directory at %s" % os.path.relpath(COMPS, ROOT))
    found = {}
    for name in sorted(os.listdir(COMPS)):
        stem, ext = os.path.splitext(name)
        if ext.lower() not in (".png", ".jpg", ".jpeg"):
            continue
        key = normalize(stem)
        if not key:
            raise MeasureError("comp %s has no name after its number" % name)
        if key in found:
            raise MeasureError("two comps normalise to %r: %s and %s"
                               % (key, os.path.basename(found[key][0]), name))
        found[key] = (os.path.join(COMPS, name), ext.lower() == ".png")
    if not found:
        raise MeasureError("no comp images in %s" % os.path.relpath(COMPS, ROOT))
    return found


def render_all(exe, frames):
    """name -> {width: RGB image}, in the bench's style order."""
    per_size = {}
    order = None
    for w, h in SIZES:
        rows = render(exe, w, h, frames)
        names = []
        for style, name, rw, rh in rows:
            if (rw, rh) != (w, h):
                raise MeasureError("bench-looks rendered %dx%d for %s" % (rw, rh, name))
            path = os.path.join(frames, "%02d-%s-%d.ppm" % (style, name, w))
            if not os.path.isfile(path):
                raise MeasureError("missing render %s" % os.path.relpath(path, ROOT))
            im = load_rgb(path)
            if im.size != (w, h):
                raise MeasureError("%s is %dx%d, expected %dx%d"
                                   % (os.path.relpath(path, ROOT), im.size[0], im.size[1], w, h))
            per_size.setdefault(name, {})[w] = im
            names.append((style, name))
        if order is None:
            order = names
        elif names != order:
            raise MeasureError("the two canvases reported different look sets")
    out = []
    for style, name in order:
        if 1920 not in per_size[name] or 960 not in per_size[name]:
            raise MeasureError("missing one canvas for %s" % name)
        out.append((name, per_size[name]))
    return out


def load_baseline():
    if not os.path.isfile(BASELINE):
        return {"schema": 1, "looks": {}}
    try:
        with open(BASELINE, "r", encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, ValueError) as exc:
        raise MeasureError("cannot read %s: %s" % (os.path.relpath(BASELINE, ROOT), exc))
    if data.get("schema") != 1 or not isinstance(data.get("looks"), dict):
        raise MeasureError("%s is not a schema-1 baseline" % os.path.relpath(BASELINE, ROOT))
    return data


def write_baseline(data):
    tmp = BASELINE + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, sort_keys=False)
        f.write("\n")
    os.replace(tmp, BASELINE)


def entry_for(name, by_w, status, source, date):
    d1920 = descriptor(luma_of(by_w[1920]))
    d960 = descriptor(luma_of(by_w[960]))
    return {"status": status, "source_id": source, "date": date,
            "md5_1920": pixel_md5(by_w[1920]), "md5_960": pixel_md5(by_w[960]),
            "d1920": d1920, "d960": d960}


def do_capture(looks, source, force):
    date = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    data = load_baseline()
    kept = 0
    for name, by_w in looks:
        old = data["looks"].get(name)
        if old and old.get("status") == "accepted" and not force:
            kept += 1
            continue
        data["looks"][name] = entry_for(name, by_w, "captured", source, date)
    write_baseline(data)
    accepted = sum(1 for e in data["looks"].values() if e.get("status") == "accepted")
    print("CAPTURED baseline - %d looks at 1920x1080 and 960x540" % len(looks))
    print("source %s  date %s" % (source, date))
    print("wrote %s  (%d captured, %d accepted)%s"
          % (os.path.relpath(BASELINE, ROOT), len(looks) - kept, accepted,
             ", kept %d accepted entries" % kept if kept else ""))
    print()
    print("%-18s %-14s %-14s %s" % ("look", "md5_1920", "md5_960", "status"))
    print("-" * 62)
    for name, _by_w in looks:
        e = data["looks"][name]
        print("%-18s %-14s %-14s %s" % (name, e["md5_1920"][:12], e["md5_960"][:12], e["status"]))
    return 0


def do_accept(names, looks, source):
    by_name = {n: w for n, w in looks}
    wanted = []
    for raw in names:
        key = raw.strip().lower()
        match = [n for n in by_name if n.lower() == key]
        if not match:
            raise MeasureError("no look called %r" % raw.strip())
        wanted.extend(match)
    date = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    data = load_baseline()
    for name in wanted:
        data["looks"][name] = entry_for(name, by_name[name], "accepted", source, date)
    write_baseline(data)
    accepted = sum(1 for e in data["looks"].values() if e.get("status") == "accepted")
    print("ACCEPTED %d look(s): %s" % (len(wanted), ", ".join(wanted)))
    print("source %s  date %s" % (source, date))
    print("wrote %s  (%d accepted, %d captured)"
          % (os.path.relpath(BASELINE, ROOT), accepted, len(data["looks"]) - accepted))
    return 0


def regression_rows(looks, data):
    rows = []
    for name, by_w in looks:
        e = data["looks"].get(name)
        d1920 = descriptor(luma_of(by_w[1920]))
        d960 = descriptor(luma_of(by_w[960]))
        if e is None:
            rows.append({"name": name, "status": "-", "same": ("-", "-"),
                         "deltas": None, "verdict": "not baselined"})
            continue
        same1920 = pixel_md5(by_w[1920]) == e["md5_1920"]
        same960 = pixel_md5(by_w[960]) == e["md5_960"]
        if same1920 and same960:
            rows.append({"name": name, "status": e["status"], "same": ("same", "same"),
                         "deltas": None, "verdict": "unchanged"})
            continue
        if not same1920:
            base = e["d1920"]
            d = {k: d1920[k] - base[k] for k in KEYS}
            at = "both" if not same960 else "1920"
        else:
            base = e["d960"]
            d = {k: d960[k] - base[k] for k in KEYS}
            at = "960"
        verdict = ("changed since capture" if e["status"] == "captured"
                   else "regressed from accepted") + " at " + at
        rows.append({"name": name, "status": e["status"],
                     "same": ("same" if same1920 else "diff",
                              "same" if same960 else "diff"),
                     "deltas": d, "verdict": verdict})
    return rows


def mood_rows(looks, comps_by_name):
    rows = []
    for name, by_w in looks:
        key = normalize(name)
        if key not in comps_by_name:
            rows.append({"name": name, "deltas": None,
                         "note": "no concept comp in this archive"})
            continue
        path, is_mockup = comps_by_name[key]
        cd = descriptor(luma_of(load_rgb(path), CROP_1920 if is_mockup else None))
        rd = descriptor(luma_of(by_w[1920]))
        d = {k: rd[k] - cd[k] for k in KEYS}
        rows.append({"name": name, "deltas": d, "note": note_for(d)})
    return rows


def note_for(d):
    if abs(d["mean"]) < 0.05:
        s = "mean even"
    else:
        s = "%s %.1f" % ("brighter" if d["mean"] > 0 else "darker", abs(d["mean"]))
    s += "; peak %.1f %s" % (abs(d["peak"]), "hotter" if d["peak"] >= 0 else "dimmer")
    pos = []
    if abs(d["x"]) >= 0.005:
        pos.append("%.2f %s" % (abs(d["x"]), "right" if d["x"] > 0 else "left"))
    if abs(d["y"]) >= 0.005:
        pos.append("%.2f %s" % (abs(d["y"]), "lower" if d["y"] > 0 else "higher"))
    if pos:
        s += ", " + ", ".join(pos)
    return s


def regression_table(rows, data):
    out = [BANNER, ""]
    accepted = sum(1 for e in data["looks"].values() if e.get("status") == "accepted")
    captured = sum(1 for e in data["looks"].values() if e.get("status") == "captured")
    missing = sum(1 for r in rows if r["deltas"] is None and r["verdict"] == "not baselined")
    out.append("== 1. REGRESSION ============================================================")
    out.append("baseline %s  source %s  %d accepted / %d captured / %d not baselined"
               % (os.path.relpath(BASELINE, ROOT),
                  next(iter(data["looks"].values()), {}).get("source_id", "-"),
                  accepted, captured, missing))
    out.append("%-18s %-9s %5s %5s %6s %6s %6s %6s %6s %7s %7s  %s"
               % ("look", "status", "1920", "960", "dark", "mid", "light",
                  "mean", "peak", "x", "y", "verdict"))
    out.append("-" * 118)
    for r in rows:
        d = r["deltas"]
        if d is None:
            cells = ["%6s" % "-"] * 7
        else:
            cells = ["%+6.1f" % d["dark"], "%+6.1f" % d["mid"], "%+6.1f" % d["light"],
                     "%+6.1f" % d["mean"], "%+6.1f" % d["peak"],
                     "%+7.2f" % d["x"], "%+7.2f" % d["y"]]
        out.append("%-18s %-9s %5s %5s %s  %s"
                   % (r["name"], r["status"], r["same"][0], r["same"][1],
                      " ".join(cells), r["verdict"]))
    out.append("-" * 118)
    identical = sum(1 for r in rows if r["verdict"] == "unchanged")
    changed = [r for r in rows if r["verdict"].startswith(("changed", "regressed"))]
    drift = sum(1 for r in changed if r["verdict"].startswith("regressed"))
    out.append("%d compared: %d identical, %d changed (%d accepted drift, %d captured), %d not baselined."
               % (len(rows) - missing, identical, len(changed), drift,
                  len(changed) - drift, missing))
    return out


def mood_table(rows):
    out = [""]
    out.append("== 2. MOOD ALIGNMENT (concept art: mood and subject, not composition) ======")
    out.append("measured at 1920x1080 against the comp, cropped to the look box for mockups")
    out.append("%-18s %6s %6s %6s %6s %6s %7s %7s  %s"
               % ("look", "dark", "mid", "light", "mean", "peak", "x", "y", "note"))
    out.append("-" * 118)
    for r in rows:
        d = r["deltas"]
        if d is None:
            out.append("%-18s %6s %6s %6s %6s %6s %7s %7s  %s"
                       % (r["name"], "-", "-", "-", "-", "-", "-", "-",
                          r["note"]))
            continue
        out.append("%-18s %+6.1f %+6.1f %+6.1f %+6.1f %+6.1f %+7.2f %+7.2f  %s"
                   % (r["name"], d["dark"], d["mid"], d["light"], d["mean"],
                      d["peak"], d["x"], d["y"], r["note"]))
    out.append("-" * 118)
    out.append("%d looks described. " % len(rows) +
               MOOD_FOOTER.replace("\n", " "))
    return out


def main():
    ap = argparse.ArgumentParser(description="Two questions about the rendered looks.")
    ap.add_argument("--capture", action="store_true",
                    help="record the current frames as the captured baseline")
    ap.add_argument("--force", action="store_true",
                    help="with --capture, overwrite accepted entries too")
    ap.add_argument("--accept", metavar="NAME[,NAME]", default="",
                    help="mark the named looks as accepted at the current frames")
    ap.add_argument("--record", action="store_true",
                    help="also write files/bench/look-witness.txt")
    ap.add_argument("--strict", action="store_true",
                    help="exit 1 when any look differs, captured or accepted")
    ap.add_argument("--keep-frames", metavar="DIR",
                    help="keep the rendered PPMs in DIR instead of a temp directory")
    args = ap.parse_args()

    source = source_id()
    keep = args.keep_frames and os.path.abspath(args.keep_frames)
    tmp = None
    try:
        if keep:
            os.makedirs(keep, exist_ok=True)
            frames = keep
        else:
            tmp = tempfile.mkdtemp(prefix="look-witness.")
            frames = tmp
        exe = build_bench(tmp or os.path.dirname(frames))
        looks = render_all(exe, frames)
    finally:
        if tmp:
            shutil.rmtree(tmp, ignore_errors=True)

    if args.capture:
        return do_capture(looks, source, args.force)
    if args.accept:
        return do_accept(args.accept.split(","), looks, source)

    data = load_baseline()
    reg = regression_rows(looks, data)
    mood = mood_rows(looks, comps())
    lines = regression_table(reg, data) + mood_table(mood)
    print("\n".join(lines))

    if args.record:
        os.makedirs(os.path.dirname(RECORD), exist_ok=True)
        header = ["# look-witness - section 1 regression, section 2 mood (descriptive).",
                  "# " + BANNER.splitlines()[0],
                  "# source %s  %d accepted / %d captured"
                  % (source,
                     sum(1 for e in data["looks"].values() if e.get("status") == "accepted"),
                     sum(1 for e in data["looks"].values() if e.get("status") == "captured"))]
        tmp_path = RECORD + ".tmp"
        with open(tmp_path, "w", encoding="utf-8") as f:
            f.write("\n".join(header) + "\n")
            f.write("\n".join(lines) + "\n")
        os.replace(tmp_path, RECORD)
        print("\nrecorded %s" % os.path.relpath(RECORD, ROOT))

    drift = [r for r in reg if r["verdict"].startswith("regressed")]
    changed = [r for r in reg if r["deltas"] is not None]
    if drift or (args.strict and changed):
        return 1
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except MeasureError as exc:
        print("look-witness: cannot measure - %s" % exc, file=sys.stderr)
        sys.exit(2)
