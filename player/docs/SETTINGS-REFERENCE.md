# Settings reference — every value in `config.ini`

Written 2026-11-26 for v147. `config.ini` is the file the app loads at start and
writes back when something changes. It lives at

    /data/ultimate-ps4-media-player/config.ini

on the console, and the app writes a complete commented copy on first run. Edit
it over FTP, then open SETTINGS and press R3 (the app re-reads the file without a
restart). There is no separate save step: the file is written to a temporary
first and then renamed into place, so a console that loses power mid-save keeps
the last good copy.

Rules that apply to every key:

- A missing key is not an error: its default is used and logged once.
- A value outside its range is clamped to the nearest end and logged.
- A key the app does not know is logged and ignored, never guessed at.
- Numbers are plain decimal, `.` for the fraction. Text values are written as
  they are; the three path keys may contain spaces.

## `[player]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `volume_db` | 0.0 | -60.0 .. 12.0 | volume in dB |
| `muted` | 0 | 0 .. 1 | 1 = sound off, 0 = playing |

## `[audio]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `eq_enabled` | 1 | 0 .. 1 | 1 = equaliser in the chain, 0 = flat |
| `eq_preset` | 0 | 0 .. 7 | 0 FLAT, 1 BASS, 2 VOCAL, 3 ROCK, 4 POP, 5 JAZZ, 6 LOUD, 7 CUSTOM |
| `preamp_db` | 0.0 | -24.0 .. 12.0 | preamp in dB, applied before the bands |
| `gain_1` | 0.0 | -12.0 .. 12.0 | band 1 gain, dB (60 Hz) |
| `gain_2` | 0.0 | -12.0 .. 12.0 | band 2 gain, dB (120 Hz) |
| `gain_3` | 0.0 | -12.0 .. 12.0 | band 3 gain, dB (250 Hz) |
| `gain_4` | 0.0 | -12.0 .. 12.0 | band 4 gain, dB (500 Hz) |
| `gain_5` | 0.0 | -12.0 .. 12.0 | band 5 gain, dB (1 kHz) |
| `gain_6` | 0.0 | -12.0 .. 12.0 | band 6 gain, dB (2 kHz) |
| `gain_7` | 0.0 | -12.0 .. 12.0 | band 7 gain, dB (4 kHz) |
| `gain_8` | 0.0 | -12.0 .. 12.0 | band 8 gain, dB (6 kHz) |
| `gain_9` | 0.0 | -12.0 .. 12.0 | band 9 gain, dB (8 kHz) |
| `gain_10` | 0.0 | -12.0 .. 12.0 | band 10 gain, dB (16 kHz) |
| `beat_ratio` | 1.22 | 1.02 .. 4.0 | bass over its running average that counts as a beat; the bands are smoothed, so 1.2 here is about 1.45 on raw energy |
| `beat_flux_ratio` | 1.60 | 1.05 .. 6.0 | rise across the low half of the spectrum that also counts as a beat |
| `beat_lockout_ms` | 220.0 | 60.0 .. 1000.0 | minimum gap between two beats, ms |
| `beat_history_s` | 1.00 | 0.10 .. 5.0 | length of the running average a beat is judged against, seconds |

## `[ui]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `theme` | 0 | 0 .. 15 | skin index; **six skins exist (0..5)** - see the note below |
| `visualizer` | 8 | 0 .. 17 | style index, TRIANGLE on the music screen (8 = LIQUID, 16 = RAVE) |
| `visualizer_full` | 0 | 0 .. 1 | 1 = the visualizer fills the screen at start |
| `video_aspect` | 0 | 0 .. 2 | video fit: 0 FIT, 1 FILL, 2 STRETCH |
| `video_brightness` | 0 | -100 .. 100 | video brightness, -100..100 |
| `video_saturation` | 100 | 0 .. 250 | video colour, percent |
| `video_sharpness` | 0 | 0 .. 100 | video sharpening, 0..100 |
| `subtitle_size` | 1 | 0 .. 2 | subtitles: 0 SMALL, 1 NORMAL, 2 LARGE |
| `picture_aspect` | 0 | 0 .. 2 | photo fit: 0 FIT, 1 FILL, 2 STRETCH |
| `picture_brightness` | 0 | -100 .. 100 | photo brightness, -100..100 |
| `picture_saturation` | 100 | 0 .. 250 | photo colour, percent |
| `picture_sharpness` | 0 | 0 .. 100 | photo sharpening, 0..100 |
| `picture_rotation` | 0 | 0 .. 3 | photo rotation, quarter turns |
| `zoom` | 100 | 100 .. 400 | photo zoom, percent |
| `color_order` | 1 | 0 .. 1 | photo colour order: 1 = red and blue swapped, 0 = normal |
| `flash_guard` | 1 | 0 .. 1 | 1 = hold off fast flashing: each band's onset waits 340 ms (2.9/s) and starts at 55 %, the beat pulse at 60 % |


