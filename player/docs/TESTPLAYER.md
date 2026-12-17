# PS4 Test Player (BREW00203)

A plain music player for the console: every song it can find, every control a
player needs, and nothing drawn over the music. Its only "visualizer" is
HYPNOTIC, which it opens by title id — HYPNOTIC is never linked, bundled or
copied (GPL-3.0; see `files/hypnotic/INDEX.md`).

- Package: `files/PS4-Test-Player-v1.06.pkg`, 6,619,136 bytes,
  MD5 `7fbaa4e21a820cfd09af3ae6e9d7af56`, build id `v1.06-825868706203`,
  package package gate **19/19** (`check-pkg`) (`check-pkg`).
- Superseded: `files/PS4-Test-Player-v1.05.pkg` (MD5
  `2923f33c582144100fec70da79ba516c`) — built to ask the filesystem again while
  the library was still growing, but the walk it repeated was the wrong walk;
  `files/PS4-Test-Player-v1.04.pkg` (MD5
  `25ff9365a3e7337f51127eb693831cdf`) — it ran on 2026-11-28 and played, but its
  re-scan only fired when the library was **zero**, so a partial listing was
  final; then `files/PS4-Test-Player-v1.03.pkg` (MD5
  `40cc51ac4e09b2ce086572dd37e09566`) — it ran on 2026-11-28, was refused with
  `0x8094000F`, and its own log is what v1.04 is built on; then
  `files/PS4-Test-Player-v1.02.pkg` (MD5
  `fef4db591bbfbefd92f4018824c8d341`) — the first attempt at the launch
  contract, never installed; `files/PS4-Test-Player-v1.01.pkg` (MD5
  `02d024e1cf585304f9d3786e9b060002`) — it found and played the music but the
  HYPNOTIC launch was refused; `files/PS4-Test-Player-v1.00.pkg` (MD5
  `17d75a737bf4989eec364ef7291f45b7`) — it found **0 tracks**.
- Source: `testplayer/player.c` (one file) and `testplayer/Makefile`.
- Title id **BREW00203**, category `gd`, the player's signing recipe.

## What the console said (v1.01, 2026-11-27)

The owner's photo of the running app answered the two questions the project had
been carrying:

- **The library works.** Seven tracks, and one of them playing:
  `Dizzy Wright - Killum With Kindness.mp3`, `44100 Hz  2 CH  120 KBPS`,
  `TRACK 4/7`, seek bar running. The scan, the folder order, minimp3, the
  resampler and `sceAudioOut` are console-proven. Whatever v1.00's `0 TRACKS`
  was about, it is not the decode chain or the audio port.
- **The HYPNOTIC hand-off was refused:** `HYPNOTIC NOT LAUNCHED - rc 0x80940005`.
  That code is `SCE_LNC_UTIL_ERROR_INVALID_PARAM` in the console's own error
  table. The app had passed `sceLncUtilLaunchApp(title, NULL, NULL)`: a null
  parameter block, a launcher never initialised, no user id. The console was
  rejecting the request's *arguments*, not the idea.

## What the console said (v1.03, 2026-11-28 — from its own log)

The owner pulled `/data/Alpha PS4 test kit/testplayer.log` (29,800 bytes) and the
run is no longer a guess. Three separate things were answered.

**1. The launch is refused with `0x8094000F`, which is `NOT ALLOWED`.**

```
[ 23.516] ui: hypnotic: sceLncUtilInitialize rc=0x00000000
[ 23.516] ui: hypnotic: sceUserServiceGetInitialUser rc=0x00000000 uid=0x11BBD17D
[ 23.516] ui: hypnotic: sceLncUtilGetAppId rc=0x8094000F appid=0x00000000
[ 23.517] ui: hypnotic: sceLncUtilLaunchApp(size=32) rc=0x8094000F
[ 23.517] ui: hypnotic: sceLncUtilLaunchApp(size=24) rc=0x8094000F
[ 23.517] ui: hypnotic: sceSystemServiceLaunchApp rc=0x8094000F
```

The launcher initialises, the player is signed in, and then the console refuses
**the lookup and all three launch routes in the same millisecond**, before it can
have read the parameter block or the argument vector. `0x8094000F` is
`SCE_LNC_UTIL_ERROR_NOT_ALLOWED` (psdevwiki `Talk:Error_Codes`, airpsx
`LncAppErrorType.hx`, the PS5 error table). So the two arguments v1.03 was built
to test — the argv vector and the 24-vs-32-byte block — were never the problem,
and a signed `gd` application on this firmware cannot start another title. That
is the limit `MANIFEST.md` §10 named in advance; HYPNOTIC is opened from the home
screen.

