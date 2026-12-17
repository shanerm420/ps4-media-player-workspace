# Console trip — v141, the ladder, the quick menu and the stage lines

One package, one upload, one install, one run, **one file back**. Everything the
test needs is inside the package and written into `app.log`; nothing else has to
be copied off the console.

## What the v138 log already answered

The run at 23:09:05 on 2026-11-25 (build `v1.38-fd440873e8a6`) was the first log
of a home screen nobody had dressed up as art, and it settled three things:

- **The machine was read wrong.** `probe: neo mode 0, cpu 2100000000 MHz` — the
  call returns Hz and the log printed it as MHz. `tier = neo ? 2 : 1` then gave a
  2100 MHz console the base budgets. A base PS4 is a 1600 MHz machine, so the
  clock, not the neo flag, is what says "Pro". v139 converts the number and takes
  tier 2 on a Pro-class clock, with a line in the log saying why.
- **The ladder never judged the home screen.** 87 seconds of 150 ms frames,
  `over=100%`, `flush=133.6`, `paint=1.7`, `rest=0`, and not one `quality step`
  line. It lived inside the look's draw call and only ran when that call was
  given a start time, which a backdrop draw is not. v139 runs it from the frame
  the main loop times, so every frame is judged.
- **The frame ends there.** The last line in the file is `joy: button 0 -> key
  120` and no frame follows it. Either the app stopped on that press or the file
  lost its tail; the next log tells the two apart, because a live app writes a
  `stats` line every second.

## What is being tested

`files/Ultimate-Media-Player-v144.pkg`, 6,619,136 bytes,
MD5 `2c7a3a6f070c53d9ce47555ac2670795`, build id `v1.44-8c6bccde0f11`.

Plate effects compiled in, the approved v7 icon at 512 px, the corrected probe,
the ladder on every frame, and panel light drawn as a curve instead of four-pixel
bands.

## The one file

Everything below is in **`app.log`**, written to
`/data/ultimate-ps4-media-player/app.log`. Each run starts a fresh file and moves
the previous run to `app.old.log`, so `app.log` alone answers this trip:

| What the trip asks | Where it is in `app.log` |
|---|---|
| which build ran | `boot  main entered (build v1.44-8c6bccde0f11)` |
| what the machine is | `quality  probe: neo mode N, cpu N MHz (N Hz as returned)` and, when the clock overrides the flag, the line that says so |
| what budgets were chosen | `quality  tier N (…), step1 budget … ms, budget … ms, max step 3` |
| whether the ladder moved | `quality step N -> N (reason: …)` — the first one must be `1 -> 2`, within about a second of the home screen appearing |
| whether the frame got cheaper | `stats mode=menu … avg= flush= paint= present= rest=` — `flush` at step 2 should be roughly a quarter of 133 ms |
| that the pad still answers | press Cross on MUSIC, then Circle; both produce a `joy` line and the frames keep coming |
| where the app is | `screen: home`, then `screen: music` — one line per change, written before the new screen is drawn, so a file that stops names the screen it was entering |
| per-style frame cost | `stats … paint= flush= present=` per style |
| the worst frame | `worst_paint`, `worst_present`, `long frame` lines |
| the settings in force | `config  …` diff lines — `config.ini` does **not** need to be pulled |

## What to do on the console

1. Install the package, start it, sit on the home screen for ten seconds
   without touching anything.
2. Press **Down** four times: the ring should move across the five doors at a
   readable speed, not one step every second.
3. Press **Cross** on MUSIC. **The box on the left must hold a moving picture** —
   that is the first time any look has been on a screen. Press **Triangle** to
   open it full screen, watch it for ten seconds, press **Triangle** again, then
   **Circle** back to home.
4. Press **Cross** on VIDEOS, wait, **Circle** back.
5. Press **Square** twice (next skin), wait for the room to settle.
6. Press the **PS button** twice: open the quick menu, wait three seconds, close
   it. The log must gain `system: ui overlaid 1, in background 0` and then
   `system: ui overlaid 0, in background 0`.
7. Close the app from the PS menu, then copy `app.log` off `/data`.

Do not delete anything on the console, and do not pull `config.ini`: the log
states every value that differs from the defaults.

## What would mean it failed

- No `quality step 1 -> 2` after ten seconds on the home screen: the ladder is
  still not judging the frame, and the next attempt has to move the decision into
  the frame timer itself rather than a callback.
- `flush` unchanged at step 2: the 133 ms is not the canvas copy, and the next
  suspect is the full-screen room blit.
- The log stops on a key press again: then the app really does stop there, and
  the line before it names the screen it was entering.

## Expect the look to cost more than any earlier number

Until v142 the canvas was drawn and never uploaded, so every recorded look cost
- on the host and on the console - was the drawing alone. Now the canvas is
uploaded and blitted, which is real work that never appeared in a frame before:
about 3.6 MB at step 1 and 0.9 MB at step 3. If the first look frame reads
higher than the v119 numbers, that is the missing upload arriving, not a
regression. The ladder is the thing to watch: it should drop the step on its own
and the picture should get cheaper with it.

## Before the first run: Boost Mode

On a PS4 Pro, check **Settings → System → Boost Mode** and turn it on. In base
compatibility mode the Pro runs its CPU at 1.6 GHz with reduced memory bandwidth,
so without Boost Mode this console measures like a Slim and every frame number
comes out about a third worse than the hardware's real ceiling. Whichever way it
is set, say which - it decides how to read the whole log.

## What the compatibility block should say

Before anything else in the log there should be a `compat:` block: the AvPlayer
module handle, `GetVideoDataEx=yes GetVideoData=yes`, and four `rc=` lines for
audio out, pad, user service and net ctl. `handle=` negative or `=no` means the
app fell back to its linked symbols - not a failure, but a fact to send back.
`docs/COMPATIBILITY-LAYERS.md` explains each line.

## What this trip does not test

Install, the music and video lists, the visualizer ladder climbing back up, the
settings screen, search, and the `??????` filenames. All of them are still
waiting on a build that survives the home screen first.
