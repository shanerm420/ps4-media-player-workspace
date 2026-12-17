# Hardware tests — what has run, what has not

The procedure and the row template are `docs/skills/hardware-test-log.md`. This
file is the register: **pending**, **blocked**, **done**, newest first in each.

The one rule that makes it worth keeping: a sentence in a report may not be a
level higher than a row here. Built → verified in build → verified on hardware.

**A row ages.** A row is *current* on the firmware and the package it names. When
either moves it becomes **stale** — a distinct state, not a failure — and no
release note may lean on a stale row. The reason is in `docs/TRADE.md` §6: skill
and evidence both decay when unused, so re-derive at a quarter of the interval the
claim has to last. Nothing in this register is older than 2026-11-25; that is the
whole point of the pending list below.

---

## Pending — built, nobody has run it

Every row in this section is **decided** in the sense of
`docs/skills/crossing-gate.md`: acted on, unverified, worth shipping, with the
settle condition written down and the settler named. A row without both is a
wish and does not belong here.

### Test kit v1.00 — the ramp, the looks and the music, in one run

Added 2026-11-27. Package: `Ultimate-PS4-Test-Kit-v1.00.pkg`, 6,619,136 bytes,
MD5 `dc5db79da6399d598b019c07014f25de`, build id `v1.00-17b8b2ad555d`. Console:
the owner's Pro, 12.52, GoldHEN v2.4b18.14. Settle condition: the report screen
is reached, `testkit.json` says `complete: true`, and the folder is pulled with
`tools/testkit-pull.py`.

1. **The library fills** — the list shows the console's MP3s and a song plays
   with sound. The log's `library:` line states the count and every root tried;
   the `song:` line states hz/channels/bitrate. If a name shows as `??????`, the
   log's non-ASCII count says whether the bytes arrived mangled or the font lacks
   the glyphs.
2. **The look is full screen and moves with the music** — TRIANGLE walks the
   looks, CROSS pauses (the picture settles), CIRCLE returns to the list.
3. **SQUARE runs the ramp** — ten stages, each `begin` line carrying its counts,
   the report panel filling in, the last stage reached or the run stopped by the
   400 ms rule. The screen must end on `TEST COMPLETE`.
4. **Read the two numbers the trip exists for** — the last stage inside the ceiling and
   the selected look's frame time, then whether the third-canvas control is
   about 0.4 of the full number (the reduced-canvas fallback working).
5. Pull everything with one command and keep `REPORT.md`.
6. Then, same session, HYPNOTIC 0.84 for the comparison in `docs/HYPNOTIC.md`
   §3/§4. A disagreement between the sweep and the observed preset behaviour is
   a finding, and the vocabulary for it is written there.

### v157 — the round-9 looks, and the guard that keeps them inside the limit

Added 2026-11-27. Package: `Ultimate-Media-Player-v157.pkg`, 6,619,136 bytes,
MD5 `ffa271980ac4b6ed8bc4e6c3b2197eab`, build id `v1.57-b677793957ba`. Console:
the owner's Pro, 12.52, GoldHEN v2.4b18.14. Settle condition: the looks seen on a
panel, the FAST FLASHING row flipped and survived, `app.log` pulled.

1. **The looks are the remastered ones** — eighteen worlds, none a flat wash, none
   a wireframe. TRIANGLE cycles; every look should read as a place, not a pattern.
2. **Settings → PLAYBACK → FAST FLASHING** reads `REDUCED`. Cross flips it (so do
   Left and Right), the value changes to `ALLOWED` immediately, and it is still
   `ALLOWED` after a restart — i.e. `config.ini` gained `[ui] flash_guard = 0`.
3. **With REDUCED the rooms calm down**: attacks soften, nothing strobes. With
   ALLOWED the same looks hit harder. The difference must be visible, or the guard
   is not reaching the model.
4. Pull `/data/ultimate-ps4-media-player/app.log` and send the `quality step` and
   per-second `paint`/`flush`/`pres` lines — the host numbers below are rankings,
   not console numbers.

Host frame times for all eighteen, fastest of three runs, 1920x1080, step 1
(`files/bench/visualizers.txt`): DANCE 2 **22.15**, DANCE 3 **23.16**, DANCE
**23.48**, WORM **24.79**, RAVE DJ **25.43**, WINDMILL **25.71**, SPECTRUM
**28.09**, ORBIT **28.39**, FLAG **28.98**, SCOPE **31.31**, WAVEFORM **31.64**,
BLOCKS **33.02**, PULSE **36.59**, MIRROR **36.85**, NEON **38.09**, TESSERACT
**38.54**, RADIAL **42.19**, LIQUID **53.00**.