**2. The library was there all along, and the boot scan could not see it.**

```
[  0.001] scan: 17 places to look, 2 present
[  0.001] scan: /data/Music             0 files,    0 folders, 0 mp3, 0 other audio
[  0.001] scan: /data                   0 files,    0 folders, 0 mp3, 0 other audio
[  0.001] scan: 0 mp3 from 2 places that exist  in 1 ms
[  9.547] ui: open dir /data/Music -> 179 folders, 333 tracks
```

Seventeen places searched in **one millisecond**, `/data` reported as existing
with **zero** folders in it, and nine seconds later the same program opened
`/data/Music` and found **179 folders and 333 tracks**. `stat()` answered and
`readdir()` returned nothing, because the scan ran at 0.001 s — before
`SDL_Init`, before the video and pad modules. This, not a missing drive, is why
the app opened the Sources screen on every launch and why the list held one song
(`TRACK 1/1`, the folder the owner had opened by hand). The music is on the
console's own drive at `/data/Music`.

**3. Playback is solid.** `song: open 63.8 ms, 4.73 MB`, the 5:10 track played to
`song: reached the end` at 329 s and repeated, and the audio port opened
(`audio: port open=yes`). The photo's `44100 Hz  2 CH  128 KBPS`, `VOLUME -6.0 dB`
and `RPT ALL` all match the log.

## What v1.04 changes

Two repairs, both of them what the log named:

- **The scan runs after the renderer is up, not before `SDL_Init`**, and if a
  place that exists still yields no tracks it asks again up to three times,
  400 ms apart, logging each attempt. The boot library is the thing the owner's
  brief is about, so it is no longer allowed to be decided by a filesystem that
  has not answered yet.
- **`0x8094000F` is answered once, in words.** The code is in the meaning table
  as `NOT ALLOWED`, and a refusal at the lookup now stops there: the other two
  routes cannot succeed when the console refused before reading its arguments.
  The screen says `HYPNOTIC BLOCKED BY THE PS4 - OPEN IT FROM THE HOME SCREEN`.
- **Messages stay up for 12 s**, not 4. The owner missed `0x8094000F` entirely.

## What the console said (v1.04, 2026-11-28 — from a photo)

The owner photographed the running v1.04. Three things are now console facts
about this build, and one question is still open.

- **It starts and plays.** `44100 Hz  2 CH  128 KBPS   PLAYING`, the seek bar at
  `0:31` of `6:06`, `VOLUME -6.0 dB`, `RPT ALL`. The moved scan does not keep the
  app off the player, which is what v1.04 was built to stop.
- **The refusal is written in words now.** The yellow line reads
  `HYPNOTIC BLOCKED BY THE PS4 - OPEN IT FROM THE HOME SCREEN` — v1.04's single
  honest sentence, where v1.01–v1.03 produced a hex code the owner could not
  read in four seconds. It now holds for 12 s.
- **The queue he played held 7 tracks** (`TRACK 1/7`). That is the list he
  started from, not the size of the library: the header line
  (`N TRACKS   M ROOTS`) is outside the photograph.
- **Still open: whether the boot scan now finds the 333 tracks.** The photo
  cannot say. `/data/Alpha PS4 test kit/testplayer.log` from this run can, and it
  is erased by the next launch — pull it before starting the app again.

## What v1.05 changes — one condition, no rebuild

The player was never rebuilt. v1.04's own retry loop read:

```c
for (k = 0; k < 3 && s_all_n == 0 && s_roots_tried > 0; k++)
```

`== 0`. So the app asked again only when it found **nothing**. The console's
filesystem answers `readdir()` a little at a time while `/data` mounts — that is
what the v1.03 log shows at 0.001 s, and it is what a partial listing looks like
seven seconds in: a real answer, with part of the drive in it. Seven tracks is
not zero, so the loop exited, the header said 7, and the other 326 songs were
never looked for.

v1.05 changes that condition and nothing else:

- it re-asks up to 20 times, 400 ms apart, and keeps going **while the count is
  still changing** — it stops when two consecutive passes return the same
  non-zero count, which is a library that has stopped growing;
- an empty answer still gets six passes before the Sources screen opens;
- the whole wait is capped at eight seconds;
- each pass is logged as `scan: retry n`, so the next log says whether the
  library grew and where it stopped growing;
