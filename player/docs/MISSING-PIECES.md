# Missing pieces — what only the owner can fetch

Written 2026-11-26. Everything here is a thing the project cannot obtain by research or by
local work: it needs the console, a file, a person, or a decision. Ranked by what it unlocks,
not by effort. Each entry says exactly what to get, where it comes from, and what question it
closes. **M9 K15** is the reason most of them matter.

## A. One console run, three probes (the big one)

The 45 ms intercept in `frame = paint + 2 x present` is either a serialised present turn or a
fill-rate cost, and the difference decides the whole 60 fps plan. One package, three probes,
about 60 seconds:

1. **Instrument check.** Does our `present` figure span a flip turn? It is measured in
   `src/main.c` around the present call; the probe logs the raw microseconds before and after
   the flip separately, so the number stops being self-referential.
2. **Falsifier.** A blank frame presented at 1x and at 4x into the same window. Same cost =
   a turn. Four times the cost = fill-rate, and the model is dead.
3. **Format test.** One frame painted through the current BGR888 -> ABGR8888 path and one
   drawn directly in ABGR8888, same content, MD5-identical output. If the direct one is
   materially faster, our paint cost is conversion, not shading.

What to send back: the log from `/data/Alpha PS4 test kit/`, plus whether the console was in
Boost Mode. Nothing else is needed.

## B. A base PS4, even briefly

Every number this project owns was measured on a Pro. The goal says the app must work on every
model, and the 62-82 ms figure may be a Pro figure only. One installation and one 30-second
music session on a base console - or a Slim - would say whether the frame model holds there,
and the same log format already records everything needed.

## C. Files only you have

- **`config.ini` as it stands on the console.** Not for the values (we know the defaults) but
  for the loaded key count: the startup line `config loaded ... (N keys, M missing, B bad,
  U unknown)` is our only migration sensor, and we have never seen it with a real user file.
- **`app.log` from any session that ran a video.** The 1.4 ms video figure came from an older
  log we no longer hold; with one video session we can re-derive it instead of citing it.
- **`shots/` from v111 or later.** The BMP captures are the only evidence of what the looks
  actually put on screen, and every visual judgement so far rests on host renders.

## D. A judgement, not a file

**How it looks on the television.** The console run was photographed on the Home and music
screens only. Liquid at step 2 (66.7 ms) has never been seen on a TV, and no log can answer
whether it looks right. One sentence from you - sharp enough, too soft, colours off - closes
an open problem that has been carried since v113.

## E. One artefact to settle a format question

A PS4 package whose DRM type is **not** `0xF` - for instance anything built with LibOrbisPkg
or PkgEditor at `DrmType.NONE`. Our own toolchain writes `0xF` unconditionally, so 86 of our
packages cannot test it. One such file answers whether header field `0x0C` duplicates the DRM
word at `0x70` or is a frozen legacy count. It is the last open question in the package anatomy
that is answerable at all.

## F. Not worth your time

- **12.52 symbol dumps.** They do not circulate; ps4libdoc stops at 9.00. NIDs hash the export
  name, so this cannot change a build decision - do not spend effort here.
- **Sony SDK documentation.** NDA material; anything claiming to be it is not to be handled.
- **Retail game packages.** We do not download or analyse unlicensed packages; the container
  is documented and measurable on our own builds.

## What I owe you before any of this

The **timer audit** (A1) I can do here, in code, without the console - it is reading how
`present` is bracketed in `src/main.c`. If it turns out the figure spans a turn boundary by
construction, then part of the 21.6 ms is the instrument and the model needs restating before a
single probe is built. That comes first, and it is mine, not yours.