**LIQUID is the one over the bar at 53.00 ms** and this row does not hide it: with
the guard on its flash area is inside the limit, but its frame cost is 3 ms over
the ceiling before any console factor (`docs/AAA-BAR-2026-11-30.md`). Whatever the console says about it
settles whether that is a step-down question or a rewrite.

Not ported with the renderer: the **photosensitivity notice**. Its ack key was
removed rather than shipped dead. A viewer therefore meets these looks with no
notice on screen; the reduced state is the safeguard, and disclosure is the next
piece of this work rather than a claim already made.

### v156 — the escalating graphics test

Added 2026-11-27. Package: `Ultimate-Media-Player-v156.pkg`, 6,619,136 bytes,
MD5 `cf1103b19f51ab8e6cca10a779b77f73`, build id `v1.56-7dba4da7c93c`, made by
`make DIAG=1`. Console: the owner's Pro, 12.52, GoldHEN v2.4b18.14. Settle
condition: the screen holds `TEST COMPLETE` — or the console stops and the log
names where — and `app.log` is pulled.

One look, ten stages, music-driven the whole way through the same `vis_push()`
the decoder feeds. The counts double and a whole-frame pass is added every second
stage, so the cost climbs in named steps instead of arriving as one anonymous
flood. Left column is the host reading at 1280x720 from `files/diag/host-ramp.log`
— a ranking, not a console number:

| stage | bars | glows | spheres | beams | stars | extra passes | host avg | what it adds |
|---|---|---|---|---|---|---|---|---|
| 0 | 32 | 4 | 2 | 4 | 200 | — | 16.3 ms | sky, one light, a few bars |
| 1 | 64 | 8 | 4 | 8 | 400 | — | 15.2 ms | twice the bars and lights |
| 2 | 128 | 16 | 8 | 16 | 800 | reflection | 21.0 ms | plus a reflection pass |
| 3 | 128 | 16 | 8 | 16 | 800 | + fog | 26.7 ms | plus a fog pass |
| 4 | 256 | 32 | 16 | 32 | 1,600 | + fog | 27.1 ms | twice everything |
| 5 | 256 | 32 | 16 | 32 | 1,600 | + 1 overdraw | 27.8 ms | plus one full-canvas overdraw |
| 6 | 512 | 64 | 32 | 64 | 3,200 | + 1 overdraw | 37.1 ms | twice everything again |
| 7 | 512 | 64 | 32 | 64 | 3,200 | + 2 overdraws | 35.6 ms | plus a second overdraw |
| 8 | 1,024 | 128 | 64 | 128 | 6,400 | + 3 overdraws | 45.0 ms | four times the elements |
| 9 | 2,048 | 256 | 128 | 256 | 12,800 | + 4 overdraws | 74.6 ms | past any sane budget |

The ladder is monotone from stage 1 on; stage 0 reads higher than stage 1 (16.3
against 15.2) because it pays first-touch costs on a canvas nothing has drawn to
yet. That is warm-up, not a cheaper picture, and it is the reason a ladder is read
over ten stages rather than two.

What the boot writes, all under the `diag` tag, in one log:

| line | what it answers |
|---|---|
| `diag stage=N begin bars= glows= balls= beams= stars= reflect= fog= overdraw= canvas= note=` | written **before** the stage draws, so a crash inside it still names the stage and every count on screen |
| `diag stage=N tick frames=… ms=…` | a progress pulse every 8 frames, so a hang is visible as a stage that started and stopped ticking |
| `diag stage=N end frames=24 avg= p95= max= in-budget\|OVER-50` | the stage's cost once it completes |
| `diag control stage=N full= third= ratio=` | the same stage at a third of the canvas: separates "this console is slow" from "this draw is expensive" |
| `diag video open/done …`, `diag video SKIP …` | the decoder with a surface, audio frames read, blocks pushed — or the roots it tried, by name |
| `diag memory vis_peak=…` | the canvas high-water mark that G1 is stated against |
| `diag TEST COMPLETE stages_run= last_stage= stopped= elapsed=` | the run finished rather than died |

Three things this row does not claim: that the numbers are good, that the picture
looks right on a television, and that it will finish — the whole design accepts
that it may not, which is why the counts are written before the draw and the log
is fsynced per line.

### v155 — the one-trip diagnostic (superseded by v156)

v155 measured the same question as a matrix (3 steps x 19 = 57 cells) and was
never installed. v156 replaced it because a matrix answers "what does each look
cost" while this asks "where does the console stop", which is the question the
next port needs answered. v155's row is kept below for its log-line table.