### Editor, pointer and keyboard

These are written by the theme editor as it is used, not by hand; the
range is what the reader will accept. They are listed here so every key
the app writes can be found and changed without opening the source.

| Key | Default | Range | Meaning |
|---|---|---|---|
| `hue` | -1 | -1 .. 359 | colour wheel hue, -1 = the room's own accents |
| `sat` | 100 | 0 .. 100 | colour wheel strength, 0..100 |
| `decor` | -1 | -1 .. 400 | the old single decoration index, -1 = none (migrated into style.txt) |
| `motion` | 1 | 0 .. 3 | decoration motion: 0 still, 1 drift, 2 bob, 3 spin |
| `scope` | 0 | 0 .. 1 | 0 = one theme build for the whole app, 1 = a build per screen group |
| `layout` | 0 | 0 .. 2 | home layout: 0 Classic, 1 Wide, 2 Compact |
| `btn_open` | 0 | 0 .. 7 | button that opens the focused card: 0 Cross 1 Circle 2 Square 3 Triangle 4 L1 5 R1 6 L3 7 R3 |
| `btn_back` | 1 | 0 .. 7 | button that goes back |
| `btn_search` | 2 | 0 .. 7 | button that opens the search |
| `btn_style` | 3 | 0 .. 7 | button that opens the theme editor |
| `cursor` | 0 | 0 .. 3 | mouse cursor: 0 arrow, 1 dot, 2 ring, 3 crosshair |
| `cursor_size` | 22 | 8 .. 64 | cursor size in device pixels |
| `stick_deadzone` | 40 | 10 .. 90 | how far a stick must travel before it counts, in percent of full throw |
| `key_help` | 1073741904 | 0 .. 1073742100 | keyboard key that opens Help (SDL keycode, 0 = off; default F1) |
| `key_style` | 1073741905 | 0 .. 1073742100 | keyboard key that opens the theme editor (default F2) |
| `key_mute` | 109 | 0 .. 1073742100 | keyboard key that mutes (default M) |
| `rgb` | 0 | 0 .. 2 | colour drift: 0 off, 1 slow (24 s a turn), 2 faster (8 s) |

The three `key_*` values are SDL keycodes: 1073741904 is F1, 1073741905 F2,
109 is M, and 0 turns a shortcut off. Any key can be written here.

The pointer is drawn by the app, never by SDL, so `cursor` and
`cursor_size` change it immediately; the style is also on the Layout page
under Cursor and Cursor size. `stick_deadzone` is the left stick's travel
before it counts as a direction, and the right stick turns the focused
value at the same threshold.

`decor` and `motion` are seeds: they only apply when `style.txt` is absent,
because the editor has kept its own six-sticker build since v179.

**Note on `theme`.** The key accepts 0..15 but only six skins exist, so a
value from 6 to 15 is silently turned into SMOKE by `ui_theme_set()`. That is a
defect, not a feature: the range should read `0 .. ui_theme_count() - 1` and a
value outside it should be refused with a log line. Until that changes, write
only 0..5. The six skins, their roles, their measured contrast and the recipe for
a seventh are in `docs/THEME-RECIPE.md`.


## `[quality]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `max_step` | 3 | 1 .. 3 | 3 = allow half and third resolution, 1 = always full |
| `budget_step1_ms` | 20.0 | 10.0 .. 400.0 | a frame at full resolution over this drops one step |
| `budget_ms` | 33.4 | 10.0 .. 400.0 | a frame at step 2 over this drops to step 3 |
| `settle_seconds` | 5.0 | 0.0 .. 60.0 | how long a dropped step is held before it may climb back |
| `soft_quarter` | 0 | 0 .. 1 | fog and light pools at a quarter of the canvas; measured slower on the host, so 0 is the default |

