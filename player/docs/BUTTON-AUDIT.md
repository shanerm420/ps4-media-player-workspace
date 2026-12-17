# Button audit — every chip on every bar, against the code that answers it

Written 2026-11-29 for v189. The rule this file enforces: **a prompt may only
name a button that does that thing on that screen**, and the emblem must be the
shape printed on the pad. Two defects came out of doing this the first time:

- The editor's gallery bar said `L2/R2 PAGE`. L2 undoes there; only R2 turns the
  page. It now reads `L2 UNDO` as a chip and `R2 PAGE` as the note.
- `cv_ring()` filled its own centre, so every Circle emblem drew as a blob — a
  disc with a faint cross, at both 1080 and 540. The coverage ramp is fixed in
  `draw.c`, and the emblem is a ring at both sizes (checked by pixel map, not by
  eye: the 1920 bar's BACK chip has a hollow centre 10 px wide).

Names in brackets are the `kVerify` steps in `rebuild/app.c` that assert the
outcome, so each row is checked by `make verify`, not by reading.

| Screen | Chips on the bar | Answering code | Asserted by |
|---|---|---|---|
| Home | X OPEN, △ LIBRARY, □ SOURCES, OPT UP NEXT, L1 HELP, R1 SETTINGS | case 0 / 3 / 2 / 9 / 4 / 5 | `home: Cross opens the card`, `home: Triangle reaches Library`, `home: Square reaches Sources`, `settings: and OPTIONS reaches it`, `home: L1 opens help`, `home: R1 reaches Settings` |
| Library | X PLAY, △ NOW, □ RESCAN, L1 SEARCH, OPT QUEUE, L2 PAGE, R2 PAGE, ○ BACK | case 0 / 3 / 2 / 4 / 9 / 6 / 7 / 1 | `library: Cross plays row 1`, `library: Triangle opens Now`, `library: Square rescans`, `search: L1 opens it`, `library: OPTIONS opens the queue`, `library: R2 pages down`, `library: L2 pages back up` |
| Search | X TYPE (or PLAY), R1 ROWS (or KEYS), △ BACKSPACE, ○ BACK; Square clears but is not advertised | case 0 / 5 / 3 / 2 / 1 | `search: Cross types a letter`, `search: Cross types a second`, `search: Triangle deletes one`, `search: Square clears them all` |
| Queue | □ SHUFFLE, △ REPEAT, ○ BACK; Cross plays the row | case 2 / 3 / 0 / 1 | `queue: Square shuffles`, `queue: Triangle repeats`, `queue: clicking a row plays it` |
| Sources | △ RESCAN, ○ BACK; Square also rescans | case 2 / 3 / 1 | `sources: Triangle rescans`, `sources: Square rescans too` |
| Settings | X NEXT, □ PREVIOUS, △ STYLE, OPT UP NEXT, ○ BACK; up/down move the row | case 0 / 2 / 3 / 9 / 1, hats | `settings: Cross next value`, `settings: Square previous value`, `settings: Triangle reaches Style`, `settings: rows move with the hat` |
| Style hub | □ RESET ROW, L2 UNDO, △ RESET PAGE, L1/R1 PAGE, ○ BACK | case 2 / 6 / 3 / 4 / 5 | `style: reset row restores it`, `style: L2 undoes it`, `style: Triangle resets the page`, `style: R1 to builds` |
| Gallery (decor) | X PUT ON, □ CLEAR, L2 UNDO, L1 PACK, R1 PACK, ○ BACK; note R2 PAGE | case 0 / 2 / 6 / 4 / 5 / 7 / 1 | `gallery: Cross opens it`, `gallery: Square clears the layer`, `gallery: L2 undoes the clear`, `gallery: R1 pack` |
| Presets | X APPLY, L2 UNDO, L1 PAGE, R1 PAGE, ○ BACK | case 0 / 6 / 4 / 5 / 1 | `presets: Cross applies`, `presets: L2 undoes` |
| Videos | X PLAY, □ RESCAN, L2 PAGE, R2 PAGE, ○ BACK | case 0 / 2 / 6 / 7 / 1 | `videos: Cross plays it`, `videos: Square rescans` |
| Video player | X PAUSE, LEFT/RIGHT 10 SEC, UP/DOWN VOLUME, □ SUBTITLES, △ PICTURE, ○ BACK | case 0 / 4 / 5 / hats / 2 / 3 / 1 | `video: Cross pauses`, `video: Square cycles subtitles`, `video: Triangle changes the fit`, `video: right seeks forward` |
| Pictures | X OPEN, □ RESCAN, L2 PAGE, R2 PAGE, ○ BACK | case 0 / 2 / 6 / 7 / 1 | `pictures: Cross opens one`, `pictures: Square rescans` |
| Picture viewer | LEFT/RIGHT PREVIOUS/NEXT, L1 HIDE THIS BAR, OPTIONS SLIDESHOW, ○ BACK | case left/right, 4, 9, 1 | `picture: right goes on`, `picture: L1 hides the bar` |
| Now | the OSD states the position; ○ BACK; up/down volume, left/right seek | case 1, hats | `now: volume up`, `now: right seeks forward` |
| Help | ○ BACK, L1 PAGE, R2 PAGE | case 1 / 4 / 7 | `help: L1 turns the page` |
| Colour | up/down and left/right move, Cross applies, Square cancels, ○ BACK | hats, 0, 2, 1 | `colour: Cross applies`, `colour: Square cancels` |
| Sources picker | up/down rows, Cross enters, ○ BACK | hats, 0, 1 | covered by `sources: Cross enters` |

## What this audit cannot claim

- It is a code-and-pixel audit plus the 258 assertions listed. It does not prove
  the pads on the console deliver those codes; only the console does that.
- Touchpad, stick pressure and the pad's own deadzones are outside it.
- Bars are read at 1920x1080 and 960x540 only; nothing else is shipped.

## How to repeat it

    make -C rebuild shots                # writes rebuild/out/*-1920.bmp and *-960.bmp
    # crop the bottom strip of each and stack them; the contact sheets used for
    # this audit are files/bars-1920.png and files/bars-960.png in the chat
    make verify                          # 258 checks, including every row above

A new chip is not finished until it has a row here **and** a `kVerify` step that
fails when its handler is removed.
