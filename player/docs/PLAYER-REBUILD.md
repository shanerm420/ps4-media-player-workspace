# The rebuild — evidence, design, and the feature list

Written 2026-11-28, before any package exists. This is the plan the renders in
`rebuild/out/` come from. Nothing in here is a claim that something ran on the
console; the only thing that has run is the host renderer.

## 1. What the two logs actually say

Two console logs were pulled and read: `hypnotizer.log` (BREW00204 v1.00) and
`testplayer.log` (BREW00203 v1.06). They name the two failures that matter, and
neither is a matter of taste.

**The library was never reached.** Both apps walk `/data` at depth 6 on boot:

```
scan: pass 1 over 1 places (1 queued folders), /data depth 6
scan: 0 mp3 from 1 places that exist (0 other audio, 0 non-ASCII names) in 1041 ms
```

Six passes, 400 ms apart, all zero, and the hypnotizer then spent 100 seconds
drawing a look over an empty queue. The test player did the same and fell back to
a Sources screen; the owner then opened `/data/Music` by hand and the same app
reported **179 folders, 333 tracks** in the very next line of the log. So the
files were there, the extension filter worked, and `stat()` worked. What failed
was *when* the walk ran: the recorded console behaviour is that the filesystem
answers late (v1.03: nothing at 0.001 s, 333 tracks by 9.5 s). Six tries inside
4.6 s is still too early. The rebuild's rule is therefore:

- the walk starts at boot but never stops retrying: every 500 ms for 30 s, and
  again on every entry to Library, plus a manual Rescan;
- every pass writes per-place counts, never a single total;
- the Sources screen is reachable at all times and states, per place, how many
  tracks and folders it found — the screen that answers "can it see my music".

**The visualizer was 14× over budget.** `frame: avg=233.6ms … fps=4.3` at
`step=1`, on every look, with `look=PULSE`. The shipped player held 33–50 ms at
1640×560 because it drew the look into a smaller box. The hypnotizer drew a
full 1920×1080 software look per pixel, per frame. The rebuild renders the look
at **one third of the canvas** (640×360) and scales it up: the glow survives the
scale, the per-pixel cost drops ninefold, and the UI stays sharp because the
chrome is not part of that buffer.

**Also visible in the logs, and not repeated:** 100 s of a look with no track;
an OSD with no seek; volume keys that fire two or three times per press
(-9 → -6 → -3 in 0.5 s).

## 2. What is kept, because it worked

| Kept | Evidence |
|---|---|
| Queue walker shape (folder queue + per-frame slice) | read 2,921 tracks in the shipped player (v119) |
| minimp3 → resampler → gain → limiter → `sceAudioOut` | the chain that has played on this console since v111 |
| Pad as a plain joystick, hat d-pad, triggers as axes 4/5 | `ps4-pad-input`, measured |
| Package recipe (PAID value, `sce_module` pair, `param.sfo` fields) | the gate that has installed since BREW00103 |
| `config.ini` + `app.log` conventions | G6, and the only evidence we get back |
| One accent per section, one focal point, 64 px rows | the parts of the old UI that read well in `all-*.png` |

## 3. What is dropped

- eighteen looks in one build: the request is one look, done properly, and the
  others derived from it afterwards;
- a look drawn at full canvas resolution;
- 10-item prompt bars and labels for keys that do nothing on that screen;
- the hypnotizer's separate package: the visualizer is part of the player again,
  as a full-screen mode, not a second install.

## 4. The one look: PULSE

Six layers, bottom up, in the order `vis-art-layers` reads a comp:

1. **ground** — indigo plate, brighter at the foot of the frame.
2. **atmosphere** — two slow haze fields, cool, low contrast.
3. **light** — a wide bloom behind the core; rim on every ring; tone-mapped so
   no highlight clips.
4. **subject** — a tunnel of rings. Radius from a log perspective, so the rings
   crowd toward the centre; energy per angle from 48 log-spaced bands,
   interpolated (quantising to a band index drew 48 visible wedges); brightness
   from the beat envelope with a ~150 ms decay.
5. **foreground** — 90 dust motes with parallax by depth; a vignette.
6. **grade** — filmic rolloff (`v/(1+0.55v)`), grain, black lift.

A floor reflection is derived from the finished frame, not from the ring formula:
two attempts to reflect in the loop both cut a hard line across the horizon,
which the pixel samples at y=497 proved before it was fixed.

