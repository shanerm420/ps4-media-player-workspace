#!/usr/bin/env python3
"""Pull a completed test-kit run off the console and turn it into one report.

One command, one pull: the kit writes everything under
`/data/Alpha PS4 test kit/`, and this fetches it over GoldHEN's FTP, prints the
table and writes `REPORT.md` next to the files it pulled.

Usage:
    python3 tools/testkit-pull.py 192.168.1.50
    python3 tools/testkit-pull.py 192.168.1.50 --port 2121 --dest files/testkit-2026-11-27
    python3 tools/testkit-pull.py --local testkit/testkit-out     # no console
    python3 tools/testkit-pull.py 192.168.1.50 --hypnotizer       # the hypnotizer's log

Why it exists: every console trip so far ended with files scattered by hand and
a report written from memory. The kit's own JSON is the record; this only reads
it and states the verdicts the project uses (in budget at 60 fps, at 30 fps,
over 50 ms).
"""

import argparse
import datetime
import ftplib
import json
import os
import sys

REMOTE = "/data/Alpha PS4 test kit"
FILES = ("testkit.json", "testkit.log", "music-found.txt")
# the test player writes its own log and the same track list; nothing to parse
PLAYER_FILES = ("testplayer.log", "music-found.txt")
# the hypnotizer writes one log and the list of what it found; nothing to parse
HZ_FILES = ("hypnotizer.log", "hypnotizer-tracks.txt")


def verdict(ms):
    if ms <= 16.7:
        return "60 fps"
    if ms <= 33.3:
        return "30 fps"
    if ms <= 50.0:
        return "playable"
    return "OVER 50"


def pull(host, port, dest, files=FILES, remote=REMOTE):
    os.makedirs(dest, exist_ok=True)
    os.makedirs(os.path.join(dest, "shots"), exist_ok=True)
    ftp = ftplib.FTP()
    ftp.connect(host, port, timeout=30)
    ftp.login()                      # GoldHEN: anonymous, no password
    ftp.set_pasv(True)
    print("connected: %s:%d" % (host, port))

    for name in files:
        try:
            with open(os.path.join(dest, name), "wb") as fh:
                ftp.retrbinary("RETR %s/%s" % (remote, name), fh.write)
            print("pulled  %s (%d bytes)" % (name, os.path.getsize(os.path.join(dest, name))))
        except ftplib.error_perm as e:
            print("missing %s  (%s)" % (name, e))

    shots = []
    if remote == REMOTE:
        try:
            shots = ftp.nlst(REMOTE + "/shots")
        except ftplib.error_perm:
            shots = []
    for path in shots:
        name = path.rsplit("/", 1)[-1]
        if not name.lower().endswith(".bmp"):
            continue
        try:
            with open(os.path.join(dest, "shots", name), "wb") as fh:
                ftp.retrbinary("RETR %s" % path, fh.write)
            print("pulled  shots/%s" % name)
        except ftplib.error_perm as e:
            print("failed  shots/%s (%s)" % (name, e))
    ftp.quit()
    return dest


def report(dest):
    path = os.path.join(dest, "testkit.json")
    if not os.path.exists(path):
        print("no testkit.json in %s - nothing to report" % dest)
        return 1
    d = json.load(open(path))

    out = []
    add = out.append
    add("# Test kit run - %s" % datetime.datetime.now().strftime("%Y-%m-%d %H:%M"))
    add("")
    c = d.get("console", {})
    add("| field | value |")
    add("|---|---|")
    add("| build | `%s` |" % d.get("build"))
    add("| console | neo %s, cpu %s MHz, %s MB RAM |"
        % (c.get("neo"), c.get("cpu_mhz"), c.get("ram_mb")))
    add("| output | %s on a %s display |" % (c.get("output"), c.get("display")))
    add("| renderer | %s (%s) |" % (c.get("renderer"), c.get("video_driver")))
    lib = d.get("library", {})
    add("| library | %s tracks, %s with non-ASCII names |"
        % (lib.get("tracks"), lib.get("non_ascii_names")))
    add("| complete | %s |" % d.get("complete"))
    add("")
    add("## The ramp")
    add("")
    add("| stage | what it adds | draw | flip | frame | verdict |")
    add("|---|---|---|---|---|---|")
    for s in d.get("stages", []):
        add("| %d | %s | %.1f ms | %.1f ms | **%.1f ms** | %s |"
            % (s["stage"], s.get("note", "-"), s.get("draw_ms", 0),
               s.get("present_ms", 0), s.get("total_ms", 0),
               verdict(s.get("total_ms", 0))))
    add("")
    if d.get("look"):
        l = d["look"]
        add("Selected look: **%s** %.1f ms (p95 %.1f) - %s"
            % (l.get("name"), l.get("total_ms", 0), l.get("p95_ms", 0),
               verdict(l.get("total_ms", 0))))
        add("")
    if d.get("control"):
        k = d["control"]
        add("Control, stage %s: full %.1f ms, third canvas %.1f ms, ratio %.2f"
            % (k.get("stage"), k.get("full_ms", 0), k.get("third_ms", 0),
               k.get("ratio", 0)))
        add("")
    add("Stages run: %s, last stage %s, stopped early: %s"
        % (d.get("stages_run"), d.get("last_stage"), d.get("stopped")))
    add("")

    text = "\n".join(out)
    print(text)
    with open(os.path.join(dest, "REPORT.md"), "w") as fh:
        fh.write(text + "\n")
    print("written: %s/REPORT.md" % dest)
    return 0