### v155 — the one-trip diagnostic

Added 2026-11-27. Package: `Ultimate-Media-Player-v155.pkg`, 6,619,136 bytes,
MD5 `3e7a4a682f2d9ec30b6c2bdb42ebceed`, build id `v1.55-102dfe76cbb8`, made by
`make DIAG=1`. Console: the owner's Pro, 12.52, GoldHEN v2.4b18.14. Settle
condition: the walk completes and `app.log` is pulled. This row exists because
every number the project needs is a console number and fifteen packages have
never run.

What the boot writes, all under the `diag` tag:

| line | what it answers |
|---|---|
| `diag begin …` | canvas, steps, frames per cell, the budgets it judged against |
| `diag cell step=N … floor …` | the empty-frame floor at that step — the number every other cell is read against (R20) |
| `diag cell step=N style=S name=… canvas=WxH frames=n avg/p95/max` | one look at one step. `(cut)` means the cell was too slow to sample fully and its `frames` count is smaller |
| `diag step=N … worst= … over50=` | how many of the eighteen miss the ceiling at that step |
| `diag thermal ref=0/SPECTRUM …` | G5: the same look at the start and the end of the run. Above +5% is a sustained-clock question, not a number to smooth |
| `diag video open/done …` | the decoder, the frame cost with the surface, audio frames read and blocks actually pushed to the port |
| `diag video SKIP no playable file …` | no file under any root — names every root it tried |
| `diag memory vis_peak=…` | the visualizer canvas high-water mark, the number G1 is stated against |

Three things this row deliberately does not claim: that the numbers are good,
that any look looks right on a television, and that the video row will exist —
the last depends on a file being on the console, and a missing file is logged as
missing rather than passed over.

### v154 — the palette, the prompt row and the theme key

Added 2026-11-27. Package: `Ultimate-Media-Player-v154.pkg`, 6,619,136 bytes,
MD5 `370cecaa5504b1e15ec2e39ebf6f3df9`, build id `v1.54-05985f0add23`.
Console: the owner's Pro, 12.52, GoldHEN v2.4b18.14. Settle condition: these four,
and the log pulled.

*(v154 is superseded by v155, which carries these corrections unchanged; the
checks below are still the checks, and they ride along in the v155 run.)*

1. **Music's prompt row reads `X PAUSE · L1 PREV · R1 NEXT`** — no `SQ SHUFFLE`
   anywhere on that screen, and L1/R1 actually walk the track list.
2. **Square on Home changes the whole family in one frame** — rail ring and fill,
   the active tab, the row wash and the value accents all move together, on all
   six screens. This is the check the palette wiring exists for; if the rail stays
   blue while the tabs move, the wiring only reached half the screens.
3. **Settings → Theme** shows the live skin's name and its computed contrast, and
   changing the skin changes no layout anywhere — only colour.
4. **The app opens on the skin the config file names**, including index 5
   (COAST). Before v154, `theme = 5`…`15` was accepted and silently drew SMOKE;
   now the key refuses anything past the last skin and the startup line says so.
5. **OBSIDIAN's micro text is legible** — page notes, key prompts and every
   `faint` label, on the biggest screen, at seating distance.

### v153 — the player, three checks from the v153 round

Package: `Ultimate-Media-Player-v153.pkg` (or the next build), 6,619,136 bytes,
MD5 `7b4ec619a4c8297e78d24412acbf5e5d`, build id `v1.53-0229caa0377f`.
Console: the owner's Pro, 12.52, GoldHEN v2.4b18.14.

1. the two-rank masthead reads the same on **Home, Files and Archive**
   (ULTIMATE leads, PS4 MEDIA PLAYER is the descriptor under it);
2. **Up/Down steps the four Archive chapters** and lights the matching tab;
3. **Cross opens a drive** in Files, and Circle comes back out to Files.

Closes when: a row exists naming those three and what was seen. Pull
`/data/ultimate-ps4-media-player/app.log` with the run.

### v154 — Settings: nine pages

Added this round. Package: the next build.

1. **L1 / R1** step the nine pages (General, Audio, Video, Pictures, Browsing,
   Network, Playback, Theme and Appearance, About and Diagnostics) and the H1
   names the full page;
2. **Up / Down** wrap inside the page and never reach a row the page does not
   draw;
3. every value row steps and **persists** (`config.ini` keeps it after a restart,
   `bad 0`, `unknown 0` on the load line);
4. the **Theme** page's preview follows the skin as it steps, and the contrast
   figure changes with it;