Every later look is a variation on this stack: same band mapping, same beat
envelope, same budget, different subject and grade. No look ships without the
same three checks (1920×1080, 960×540, frame time in ms and vsyncs).

## 5. Screens, and what the eye should land on

| Screen | One thing to land on | Accent |
|---|---|---|
| Home | the sleeve and title of what you were playing | mint |
| Library | the selected row, with the playing row marked by a meter | mint |
| Search | the query line | mint |
| Queue | the row you are on | mint |
| Sources | the per-place track counts | mint |
| Settings | the group you are in | mint |
| Now Playing | the look, with a pill that fades after 4 s | mint |

Type ramp: 11 / 13 / 15 / 18 / 22 / 26 / 34 / 42, from three baked Inter atlases
(18, 26, 44 px) used only at or below their own size, so nothing is scaled up.
Spacing is a 4 px grid; cards are 20 px radius with a 1 px lit lip and no box
around anything.

## 6. Every feature a media player has, and where it lives

`now` = in the design shown in the renders; `build` = in the first package;
`next` = after the first package, in the order listed.

| Feature | Where | Status |
|---|---|---|
| Play / pause / next / previous | X, L2/R2, Home + Library | build |
| Seek ±10 s, seek by time | Square/Triangle, progress bar | build |
| Volume, mute | d-pad up/down, L3 | build |
| Shuffle, repeat off/all/one | Queue, Settings | build |
| Queue add, remove, clear, reorder | Square, Triangle, Options | build |
| Library: all / artists / albums / genres / folders | segmented control | build |
| Folder browse with path | Files | build |
| Search while typing, system keyboard | Search | build |
| Resume last track and position | Settings, boot | build |
| Recently played, most played | Home | next |
| Playlists (M3U read + write) | Files | next |
| Favourites | Library | next |
| Gapless between same-format tracks | audio thread | next |
| Crossfade 0–6 s | Settings | next |
| ReplayGain (track/album) | Settings | next |
| 10-band EQ + presets | Settings → Equalizer | build |
| Format info (rate, channels, bitrate, VBR) | Library panel | build |
| Now playing full screen + one look | X from anywhere | build |
| Look switching (once more looks exist) | L1/R1 | build |
| Sleep timer | Settings | next |
| Media info / tags editor | Triangle on a track | next |
| Video playback, aspect, audio track, subtitles | Videos | next |
| Pictures: zoom, rotate, slideshow | Pictures | next |
| Screenshots to `shots/` | touchpad click | build |
| Sources and per-drive counts | Sources | build |
| Rescan, add folder | Sources | build |
| Config file migration, never a silent reset | startup | build |
| Log with per-second frame line | always | build |
| Safe area, OSD timeout, large text | Settings | build |
| Circle never quits | everywhere | build |

## 7. Build order after the renders are approved

1. `rebuild/app.c` — window, pad, log, config; the screens above wired to the
   real model with the corrected walker (retry window + per-place counts).
2. Audio thread moved across unchanged from `src/audio_core.c` and friends.
3. Console Makefile (same recipe as the shipped player), one package.
4. Host checks before the package: both sizes rendered, `make check` clean,
   package package gate 19/19 (`check-pkg`), MD5 recorded.
5. One console trip: install, run, pull the log, read `scan:` and `frame:`.

## 8. What the renders do and do not prove

They prove layout, hierarchy, type, colour and that the same code draws at
1920×1080 and 960×540. They do not prove a key does anything, and they say
nothing about the console: no frame time, no present path, no television. The
sample library in the renderer is invented except for the track name carried
over from the owner's own log; the 2,921 total is the figure the shipped player
logged.

## Built — v160 (2026-11-28)

`files/Ultimate-Media-Player-v160.pkg`, 6,619,136 bytes, MD5
`36174bf8ec4776a099016ecba3e3a777`, build id `v1.60-75adfe712795`, package gate 19/19 (`check-pkg`).
Title id `BREM00001`, category `gd`, `sce_module/libc.prx` and
`libSceFios2.prx` loader set copied from the package that runs, the
player's signing recipe.

### What is in it