def player_report(dest):
    """The two things the player trip answers: did it find the music, and what
    did the buttons do. The log is already one line per action."""
    out = ["# Test player \u2014 pulled %s" % datetime.datetime.now().strftime("%Y-%m-%d %H:%M")]
    found = os.path.join(dest, "music-found.txt")
    log = os.path.join(dest, "testplayer.log")

    if os.path.exists(found):
        lines = open(found, errors="replace").read().splitlines()
        out += ["", "## What the scan found", ""]
        out += [ln for ln in lines[:20] if ln.strip()]
    if os.path.exists(log):
        lines = open(log, errors="replace").read().splitlines()
        hits = [ln for ln in lines if any(k in ln for k in (
            "scan:", "song: open", "cannot open", "no audio", "ui: play",
            "ui: hypnotic", "sceLncUtilLaunchApp", "seek", "repeat", "shuffle",
            "mute", "volume"))]
        out += ["", "## What it did (%d log lines, %d shown)" % (len(lines), len(hits)), ""]
        out += hits[:120] or ["(no actions logged)"]
    out += ["", "## Read it", "",
            "- `scan:` lines name every root and how many tracks it produced.",
            "- `song: open N ms` is how long the whole-file read took.",
            "- `ui: play` names the file that actually started.",
            "- `sceLncUtilLaunchApp rc=0x0` means HYPNOTIC was launched."]
    return "\n".join(out)


def hypnotizer_report(dest):
    """The three things the hypnotizer trip answers: did it find the music, did
    it play it, and what did a frame cost at what quality step."""
    out = ["# PS4 Hypnotizer \u2014 pulled %s" % datetime.datetime.now().strftime("%Y-%m-%d %H:%M")]
    tracks = os.path.join(dest, "hypnotizer-tracks.txt")
    log = os.path.join(dest, "hypnotizer.log")

    if os.path.exists(tracks):
        n = sum(1 for ln in open(tracks, errors="replace") if ln.strip())
        out += ["", "## What it found", "", "%d tracks in `hypnotizer-tracks.txt`" % n]
    if os.path.exists(log):
        lines = open(log, errors="replace").read().splitlines()
        scan = [ln for ln in lines if "scan:" in ln or ln.split("] ", 1)[-1].startswith("place ")]
        plays = [ln for ln in lines if "song: open" in ln or "ui: play" in ln or "cannot open" in ln]
        frames = [ln for ln in lines if "frame:" in ln]
        worst = 0.0
        for ln in frames:
            for part in ln.split():
                if part.startswith("max="):
                    try:
                        worst = max(worst, float(part[4:].rstrip("ms")))
                    except ValueError:
                        pass
        out += ["", "## The walk", ""] + (scan[:40] or ["(nothing logged)"])
        out += ["", "## Playback", ""] + (plays[:40] or ["(nothing played)"])
        out += ["", "## Frames", ""]
        out += ["%d one-second summaries, worst single frame %.1f ms" % (len(frames), worst)]
        out += ([""] + frames[-10:]) if frames else ["(no frame lines)"]
    out += ["", "## Read it", "",
            "- `scan: N mp3 from M places` is the whole library question, in one line.",
            "- `place ... not present` names a root that did not exist this run.",
            "- `song: open N ms` is how long the whole-file read took.",
            "- `frame: avg=... step=1` is a frame at full resolution; step 2 or 3 means the ladder trimmed it."]
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("host", nargs="?", help="console address (GoldHEN FTP)")
    ap.add_argument("--port", type=int, default=2121)
    ap.add_argument("--dest", default=None)
    ap.add_argument("--local", default=None,
                    help="a directory that already holds the files (no console)")
    ap.add_argument("--player", action="store_true",
                    help="pull the test player's log instead of the kit's")
    ap.add_argument("--hypnotizer", action="store_true",
                    help="pull the PS4 Hypnotizer's log instead")
    ap.add_argument("--bgm", action="store_true",
                    help="pull /data/probe-bgm.log from the BGM probe")
    a = ap.parse_args()

    if a.local:
        if a.player:
            print(player_report(a.local))
            return 0
        if a.hypnotizer:
            print(hypnotizer_report(a.local))
            return 0
        return report(a.local)
    if not a.host:
        ap.error("give the console address, or --local <dir>")
    dest = a.dest or os.path.join(
        "files", ("testplayer-" if a.player else
                  "hypnotizer-" if a.hypnotizer else
                  "probe-bgm-" if a.bgm else "testkit-")
        + datetime.date.today().isoformat())
    if a.bgm:
        pull(a.host, a.port, dest, ("probe-bgm.log",), remote="/data")
        log = os.path.join(dest, "probe-bgm.log")
        if os.path.exists(log):
            print(open(log).read())
        else:
            print("no log pulled - did the probe run?")
        return 0
    if a.hypnotizer:
        pull(a.host, a.port, dest, HZ_FILES)
        text = hypnotizer_report(dest)
        with open(os.path.join(dest, "REPORT.md"), "w") as fh:
            fh.write(text + "\n")
        print(text)
        print("written: %s/REPORT.md" % dest)
        return 0
    if not a.player:
        pull(a.host, a.port, dest)
        return report(dest)

    pull(a.host, a.port, dest, PLAYER_FILES)
    text = player_report(dest)
    with open(os.path.join(dest, "REPORT.md"), "w") as fh:
        fh.write(text + "\n")
    print(text)
    print("written: %s/REPORT.md" % dest)
    return 0


if __name__ == "__main__":
    sys.exit(main())