- the screen says `LOOKING FOR YOUR MUSIC  /  PASS n  /  n TRACKS SO FAR` between
  passes instead of showing black for eight seconds.

Everything else — the audio chain, the screens, the controls, the signing recipe,
the layout — is v1.04 byte for byte.

## What v1.06 changes — the walk the shipped player already uses

The owner, 2026-11-28: *"I have about 3,000 songs just under so whatever you're
doing it ain't right you lost everything that made the old media player work."*
He is right, and the record says so: the shipped media player logged **2,921
tracks** from `/data` on this console on 2026-11-25 (`MANIFEST.md` §2, v119).
The collection was never 333 songs. The test player never read that library at
all — it was given a **second, different scanner**, one blocking recursion at
boot, and v1.04 and v1.05 kept adding retries to the wrong component instead of
putting the working one back.

v1.06 puts it back. The library is now read the way `src/main.c` reads it:

- **a queue of folders and a slice of work per frame** (`walk_start`,
  `walk_slice(12)`), not one recursive call that must finish before the first
  frame. Nothing waits for the filesystem; the list fills in while folders are
  read, and the header says `READING FOLDERS` until it is done.
- **`/data` six levels deep**, which covers `/data/Music/Artist/Album/song.mp3`
  (three) and everything the four levels in the shipped player reached; each
  drive root three levels, which covers `/mnt/usb0/Music/Artist/Album/song.mp3`.
- **no place walked twice:** `/data/Music` and `/data/music` live under `/data`,
  so they are marked `UNDER /data` on the Sources screen instead of being
  searched again and counted twice.
- **`MAX_ALL` 8,192**, the shipped player's own ceiling. 4,000 was a guess and
  is reachable by 2,921 songs plus a second root reaching the same files.
- **an empty pass is asked again** six times, 400 ms apart, because a filesystem
  that answers late is the one failure this app has actually shown on hardware.

Host check, before the package was built, on a fabricated collection of **3,000
MP3s in 372 folders, 50 FLACs and one file past the depth limit**:

```
walk: /tmp/tp-music   3423 files  372 folders  3000 mp3   50 other
walk: TOTAL 3000 mp3, 50 other audio, 3 places, 3000 view rows, 1 passes
```

3,000 of 3,000, the FLACs counted as audio this build cannot play, the too-deep
file correctly excluded, and `music-found.txt` written with all 3,000 paths. Run
it yourself with `TP_WALK=1 TP_ROOT=<folder> make host-run` in `testplayer/`.
**This is a host run of the real walker, not a console run.** The number the
console has to show is `2921 TRACKS` or thereabouts in the header.

## Where the log is

The app writes onto the console, not onto the PC, in **`/data/Alpha PS4 test kit/`**
(the folder name has spaces and is created at launch, `player.c:1681`).

- **Over FTP** - the same GoldHEN server and port (**2121**) the packages are
  uploaded to - browse to `data` → `Alpha PS4 test kit` and copy out
  **`testplayer.log`** and **`music-found.txt`**. Nothing else is needed.
- **One command instead:** `python3 tools/testkit-pull.py <console-ip> --player`
  pulls both and writes `files/testplayer-<date>/REPORT.md` beside them.
- **Pull before relaunching.** The log is opened with `"w"`, so the next launch
  erases it. There is one run on the console at a time.
- If the folder is not there at all, the app could not create it - which is a
  finding in itself, not a missing file.

## What went wrong in v1.00, and what changed

The console showed **`0 TRACKS   2 ROOTS`**: the scan ran, and only two of the
places it knew about existed at that moment. Nothing said *which* two, so the
only way to find out was to pull a file. That is the defect v1.01 fixes, and it
was a defect in the reporting as much as in the search.

- **A Sources screen**, opened automatically when the scan finds nothing and
  reachable with **L1** at any time. It lists every place searched — with
  `NOT PRESENT` beside the ones that were not there — and three counts per place:
  every file under it, the MP3s it can play, and the **other audio** (FLAC, WAV,
  OGG, M4A, AAC, OPUS, WMA) it found but cannot play. `0 mp3 / 118 other` and
  `0 files` are two completely different answers, and now they are visible on
  the television instead of in a log.
- **More places**: any directory under `/mnt`, `/media`, `/usb` or `/vol`
  (whatever the drive is called), any top-level directory named like a device
  (`usb*`, `ext*`, `sd*`, `media*`, `disk*`), plus the fixed list. The mount
  table itself is not readable here — the OpenOrbis sysroot declares neither
  `getmntinfo` nor `struct statfs` — so the directories that hold mounts are
  listed instead, which cannot be wrong about a mount that exists.
