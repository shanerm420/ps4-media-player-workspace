# PS4 Hypnotizer — the visualizer as its own package

`files/PS4-Hypnotizer-v1.00.pkg` · 6,619,136 bytes · MD5 `e23a520276deee2e4edb12df2985b5b4`
· build id `v1.00-b4bcb4e44354` · title id **BREW00204** · category `gd`

## Why this package exists

The owner, 2026-11-28: *"just build hypnotizer as its own package with the tools
you need to log what you need built in you're making this overcomplicated it
didn't even need the MP3 player"*.

The library screen, the search keyboard and the folder browser were the parts
that got in the way. This package is the picture: it starts, finds the music,
plays it and fills the screen. Nothing is asked of the owner.

**It is not HYPNOTIC.** The real app is GPL-3.0, was never redistributed, and
cannot stand in for this: its own published source says no clean-checkout build
(OpenGNM, PSBC, glslang and `libjbc` are not in the snapshot), and this console
answers `0x8094000F` (NOT ALLOWED) when one `gd` application launches another —
proven with three launch routes in one millisecond (v1.03 log, 2026-11-28). So
the look is our own, drawn by our own renderer, in its own package.

## What it does, in order

1. Opens `/data/Alpha PS4 test kit/hypnotizer.log` in `w` (each launch starts a
   fresh log — pull it before relaunching).
2. Starts SDL, the renderer and the audio port, then starts the walk **after**
   the renderer is up: this console's filesystem answers late (v1.03 read nothing
   at 0.001 s and 333 tracks by 9.5 s), so nothing is asked of it at boot.
3. Walks the library with the shipped player's own design — a queue of folders
   and a 6 ms slice per frame, `/data` six levels deep, each drive root three
   levels, a place inside `/data` marked `under /data` instead of walked twice.
   The look draws while it runs, and the OSD counts tracks and folders.
4. Plays the first track the moment the walk finishes, through the player's own
   chain: minimp3 → resampler → 48 kHz → gain → soft limiter → `sceAudioOut`.
   The samples about to be heard are the samples analysed, so the picture is the
   music.
5. Draws **PULSE** — the tunnel, the orb and its reflection — full canvas, and
   keeps drawing. A track that ends moves to the next one.

## Keys

| Control | Action |
|---|---|
| X | pause / resume (or start the first track) |
| L2 / R2 | previous / next track |
| SQUARE / TRIANGLE | back / forward ten seconds |
| Up / Down (d-pad) | volume, 3 dB a press |
| L3 | mute |
| L1 / R1 | previous / next look (eighteen) |
| OPTIONS | quit |

Circle does nothing, as the project's rules require. The OSD — track name,
time, position, look — shows for four seconds after any input and while the walk
is running, then leaves the screen alone.

## What it writes, and what to read

`/data/Alpha PS4 test kit/hypnotizer.log`:

```
scan: pass 1, 1 places (1 queued folders), /data depth 6
scan: 2921 mp3 from 1 places that exist (0 other audio, 0 non-ASCII names) in 1840 ms
place /data                    1840 files  372 folders  2921 mp3    0 other
place /mnt/usb0                not present
song: open 63.8 ms, 4.73 MB -> /data/Music/.../track.mp3
song: hz=44100 ch=2 bitrate=128kbps est=310.5s container=mp3
ui: play track 1/2921  track.mp3
frame: avg=... p95=... max=... fps=... look=PULSE style=3 step=1 track=1/2921 pos=...
```

- `scan: N mp3 from M places` is the whole library question in one line.
- `place … not present` names a root that did not exist this run.
- `song: open` is the whole-file read, timed.
- `frame:` is one line a second: how long a frame took (avg/p95/max), the quality
  step the ladder settled on, and the position. Step 2 or 3 means it trimmed the
  canvas to hold the budget.

`hypnotizer-tracks.txt` beside it is every path found, in the order played.
Pull both with the console's own tool:

```
python3 tools/testkit-pull.py <console-ip> --hypnotizer
```

It prints the walk, what played and the worst frame, and writes `REPORT.md`.

## What was checked, and what was not

Checked here, on the host build (`make host-run`):

- the walk over a fabricated 200-track tree (40 artists × 5 songs): `200 mp3`,
  1 ms, every other root reported `not present`, 200 paths written;
- PULSE and LIQUID both rendered at 1920x1080 and looked at, and the OSD read
  correctly over the dark corner;
- the log and the track list, and the pull tool's report on them.

**Not checked:** anything on the console. The package has never been installed.
The host frame times (60–69 ms) are this machine's and rank approaches only;
they are not a prediction of the console's.