5. at 960x540 the page tabs and the row labels are legible on the panel.

Not tested and not claimed: per-element colour overrides (not implemented; the
page says `OVERRIDES NONE`), and any custom theme beyond the six skins.

### v154 — Pictures: the detail pass

Added this round. Package: the next build.

1. the metadata strip under the plate matches the file (resolution, position,
   fit, zoom, rotation, color order);
2. with **no pictures** the screen says so, with no sample title;
3. a **63-character filename** clips once at 960x540 instead of overflowing;
4. focus is visible on the first and the last thumbnail, and Circle backs out.

### Earlier, still pending

- **Any visualizer, on a television** — the eighteen looks have been rendered on
  the host and never seen on a panel (the standing blocking question).
- **BREW00103** — the GPU-clock slope probe, built 2026-11-24, unrun on purpose.
- **The PS4 web browser homebrew** — not built yet.
- **PS4 XFCE Linux desktop** — build-verified, never booted on a console.

---

## Blocked

| what | blocked by | unblocks it |
|---|---|---|
| any player row for v140-v154 | the packages have not been taken to the console | one FTP upload to `/data/pkg/` and one Package Installer run |
| base-model rows | only a Pro is in the loop | access to a base PS4, or an owner report from one |

### The base block — not tested, and never filled with a Pro number

There is no base-PS4 row and there will not be one until a base or Slim console
runs this package. The gap is kept visible here rather than left as an empty
space, because an empty space reads as "fine":

| field | value |
|---|---|
| console | base PS4 (CUH-12xx) or Slim — **not tested** |
| firmware | — |
| package | — |
| what to run | the same package, same steps and same file as the Pro row it is compared with (`cross-model-testing` §1) |
| what to record | frame ms **and** vsyncs per screen, the quality step reached, first decoded frame, input latency in frames, worst frame, first vs last 60 s |
| what it may not be | a number borrowed from the Pro, from public specs, or from another project's port |

The comparison rule is `docs/skills/cross-model-testing.md`: no ratio from one
row, no ratio across different quality steps, three runs and medians. Until this
block has a row, every release note says **"not tested on base"** — which is a
complete and honest sentence.
| frame time of any look at the step the console runs | the same console trip | one run with `app.log` pulled |
| per-element theme overrides | the feature itself | a design pass on the Theme page, then code |

---

## Done

Nothing has been promoted since this register began, and on 2026-11-27 this was
still true — which is the largest open item in the project, not a footnote.

The most recent console run of any kind is **PS4 Test Player v1.01,
2026-11-27** — the row immediately below: 7 tracks, sound at
`44100 Hz 2 CH 120 KBPS`, photo evidence. For **the player itself** the last
console evidence is **v138, 2026-11-25 23:09:05**: the app started, drew the
home screen, and the pad stopped answering — one screen, and its package is not
archived in this copy. Those are two different applications
(`BREW00203` against `BREM00001`), and this paragraph used to say "the last
console evidence of any kind" while its own next subsection documented the
later run. Corrected 2026-11-28. The full earlier history (the BREW
probes, the v112 and v119 run lines) is in `MANIFEST.md` §2 and §4 and is not
copied here.

### PS4 Test Player v1.01 — first run with music on the drive (2026-11-27)

Package: `PS4-Test-Player-v1.01.pkg`, MD5 `02d024e1cf585304f9d3786e9b060002`.
Console: the owner's, via GoldHEN, drive plugged in. Evidence: the owner's photo
of the running app.

**What it proved, and it is the first console number this app has:**

- The library fills — **7 tracks** — and a track plays with sound:
  `Dizzy Wright - Killum With Kindness.mp3`, `44100 Hz  2 CH  120 KBPS`,
  `TRACK 4/7`, the seek bar advancing (0:04 of 3:33). The scan, the folder
  order, minimp3, the resampler, the limiter and `sceAudioOut` all work on
  hardware. v1.00's `0 TRACKS` is therefore not the audio path.
- The transport screen draws what it should: title, format line, bar, both
  times, volume, repeat state, track index, and the key prompts.

**What it did not do:** R3 answered `HYPNOTIC NOT LAUNCHED - rc 0x80940005`
(`SCE_LNC_UTIL_ERROR_INVALID_PARAM`). v1.01 had passed a null parameter block
and never initialised the launcher. v1.02 supplies initialisation, the signed-in
user, the app-id lookup and a filled `LncAppParam`, and logs each one.

**Still unknown after this run:** the search keyboard, mute, shuffle, repeat,
seek, volume keys, the rescan, and every step of the v1.02 launch. Settle them in
the next session and write the numbers here.