- **Browse the whole filesystem**: the Sources screen's first row is `/`, which
  opens the folder browser at the filesystem root. If the music is somewhere no
  scan predicted, it can still be reached by hand and played.
- **Rescan without reinstalling**: **Triangle** on the Sources screen. Drives get
  plugged in after launch; the app no longer needs a relaunch to see one.

## Install and run

1. **Plug the USB drive in before launching.** HYPNOTIC's own notes say the
   same, and the v1.00 run had only two places present, which is what an absent
   drive looks like.
2. FTP `PS4-Test-Player-v1.04.pkg` to `/data/pkg/` (port 2121).
3. Settings → Debug Settings → Package Installer → **Hdd**, choose v1.04.
   Installing over v1.00 is fine; it is the same title id.
4. Launch **PS4 Test Player**. If it finds nothing it opens **Sources** by
   itself — read the counts there first, then press Triangle after plugging a
   drive in.

## What it scans

Any directory under `/mnt`, `/media`, `/usb`, `/vol`; any top-level device-named
directory; then `/mnt/usb0`…`/mnt/usb7`, `/mnt/ext0`, `/mnt/ext1`, `/mnt/sd0`,
`/data/Music`, `/data/music`, `/data`, `/user/music`, `/user/home/music`,
`/user/home` — each recursively ten levels deep, skipping system and store
folders (`PS4`, `sce_sys`, `common`, `priv`, `savedata`, …). Duplicates are
dropped by path and the list is sorted by name.

`music-found.txt` records every place with its counts, then every accepted path.

## Controls

List:

| Key | Action |
|---|---|
| D-pad up/down | move |
| L2 / R2 | page ten rows |
| Cross | open a folder, or play the highlighted track |
| Circle | up one folder, then back to all music |
| Square | search (on-screen keyboard) |
| Triangle | shuffle on/off |
| Options | repeat off → all → one |
| L1 | **Sources** (what was searched, and the counts) |
| L3 | quit |
| R3 | **open HYPNOTIC** |

Playing: Cross pause/resume, Circle stop back to the list, Left/Right seek 10 s,
Up/Down volume, L1/R1 previous/next, Square mute, Triangle shuffle, Options
repeat, R3 HYPNOTIC, L3 quit.

Sources: up/down move, Cross browse that place (row one is `/`), Triangle
rescan, Circle back, R3 HYPNOTIC, L3 quit.

Search: pad-driven keyboard — d-pad moves, Cross chooses, DEL deletes, OK runs
the search, Circle leaves. Case-insensitive over the file name, then the full
path, so a folder's name finds its contents.

## What it writes

To `/data/Alpha PS4 test kit/`:

| File | What it holds |
|---|---|
| `testplayer.log` | scan counts per place, each open with its milliseconds, seeks, volume, mute, shuffle, repeat, search results, HYPNOTIC launch and its return code |
| `music-found.txt` | every place with counts, then every accepted path |

Pull both with `python3 tools/testkit-pull.py <console-ip> --player`; it writes a
`REPORT.md` that leads with the scan table.

## Opening HYPNOTIC

R3 hands off to HYPNOTIC as another application. The title id is `HYPN00001`,
read out of HYPNOTIC's own 0.84 package content id
(`IV0000-HYPN00001_00-HYPNOTIC00000000`), never guessed and never linked
(HYPNOTIC is GPL-3.0; this app only starts it).

The launch is four calls, each logged as its own `ui: hypnotic:` line:

| Step | Call | What its return code settles |
|---|---|---|
| 1 | `sceLncUtilInitialize` | the launcher is available at all (`0x80940018` = already done, harmless) |
| 2 | `sceUserServiceGetInitialUser` | a player is signed in; its id goes into the block (`0x8094000a` = nobody) |
| 3 | `sceLncUtilGetAppId("HYPN00001")` | whether HYPNOTIC is installed, and the app id the console knows it by (both documented prototypes handled: write-through-pointer and return-the-id) |
| 4 | `sceLncUtilLaunchApp(title, argv, &param)` — **three attempts** | the launch itself: the 32-byte block, then the compact 24-byte block, then `sceSystemServiceLaunchApp`; the log names the size each attempt used and whether the console took it |

The parameter block is an `LncAppParam` filled as the launcher expects: `size`,
`user_id` from step 2, `app_opt = 0`, `crash_report = 0`,
`LaunchAppCheck_flag = LaunchApp_None`. v1.01 passed `NULL` here and was answered
`0x80940005` — `INVALID_PARAM`.

