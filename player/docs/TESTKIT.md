# The test kit — one install, one run, one pull

`testkit/` is its own application: **Ultimate PS4 Test Kit**, title id
`BREW00202`, content id `IV0000-BREW00202_00-ULTIMATETESTKIT0`. The player is not
involved and cannot be broken by it. The kit is a working MP3 player with the
visualizer full screen, and the escalating graphics test — one picture made
harder stage by stage — reporting live while it runs.

Package: `files/Ultimate-PS4-Test-Kit-v1.00.pkg`, 6,619,136 bytes, MD5
`dc5db79da6399d598b019c07014f25de`, build id **`v1.00-17b8b2ad555d`**, package
package package gate **19/19** (`check-pkg`) (`check-pkg`). Category `gd`, the player's recipe, because the player is the
package that is known to install and run on this console. **Not yet run on
hardware.**

## Install and run

1. FTP `Ultimate-PS4-Test-Kit-v1.00.pkg` to `/data/pkg/` (GoldHEN port 2121).
2. Settings → Debug Settings → **Package Installer** → **Hdd** → pick the
   package. FTP installs nothing by itself.
3. Launch **Ultimate PS4 Test Kit** from the home screen.
4. **Library**: UP/DOWN move, CROSS plays, OPTIONS quits.
5. **Playing**: the look fills the screen. CROSS pauses, CIRCLE returns to the
   list, TRIANGLE changes look, UP/DOWN change track, **SQUARE runs the graphics
   test**. The report panel draws as each stage finishes.
6. **Report**: SQUARE runs the test again, CIRCLE returns to the list.
7. Close with OPTIONS, then pull the results (below).

## What it writes

Everything is one folder on the console:

| file | what it holds |
|---|---|
| `/data/Alpha PS4 test kit/testkit.log` | one line per event, unbuffered: build, console probe, library scan, every `stage=N begin` **before** the stage draws, a tick every eight frames, `stage=N end` with avg/draw/present/p95/max, the selected look, the control run, `TEST COMPLETE` |
| `/data/Alpha PS4 test kit/testkit.json` | the same results as data, rewritten after each stage so it is always a complete record of what finished |
| `/data/Alpha PS4 test kit/shots/` | one 1920x1080 BMP per stage plus one of the selected look |
| `/data/Alpha PS4 test kit/music-found.txt` | every track path the scanner found |

A crash still leaves the stage that killed it: the `begin` line names every
count on screen, and the ticks say what the frame was costing when it stopped.

## The one pull

```sh
python3 tools/testkit-pull.py <console-ip>
```

It connects to GoldHEN's FTP (port 2121, anonymous), pulls the JSON, the log,
the track list and every BMP into `files/testkit-<date>/`, prints the table and
writes `REPORT.md` beside them. With no console, `--local testkit/testkit-out`
reads a host rehearsal instead.

## How to read it

- **frame** is what a frame cost: `draw` (clear + scene) + `flip` (the present).
  A slow flip with a fast draw is the present path, not the drawing.
- **60 fps** ≤ 16.7 ms, **30 fps** ≤ 33.3 ms, **playable** ≤ 50 ms, above that
  is over the project's bar (R5/R6/R10).
- The ramp is monotone if it is working: each stage adds elements, and every
  second stage adds a whole-frame pass (reflection, fog, overdraw).
- **Control** re-measures the last stage at a third of the canvas, so the number
  says what a reduced quality step buys.
- **look** is the real look that was selected, measured at full canvas in the
  same session — the ramp's abstract stages are read against it.

## HYPNOTIC — the yardstick, installed alongside

The comparison the project has owed since `docs/HYPNOTIC.md`: our numbers against
a program someone else already shipped. The owner's copy is
`files/HYPNOTIC-0.84.pkg`, 39,845,888 bytes, MD5
`cce3dd7de5a187ca250ab29411106b7a`, SHA-256
`286c070fce9ae22f0f24170e6064b9c6a145e6d16fab7d4e6e02eb1611beb84b` — both read
from the release asset and its own `SHA256SUMS.txt` on 2026-11-27.

**Licence:** HYPNOTIC is **GPL-3.0**. It is downloaded to run on the owner's own
console and observe, which copies nothing into this project. No code, preset,
texture or shader from it enters our source, and its package is not redistributed
with ours; it stays out of the repository.

Install it the same way (FTP to `/data/pkg/`, Package Installer, Hdd). Then, on
the same console in the same session:

1. Run the test kit's ramp first and note the last stage that held 60 fps and the
   last that held 30.
2. Open HYPNOTIC, play the same kind of music, and fill in the observation sheet
   in `docs/HYPNOTIC.md` §3 — one row per preset, ten seconds each.
3. Compare with the verdict vocabulary in §4: **predicted**, **predicted, with
   headroom**, **over-predicted**, **under-predicted**, **unexplained**. A
   disagreement is a finding, not a failure.

The point of the pairing is the sentence that ends the trip: which of our planned
looks are comfortable, marginal, or need a lower internal resolution — decided on
the console's own numbers, cross-checked against a program that already ships.

## What is verified where

Verified on the host (`make -C testkit host-run`, 2026-11-27): the whole walk —
ten stages, the control run, the selected look, the screenshot writer (11 BMPs),
the JSON (complete, parseable) and the report layout. The ramp measured 22–138 ms
across the ten stages at 1920x1080 on this machine; those are host numbers and
rank approaches only.

Verified at build: the package passes `tools/check-pkg.py` 19/19, including the
source hash inside `eboot.bin` and the two loader prx in `/app0/sce_module`.

**Not verifiable without the console:** the audio port, the renderer behind SDL,
the real frame times, whether the console finds the owner's music, and how the
looks read on a television. Those are what the trip is for.

## Staged for v1.01 — not built, not evidence

Three changes are written into `testkit.c` and **have not been compiled**: a
timed whole-file open (`song: open N ms, N MB, read ahead`), a page-cache
read-ahead of the next track on a second thread, and two timed warm frames drawn
before the library screen so a look's first-frame bake happens at startup
instead of under the viewer. `testkit.json` gains `warm` and `open` objects that
carry the three numbers. The package in `files/` is still **v1.00**; until this
is built, host-walked and gated, none of it is a claim.