## `[log]`

Two files exist at most: `app.log`, and the previous run as `app.old.log`, which
is replaced each launch. The shots folder keeps the newest `shot_keep` frames
and deletes the rest, so tapping the touchpad cannot fill the drive.


| Key | Default | Range | Meaning |
|---|---|---|---|
| `measure_level` | 1 | 0 .. 2 | 0 off, 1 summary (one line a second), 2 detailed (every phase) |
| `network_status` | 1 | 0 .. 1 | 1 = log the connection state at startup and when it changes |
| `network_poll_seconds` | 20 | 10 .. 120 | how often the connection state is checked, seconds |
| `max_kb` | 1024 | 256 .. 8192 | app.log rotates into app.old.log at this many KB; two files, never more |
| `shot_keep` | 12 | 0 .. 99 | how many shot-*.bmp frames stay in shots/; the oldest are deleted, 0 writes none |

## `[rave]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `crowd_back` | 14 | 0 .. 40 | people in the far rank: small, dark, hazed |
| `crowd_mid` | 12 | 0 .. 40 | people in the middle rank |
| `crowd_front` | 11 | 0 .. 40 | people in the front rank: largest, sharpest |
| `near_pit` | 3 | 0 .. 16 | out-of-focus people against the lens |
| `fleck` | 16 | 0 .. 64 | disco-ball flecks on the walls and the crowd |
| `dust` | 24 | 0 .. 128 | dust motes hanging in the beams |
| `haze` | 1.00 | 0.0 .. 2.0 | laser haze and smoke; 0 = off |
| `fog` | 1.00 | 0.0 .. 2.0 | low fog drifting over the floor; 0 = off |
| `bloom_gain` | 1.30 | 0.0 .. 3.0 | extra bloom the club asks for in the finish pass |
| `rim` | 1.00 | 0.0 .. 3.0 | rim light on the figures and the DJ |
| `shake` | 1.00 | 0.0 .. 3.0 | bass shake; 0 = steady camera |
| `floor_gloss` | 0.55 | 0.0 .. 1.5 | how hard the polished floor mirrors the room |
| `laser_speed` | 1.00 | 0.0 .. 4.0 | how fast the beams sweep |
| `laser_width` | 1.00 | 0.2 .. 3.0 | how wide the beams open up |
| `wall_y` | 0.665 | 0.30 .. 0.95 | where the wall meets the floor, as a frame fraction |
| `reflect` | 0.78 | 0.0 .. 1.0 | strength of the floor mirror; 0 = off |
| `reflect_len` | 0.076 | 0.0 .. 0.4 | how far a reflection runs below the feet |
| `reflect_squash` | 0.92 | 0.1 .. 1.0 | vertical compression of the mirror |
| `reflect_blur` | 2.0 | 0.0 .. 12.0 | horizontal blur radius of the mirror, px at 1920 wide |
| `reflect_tint` | 0.22 | 0.0 .. 1.0 | how much the nearest light colours the mirror |
| `pool_gain` | 1.00 | 0.0 .. 3.0 | additive floor pools under every beam |
| `pool_tint` | 0.65 | 0.0 .. 1.0 | how hard a pool lights the legs standing in it |
| `fog_knee` | 1.00 | 0.0 .. 2.0 | knee-height fog thickness; 0 = off |
| `fog_back` | 1.45 | 0.0 .. 4.0 | back rows are this much thicker than near ones |
| `contact` | 1.00 | 0.0 .. 2.0 | contact shadow under every foot |
| `shadow_side` | 0.55 | 0.0 .. 1.0 | how hard the unlit side of a body goes |
| `wall_dim` | 0.84 | 0.0 .. 1.0 | spectral wall brightness against the DJ |

## `[liquid]`

