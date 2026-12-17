# Feature audit — against the players people actually use (2026-11-28)

Owner's brief for this round: *"do another round to make sure you didn't miss
any functions or anything and check other media players to make sure this should
be the best media player in existence but for the PS4."*

This is the check. It is deliberately not a sales sheet: every row says what the
build does now, what it does not do, and what the missing part would cost. A
claim of "best" is only worth anything if the gaps are named.

## 1. What was compared

| Reference | What it is the yardstick for | Source read |
|---|---|---|
| VLC 3.x | format coverage, subtitles, filters, playlists, network | videolan.org/vlc/features.html; free-codecs subtitle comparison (2025-11-29) |
| mpv | track and chapter selection, watch history, speed, shuffle, config | mpv.io/manual/stable (options: `--shuffle`, `--playlist-start`, track/chapter selects, resume) |
| Kodi | 10-foot library UI, metadata, skins, subtitles | rajeshkumar.xyz player comparison (2026-02-19); gitnux (2026-06-28) |
| Plex on PS4 | the only Kodi-style app Sony allows: H.264 MP4/AAC direct play, DLNA | fone.tips Kodi-on-PS4 (2020); nascompares Plex guide |
| PS4 system Media Player | the floor every PS4 owner compares against: USB + DLNA, MKV/AVI/MP4/MPEG-TS, MP3/AAC/FLAC, JPEG/BMP/PNG | playstation.com support page; PlayStation.Blog 2015-06-15 codec list; psdevwiki Media_Services |
| Infuse | the polish bar: direct play, subtitles, resume, chapters, collections | techbloat 2025/2026 round-ups |

Two disagreements in the sources are recorded rather than smoothed: the 2015
PlayStation.Blog post lists **MP3 and AAC** for music, while psdevwiki's Media
Services page also lists **FLAC**; and the blog's video list is H.264 High
Profile 4.2 / MPEG-4 ASP / MPEG-2, while community reports of the app playing
HEVC exist for later firmware. Neither changes a row below.

## 2. The matrix

Status means what is **in v168 now**, not what is planned.

### Library and music

| Function | Who has it | v168 | Note |
|---|---|---|---|
| Browse a scanned library | all | **yes** | artist folder → album folder → track, the disk's own order |
| Search while typing | all | **yes** | in-app 6×5 board; title, artist, album; case-insensitive |
| Row lengths without opening | all | **yes** | first MP3 frame + Xing/Info count (v164) |
| Play / pause / next / previous | all | **yes** | X, TRIANGLE, SQUARE; L2/R2 on Now |
| Seek ±10 s in music | VLC, mpv | **yes** | left/right on Now, decoder seek |
| Volume + mute, remembered | all | **yes (fixed v168)** | config is now *read* at startup as well as written |
| 10-band EQ + presets | VLC, Kodi (add-on) | **yes** | `src/eq.c`, presets in config |
| Shuffle | all | **yes (new)** | real play order; current track stays first |
| Repeat off / all / one | all | **yes (new)** | end-of-track and the end of the queue obey it |
| Up-next queue with real order | all | **yes (new)** | lists the actual shuffled order and its remaining time |
| Visualizer | Kodi, Plex (limited) | **yes** | PULSE, fed by the samples about to be heard |
| ID3 / Vorbis tags for title, artist, album | all | **no** | names come from folders and file names; an ID3v2 reader is the single biggest library upgrade left |
| Playlists (M3U read/write) | VLC, mpv, Kodi | **no** | the play order exists in memory but is not saved as a file |
| Favourites | Kodi, Infuse | **no** | needs one persisted list and a Library filter |
| Recently played / most played | all | **no** | the `[last]` keys exist in config; nothing reads them yet |
| Resume the last song at boot | all | **no** | video resume exists; audio resume is the next `[last]` use |
| Gapless between tracks | mpv, Plex | **no** | the audio thread closes and reopens per track |
| Crossfade | VLC, some | **no** | deliberately not faked; it changes the sound, so it needs a real decision |
| ReplayGain / normalisation | VLC, Plex | **no** | would need tag reading first |
| FLAC / AAC / OGG playback | official PS4 app has FLAC/AAC | **no** | only minimp3 is linked; these files are counted as "other audio" and not shown |
| Sleep timer | Kodi, VLC | **no** | small; nothing else depends on it |

### Video

| Function | Who has it | v168 | Note |
|---|---|---|---|
| MP4 / MOV / M4V playback | all | **yes** | `libSceAvPlayer`, frames + pulled audio |
| Pause, ±10 s, volume | all | **yes** | with the YouTube-style feedback v167 added |
| Chrome that fades, resume, autoplay next | YouTube, Infuse | **yes** | v167 |
| Subtitles from a sidecar | VLC, mpv, Infuse | **yes (new)** | `.srt` and `.vtt` beside the film, multiple files, SQUARE cycles |
| Picture mode fit / fill / stretch | VLC, mpv, official app | **yes (new)** | TRIANGLE; remembered in `config.ini` |
| Embedded subtitle tracks | VLC, mpv, Plex | **no** | AvPlayer reports timed text but OpenOrbis stubs expose no way to pull it; sidecars are the honest path |
| Audio-track selection | VLC, mpv, Plex | **no** | same decoder-API limit; needs a verified AvPlayer audio-track entry point before it can be promised |
| Chapters | VLC, mpv, Infuse | **no** | would need container parsing; AvPlayer gives no chapter list |
| Playback speed | VLC, mpv, Infuse | **no** | not exposed by the decoder path in use |
| MKV / AVI / TS containers | official PS4 app, VLC | **no** | the walk only collects `.mp4/.mov/.m4v`; adding a container whose codecs the decoder refuses would be a promise the console cannot keep |
| Zoom / crop while playing | VLC, mpv | **partly** | fit/fill/stretch covers the common case; free zoom does not |

