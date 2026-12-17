# Complete as of 2026-11-29

This is the dated line this project stops at. It is a record of what was true on
2026-11-29, not a claim that nothing can be improved. The next round starts when
something built along these lines finds a flaw; until then, this is the state.

## The artefact

- **Package:** `files/Ultimate-Media-Player-v189.pkg`
- **Bytes:** 6,619,136
- **MD5:** `4faf1b22e08589b2698a0888a27292f5`
- **Build id:** `v1.89-4004e675532d` (read back out of `eboot.bin`)
- **Package gate:** 27/27
- **Rollback:** v188, `dd248bf5934a6f50689ed3d23489bb9b`

**This page was stale until 2026-11-29's documentation audit:** it still named
v173 and described the pre-rebuild tree (`src/vis_art.c`, eighteen looks). The
shipped app has been the `rebuild/` tree since v160, with **one** look, PULSE.
Both facts are recorded here rather than quietly replaced.

## What is proven, and where

Proven on the host, in this tree, by execution (v189, `rebuild/`):

- **Every screen opens.** 12 of 12 returned by their own handlers in one scripted
  run: Home, Music, Now, Search, Up next, Sources, Settings, Videos, Video,
  Pictures, Picture, Help.
- **Every mapped control does something.** 74 presses through the real input
  switch and the real d-pad block: X, O, SQUARE, TRIANGLE, L1, R1, L2, R2,
  OPTIONS, L3 and the touchpad, plus all four directions. SHARE and R3 are
  deliberately unmapped.
- **The consequences are logged:** next/previous by four different keys, volume,
  seek, overlay hide/show, search typing/deleting/clearing, queue shuffle and
  repeat in all four states, subtitle off/on, picture mode fit/fill/stretch,
  slideshow turning on and advancing by itself at 5.0 s, the manual's pages, a
  1920x1080 screenshot, and mute.
- **The play-order arithmetic,** which a desk with no audio thread cannot reach
  by pressing: the wrap at the end of the queue, repeat off stopping, shuffle
  keeping the current row first and losing or duplicating none. 9/9 checks.
- **The suite:** `make check` exit 0 — host audio/MP3/subtitle tests, package
  gate, the rule index, document links, the 39 playbooks, the visual register,
  mutation self-test 12/12, exam self-test and the routing audit. The rebuild
  adds its own gates: `make verify` 258 asserted behaviours, the rail test, the
  customization ledger 52/52, and `make sweep` as the whole slate.
- **Repeatability:** the rule is `make three-green` - walk plus the whole gate,
  three times, identical verdicts. The v189 tree passed it on 2026-11-29 with
  verdict digest `cba0b311c56347cf` three times, and three `make sweep` runs
  before that. A red pass or a differing digest is a defect, not noise: v188's
  third sweep failed on a single 47.7 ms timing sample and the gate that allowed
  it was repaired the same day (see `docs/LEDGER.md`).

Proven earlier, still standing: the audio path decodes and plays on the console
(v1.03 log: `song: open 63.8 ms`, `audio: port open=yes`, a track played to its
end), and the library scan reads the console's collection (v119: 2,921 tracks).

## Build repeatability, measured 2026-11-29

- **The console build is byte-reproducible.** Three clean builds produced the same
  `eboot.bin`, sha256 `ba96588008ce758c62b0bf4a…`, gate 19/19 each time.
- **The package container is not.** Its MD5 differs per build by design:
  `create-gp4` stamps `volume_ts` and PkgTool stamps `PUBTOOLINFO c_date`
  (`tools/buildstamp.py`). The source hash inside `eboot.bin` is what names the
  source, which is why the delivered v169 keeps build id `v1.69-e2c8f6fe3541`.
- **The host build is byte-reproducible too**, now: three builds hash
  `bf11b8492bbd…`. Before this date it embedded `__TIME__` (21 differing bytes,
  20 of them the build-id derived from it); the host recipe now receives the same
  fixed clock as the console, and because a recipe is excluded from the source
  hash by design, the shipped build id did not move.
- **All 46 render frames** are byte-identical across three runs of `make shots`.

## Themes

Seven rooms - Midnight, Ember, Forest, Coast, Rose, Mono and Daylight - chosen with Cross on
Settings and kept in `config.ini`. Every colour in the shell reads the current
skin, and `tools/check-contrast.py` fails the gate below 4.5:1 for every theme.
`docs/THEMES.md` holds the table, the measured ratios and the named gap (no
daylight theme yet).

## Compatibility

v170 logs the firmware string at boot. `docs/COMPATIBILITY.md` holds the matrix of
models, south bridges and firmwares, why the south bridge is not a userland axis,
and the rule that a row is filled only by a log from that console. Every cell is
`not tested` today.

## What is not proven

- **v169 has not run on a console.** No pad, decoder or audio port exists on the
  desk. The walk proves labels and handlers agree; it cannot prove the pad sends
  those numbers, that a film decodes, or that a track really ends.
- **Every claim about how it feels** — frame pacing, the fade of the chrome, the
  weight of a keypress — needs the television.
- **Anything about a base PS4.** No row exists; see `docs/HARDWARE-TESTS.md`.

## What it knowingly does not do

Named here so their absence is not mistaken for an oversight: ID3 tags, DLNA,
audio resume, playlists, favourites, gapless, crossfade, ReplayGain, FLAC/AAC
decode, picture zoom/rotate/EXIF, embedded subtitle and audio-track selection
(the OpenOrbis AvPlayer stubs expose no pull path), MKV/AVI/TS, network streams,
4K/HDR, 360/VR, sleep timer.

This is a complete media player for what the PS4 homebrew stack can reach today,
not a feature-for-feature equal of VLC or Kodi. The comparison and the reason for
each gap is `docs/FEATURE-AUDIT-2026-11-28.md`.

## The gate, to reproduce this record

```
sh tools/host-walk.sh                  # fixture library
make three-green                       # walk + full suite, three times, identical
```

Three consecutive green runs of both, with identical results, is the condition
this record was written under.

## When this reopens

A flaw found by building something along these lines reopens it, and only that:

1. Write the failure into `MANIFEST.md` §2, the problem appendix and
   `docs/LEDGER.md` before changing code (`record-before-repair`).
2. Fix the cause, not the check.
3. New package, new `vNNN`, never a second build under this version.
4. Three consecutive green runs again, then a new dated record replaces this one.

## Closing remarks

The thing that made this round different was not another audit; it was making the
app press its own buttons and reading what it said. Four defects came out of that
which no amount of reading had found, including one that shipped: the mute key
was on a button the console calls SHARE. The lesson is now a playbook
(`control-walk`), the failure is museum case **M11**, and the rule "three green
runs, not one" is enforced by the set rather than remembered.

What is left is the part only the television can answer. That is not a gap in the
work; it is the boundary of the desk, and it is written down rather than implied.