| Key | Default | Range | Meaning |
|---|---|---|---|
| `damp` | 0.999945 | 0.99 .. 1.0 | velocity kept per 1/480 s substep |
| `break_slope` | 0.55 | 0.05 .. 4.0 | steepness at which a crest spills |
| `shake_mul` | 2.40 | 0.0 .. 10.0 | how hard the music shakes the tank |
| `wall_delay` | 0.055 | 0.0 .. 0.5 | beat fraction the right-hand stack lags by |
| `self_limit` | 30.0 | 0.0 .. 200.0 | how hard a big tank damps its own drive |
| `gain` | 2.20 | 0.0 .. 12.0 | px per metre of surface height |
| `gain_level` | 1.60 | 0.0 .. 12.0 | extra px per metre with the level |
| `crest_m` | 0.012 | 0.0005 .. 0.2 | metres of height that count as a full crest |
| `glow` | 1.00 | 0.0 .. 3.0 | light filling the gaps between the shafts |
| `sheen` | 52.0 | 0.0 .. 200.0 | sheen just under the surface |
| `reflect` | 1.00 | 0.0 .. 3.0 | the mirrored glow under the surface |
| `chop_mid` | 1.00 | 0.0 .. 3.0 | mid bands -> medium chop |
| `chop_high` | 1.00 | 0.0 .. 3.0 | high bands -> fine shimmer |
| `wave_wobble` | 1.00 | 0.0 .. 3.0 | the waveform -> a slow surface wobble |
| `foam` | 1.00 | 0.0 .. 3.0 | white water |
| `air` | 0.32 | 0.05 .. 0.95 | the water line, as a frame fraction |
| `surface_lift` | 0.08 | 0.0 .. 0.30 | how far the water line rises above air, as a frame fraction |
| `floor_y` | 0.86 | 0.05 .. 0.99 | the tank's floor, as a frame fraction |
| `glass` | 1.00 | 0.0 .. 3.0 | side walls, front glass and floor lines |

## `[last]` — what the home screen offers to continue

These five are written by the player, not by hand: opening an audio file, a
video or a picture records its path here, and the position in seconds for audio
and video. The home screen's Continue row reads them back on the next boot and
offers RESUME at that position. An empty path (the default) means nothing of that
kind has been played yet, which the row draws as its own empty state. A path that
no longer exists is simply not offered — the app never falls back to a different
file.

| Key | Default | Range | Meaning |
|---|---|---|---|
| `track_pos` | 0.0 | 0.0 .. 86400.0 | seconds into the last audio file, with [last] track |
| `video_pos` | 0.0 | 0.0 .. 86400.0 | seconds into the last video file, with [last] video |
| `track` | empty | a path, up to 400 characters | path of the last audio file, empty until one plays |
| `video` | empty | a path, up to 400 characters | path of the last video file, empty until one plays |
| `photo` | empty | a path, up to 400 characters | path of the last picture, empty until one opens |

## Where each setting lives on screen

The Settings screen is nine pages, one key per page: **L1** steps back and **R1**
steps on. Up and down walk the rows **inside** the page and wrap there, so a page
cannot take the cursor somewhere it does not draw. The page structure is one
table in `src/ui_app.c` (`k_set_page`), read by the console build and the host
preview alike.

| page | rows | stored in |
|---|---|---|
| GENERAL | LOG LEVEL, RELOAD CONFIG | `[log] measure_level`; reload reads the file |
| AUDIO | VOLUME, MUTE, EQUALIZER | `[player] volume_db`, `muted`; `[audio]` for the EQ |
| VIDEO | VIDEO FIT, SUBTITLES | `[ui] video_aspect`, `subtitle_size` |
| PICTURES | PICTURE FIT, COLOR ORDER | `[ui] picture_aspect`, `color_order` |
| BROWSING | DRIVES (read-only) | nothing - the mounts found by the last scan |
| NETWORK | STATUS LOG, POLL SECONDS | `[log] network_status`, `network_poll_seconds` |
| PLAYBACK | VISUALIZATION | `[ui] visualizer` |
| THEME AND APPEARANCE | SKIN, COLOR OVERRIDES (read-only), live preview | `[ui] theme` |
| ABOUT AND DIAGNOSTICS | CONTRAST, BUILD, SKINS (all read-only) | nothing - read from the live skin and the binary |

A read-only row is drawn without the two arrows, so a fact cannot be mistaken for
a setting. The CONTRAST row and the preview panel both read the live skin through
`ui_theme_contrast_x10()`, so they always agree with each other and with the
screen behind them.

## Resetting

To reset everything, delete `config.ini` and restart: the app writes a fresh
commented file with every default, and the remembered paths go with it.

**A per-page or per-row reset does not exist**, though this file claimed one did
until 2026-11-27. Nothing on the screen offers it; RELOAD CONFIG re-reads the file
after a hand edit. Corrected rather than implemented, because a reset control is a
feature the owner has not asked for.