v1.03 answers the two questions the reference code leaves open, in one run
rather than two console trips:

- **argv.** Every reference implementation passes an argument vector
  (ps5-app-dumper: `char *argv[1] = { NULL };`) rather than a null pointer, so
  v1.03 passes `argv0[1] = { NULL }`. An empty vector is the same as no
  arguments.
- **The size field.** Sources disagree: ps5upload calls a **24-byte**
  `LncAppParam` canonical, while the OpenOrbis struct pads to **32**. If the
  firmware validates the size exactly, one of those is wrong. v1.03 launches
  with the 32-byte block first, then retries with the compact 24-byte block, and
  logs `param block size=` and `(size=24)` / `(size=32)` on each attempt. The
  log therefore says which layout this firmware accepts, or that it accepts
  neither.

The last resort is `sceSystemServiceLaunchApp`, whose reference note is that it
answers `0x80940005` for sideloaded titles while the LNC entry point does not.
That is why LNC is tried first and the system service last.

The screen prints the code **with its meaning** (`INVALID PARAM`, `NO SUCH
TITLE`, `ALREADY RUNNING`, `NO LOGGED-IN USER`, `APP NOT FOUND`, …) instead of a
bare hex, and a success reads `OPENING HYPNOTIC`.

**Refused on 2026-11-28, and the answer is recorded.** The v1.03 log shows
`sceLncUtilGetAppId` and all three launch routes answering `0x8094000F` —
`SCE_LNC_UTIL_ERROR_NOT_ALLOWED` — in the same millisecond, before the parameter
block or the argv can be read. The suspect `MANIFEST.md` §10 named in advance is
the cause: the launcher's reference implementation gives *itself* shellcore
authority before launching, which only a kernel payload can do, so a signed `gd`
application without system authority cannot start another title on this console.
**HYPNOTIC is opened from the home screen.** v1.04 says exactly that instead of
retrying three shapes that cannot work.

**Corrected 2026-11-28, on the owner's word.** The first wording here said the
console "does not let one app open another", full stop, and that was wrong: the
owner named **ItemzFlow**, which launches titles from its own menu every day. Its
repository says how — the package is the front end, and the launching is done by
`itemz-daemon/` and `itemz-loader/`, a helper the jailbreak starts with system
authority; the app talks to it over RPC (`itemz-daemon/source/rpc.cpp`). That is
the same `SHELLCORE_AUTHID` authority the reference launcher claims with a kernel
call (`kernel_set_ucred_authid`, ps5-app-dumper), which a package installed from
Package Installer does not have. So the honest sentence is narrow: **this app as
packaged cannot do it**, and doing it would mean shipping a daemon and having the
jailbreak start it — a second program, not a line in this one. Read from their
source layout; not measured on this console. HYPNOTIC reads **USB only**, so it sees the drive, not this app's
library list.

## What is verified, and what is not

Verified here: console build and the 19-check gate for every version; host
rehearsal draws the list, search keyboard, now-playing and Sources screens at
1920×1080 and they were looked at (v1.00's rehearsal BMPs were written upside
down — fixed before that package).

**Verified on the console (v1.01, 2026-11-27):** the scan against a real mounted
drive, the list, playback with sound, the now-playing screen, and the position
counter — 7 tracks found, one playing at `44100 Hz  2 CH  120 KBPS`.

**Verified on the console (v1.03, 2026-11-28), from its own log:** the audio port
opens, a 4.73 MB file opens in 63.8 ms, the track plays to its end and repeats,
the four launch steps return their codes, and the *boot scan reads nothing while
a manual browse of the same directory finds 179 folders and 333 tracks*. **Verified on the console (v1.04, 2026-11-28), from a photo:** the app starts,
the moved scan no longer keeps it off the player, and it plays a track through
`sceAudioOut` (see the section above). **Still open: the size of the boot list** —
`TRACK 1/7` is the queue that was started, not the header's track count.

**Not verified:** the search keyboard, mute, shuffle, repeat, seek, volume, the
rescan, the Sources screen's counts on this drive, and the whole launch sequence
in v1.02 and v1.03 (which is exactly what they change) - v1.03 refused and its
return code was not captured. 

## Limits, stated rather than hidden

- **MP3 only.** FLAC, WAV and Ogg are counted on the Sources screen and not
  played; HYPNOTIC reads them from USB.
- **No ID3 tags.** Rows show file names.
- **No EQ, no gapless.**