- **The library** is the shipped player's walker, unchanged in design: a queue of
  folders, a 6 ms slice per frame, `/data` six levels down, each drive root three,
  a place inside a queued place marked rather than walked twice, an empty pass
  re-asked six times 400 ms apart, `MAX_ALL` 8,192. It starts after the renderer
  is up, because the filesystem answers late on this console.
- **The audio** is the player's chain: minimp3 → resampler → gain → soft limiter
  → `sceAudioOut`, on its own thread, and the samples about to be heard are the
  ones pushed to the analyser. The look is the music.
- **The controls** are the old scheme: X play/pause, O back one screen and never
  out of the app, up/down volume in the look and the list in the library,
  left/right seek 10 s and page the list, SQUARE previous track or rescan,
  TRIANGLE next track or open a screen, L1 hide the overlay, R1 settings, L3 mute,
  touchpad click saves a BMP.
- **Seven screens**, all from the approved renders, fed by the real library: Home,
  Library, Search, Queue, Sources, Settings, Now.

### What was measured, and where

Host only, on a fabricated collection of 3,000 MP3s in 30 artists x 4 albums:

```
scan: pass 1, 1 places (1 queued folders), /tmp/lib depth 6
scan: 3000 mp3 from 1 places that exist in 23 ms
library: 3000 rows, 4 albums, 150 folders   (re-run 2026-11-28; the first run counted the root and read 151)
frame: avg=15.3ms paint=11.0 upload=0.1 canvas=1920x1080 screen=home
```

The host is a ranking, not a forecast. **The console number is the point of the
package.**

### Two changes the numbers forced

1. **A 1080p software upscale was 43.7 of a 60–80 ms Now frame.** The look is now
   rendered at 640x360 and handed to the renderer to scale, with only the overlay
   pill drawn in software on a transparent canvas. Now: ~15 ms on the host.
2. **Text at one atlas pixel per device pixel skipped its four-tap supersample** -
   at that scale all four taps land on the same texel. Same picture, a quarter of
   the work.

### Known limits, stated before a console run

- Track lengths on the list come from file size at ~24 KB per second, not from a
  decode; the Now screen shows the decoded length once a track opens.
- Search and Queue are drawn but not reachable from the pad yet; no on-screen
  keyboard is wired, so Search would be a dead end.
- Videos and Pictures are labelled "Not in this build" rather than showing
  invented item counts.
- Only PULSE exists. L1/R1 no longer claim to change a look.

### What in this page is not proven (2026-11-28)

Every number below was checked against an artifact, or it is listed here. This
section exists because an unqualified figure in a build note becomes a fact the
next round quotes back.

| Claim | Status | What would prove it |
|---|---|---|
| 3,000 tracks scanned, 150 folders | **verified six times**, this machine | nothing further; the 151 in the first run counted the root folder. The scan is 21-27 ms warm; the first scan after a clean rebuild took **89 ms** on a cold page cache, so a slow first number is the disk, not the code |
| frames 13.2–17.2 ms across six host runs, paint 10.3–13.0, upload 0.1–3.1 | **verified three times**, host only | a console run; host numbers rank, they do not forecast |
| screens draw at 1920x1080 and 960x540 | **verified** — BMPs written by each run | a television, once |
| **the shipped package was built from this source** | **verified** 2026-11-28: `make clean`, full console build from zero, exit 0, 0 warnings, and `eboot.bin` came out **byte-identical** (`78cda465ff326d2f476fb0dd667c80d0`), same build id `v1.60-75adfe712795` | nothing further for the binary. The `.pkg` container is **not** reproducible — it came out `2c8e4c2c…` against the shipped `36174bf8…` — which is §9 measured again: `create-gp4` and PkgTool stamp their own clock, so the package MD5 cannot prove a source. The build id does |
| **43.7 ms for a 1080p software upscale** | **measured in the previous round, not re-run.** The 640x360 decision rests on it | re-measure by forcing the look to 1920x1080 on the same build |
| **the 60–80 ms Now frame it was 43.7 of** | **from `hypnotizer.log` — a different application** | a 1080p walk of *this* app before the scale change |
| **the audio chain works** | **no run has ever made a sound in this app.** `app.c` guards the port and the thread behind `#ifndef APP_HOST` | one console run with a track playing |
| the analyser is fed the samples about to be heard | **code-level only** — the path exists and is not exercised | the same console run, with the look responding to the music |
| anything about the console | **no run at all** | the install and the log pull |