### Pictures

| Function | Who has it | v168 | Note |
|---|---|---|---|
| Browse and view JPEG / PNG / BMP | all | **yes** | 2560×1600 decode cap |
| Previous / next | all | **yes** | left/right |
| Hide the chrome | all | **yes** | L1 |
| Slideshow | all | **yes (new)** | OPTIONS, five seconds a picture, stops on a manual step |
| Zoom / rotate | VLC, official app | **no** | `ui.zoom` and `ui.picture_rotation` exist in config and are unused; wiring them into the blit is the next picture step |
| EXIF orientation | official app, phones | **no** | a portrait phone photo shows as shot; `stb_image` does not apply EXIF |

### Everything around playback

| Function | Who has it | v168 | Note |
|---|---|---|---|
| USB drives and internal `/data` | all | **yes** | ten levels deep, per-place counts on Sources |
| DLNA / network sources | official PS4 app, Plex | **no** | the largest missing feature by user value: it is why the system app exists |
| HTTP / stream URLs | VLC, Kodi | **no** | `sceHttp` is available and documented in this project; a URL entry path is a real round of work |
| In-app instructions | none of the desktop players do this well | **yes** | three-page manual on L1 from Home, now covering subtitles, picture mode and slideshow |
| Settings that match reality | — | **yes (fixed v168)** | the fake Theme row is gone; Repeat/Shuffle/Quality now read real state |
| Settings that survive a restart | all | **yes (fixed v168)** | `cfg_load()` was never called before this round |
| Log with a per-second frame line | — | **yes** | the only evidence path this project has |
| Screenshots | VLC, consoles | **yes** | touchpad writes a BMP beside the log |
| 4K / HDR output | Plex, official app (4K on Pro) | **no** | the canvas is 1920×1080; the UI would need a 4K path |
| 360°/VR video | official app + PSVR | **no** | out of scope without a headset to test |

## 3. What this round actually changed

1. **Shuffle and repeat are real.** The Queue screen used to print "repeat all ·
   shuffle off" and a `SHUFFLE OFF` chip with nothing behind either. There is now
   a play order (`s_ord`), Fisher-Yates on demand with the playing track kept at
   the front, repeat OFF/ALL/ONE honoured by the end of a track and by the end of
   the queue, and the list, the time-left figure and the Home "up next" all read
   that same order.
2. **Subtitles.** The old player's tested SRT/VTT parser (`src/subtitles.c`) is
   compiled into this build; a file beside the film loads on open, draws as a
   four-way-outlined lower third above the chrome, and SQUARE cycles
   off → next file → on. A film with no sidecar says so in the log instead of
   pretending.
3. **Picture mode.** TRIANGLE cycles fit / fill / stretch; fill crops instead of
   letterboxing; the value is remembered.
4. **Slideshow.** OPTIONS on a picture starts a five-second slide, a chip says
   so, any manual step resets the clock, Circle stops it.
5. **The settings file is read.** `cfg_load()` had never been called by the
   rebuild: volume, mute and every `[ui]` value reset on each launch while the
   app still wrote the file at exit. Now it loads at startup, saves at exit, and
   logs both.
6. **The redraw cache knows the new state.** The frame hash was missing the Home
   card, the manual page, the video/picture selections, the open picture,
   shuffle, repeat, slideshow and the picture mode. While music played the loop
   redrew anyway, which hid it; with playback paused, those keys changed nothing
   on screen. All of them are hashed now.
7. **Truthful Settings.** "Theme Midnight" and "Fixed 1080p" were labels with no
   code path; they are replaced by state the player has (library order, the
   slideshow interval, the look's real 1/3-scale rendering).
8. **Pre-existing UB removed** in the subtitle loader: `snprintf` with
   overlapping source and destination in its sort, which only became reachable
   when this build started using the file.

## 4. What is still missing, in the order it should be done

1. **ID3 tags.** Titles, artists and albums from the files themselves instead of
   folder names. It upgrades every list, the search and the now-playing card at
   once, and it is a pure host-testable change.
2. **DLNA.** The one function the system app has and this does not; discovery and
   a browse tree over `sceNet`, with the same library rows.
3. **Audio resume at boot** and the `[last]` keys already in config.
4. **Playlists and favourites**, saved as plain files next to the music.
5. **FLAC/AAC decoding** — a decoder is the cost; the library already counts
   these files.
6. **Picture zoom/rotate and EXIF orientation.**
7. **Network/stream URLs** through `sceHttp`, which this project already uses in
   older tools.

## 5. The verdict, stated so it can be wrong

This is the best **native PS4 homebrew media player this project knows of** in
one narrow sense: the playback manners (fading chrome, seek feedback, resume,
autoplay next), the in-app manual, and controls that all do what they say. It is
**not** the most capable player on the console: the system Media Player still
plays MKV, AVI, TS, FLAC and DLNA, and this build plays none of those. Any claim
of "best media player in existence, for the PS4" is therefore conditional on
closing §4 items 1, 2 and 5 — tag reading, network sources and the two missing
audio decoders — and no amount of interface polish substitutes for them.

What can be claimed after this round, with evidence:

- every prompt on every screen now maps to a handler (Tables in §3; screens
  re-rendered at 1920×1080 and 960×540 and inspected);
- shuffle, repeat, subtitles, picture mode and slideshow are implemented, not
  drawn (`rebuild/app.c`, `screens.c`, `src/subtitles.c`; the parser was run
  against a real SRT on the host: one file, cleaned text, correct cue at 1.5 s
  and 5.5 s, nothing at 4.0 s);
- settings genuinely persist (`config: loaded …` at start, `config: saved …` at
  exit in the host log);
- what remains is listed above with its cost, not hidden.
