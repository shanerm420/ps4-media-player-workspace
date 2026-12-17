---
name: control-walk
description: Press every control on every screen through the app's own handlers, read the effect each one logged, and require three identical green runs before calling a build complete. Use when someone asks whether everything was checked, before a handover, and whenever a prompt or a key gains a label.
---

# The pass that presses everything

A prompt is a promise. `T RESCAN` on the Sources bar is a statement that Triangle
rescans, and it stayed on screen for several builds with no handler behind it.
Reading the input switch cannot catch that, because the label and the switch live
in different files: the bar is drawn by the screen, the case is read by the loop.
This playbook turns every promise into an executed line in a log.

## The failure it prevents

- **v168 shipped a dead L3.** The mute case was `case 8` - SHARE, the one button
  this project may never map - while the pad reports L3 as 10/11. The manual
  described L3 as mute and nothing had ever pressed it.
- **Shuffle cut the song that was playing.** `order_build()` called
  `order_find()` before `s_ord_n` was set, so the step that moves the playing
  track to the front searched an empty list and never ran. The list looked
  shuffled and the current song could be dropped.
- **`T RESCAN` had no Triangle handler on Sources.** The bar promised the key;
  only SQUARE did the work.
- **Subtitles were never looked for when the decoder refused a film.**
  `sub_open()` ran after `video_open()`, so any rejected container skipped the
  sidecar - and on a desk with no decoder the lookup never ran at all.

Every one of those is invisible to a compile, a render and a code read, and every
one is caught by one executed press.

## 1. The instrument lives in the app

`host_key_walk()` in `rebuild/app.c` pushes real SDL key events into the same
event switch the console uses; a host-only hat injection feeds the same d-pad
block the joystick feeds. `make walk` runs it against a fixture library built by
`tools/host-walk.sh`: three tracks in one album, a film with a sidecar `.srt`,
three real pictures.

Two kinds of line decide the pass:

- `host: press <key> at frame N` - the press happened;
- the handler's own effect, e.g. `ui: play 1/3`, `ui: slideshow=1`,
  `video: subtitles: 1 file(s)`.

A press followed by its effect line is a control that works. A press with no
effect beside it is a dead control, which is the defect this exists for.

## 2. What the fixture must be able to reach

- **three tracks**, so next, previous, shuffle and repeat have somewhere to go;
- **one film plus `film.srt`**, so the subtitle path runs even where the decoder
  is absent;
- **three pictures**, so a slideshow has a second and third frame;
- **one album folder and one loose folder**, so the library has a shape.

A fixture that cannot reach a state proves nothing about that state. If a screen
exists, the fixture must be able to open it.

## 3. The run, in order

1. `make walk` - fixture, press pass, play-order self-test, and a non-zero exit
   when the self-test fails or the run stops before its last press.
2. Count the screens in the log, not in the enum: every screen in the enum must
   appear as `ui: screen=<name>` at least once.
3. Count the buttons in the log: 0-7, 9, 10, 11 and 13, plus all four hat
   directions. Button 8 is SHARE and must never appear.
4. Read the effect lines: slideshow, subtitles, mute, rescan, shuffle, repeat,
   picture mode, search, volume, seek, next, screenshot.
5. Run `R168_SELFTEST=1` for the arithmetic no key can reach on a desk - the wrap
   at the end of the queue, repeat off stopping, shuffle keeping the current row
   first and losing or duplicating none.

## 4. Three greens, then the sentence

One green run is a fact about one run. The rule is **three consecutive green runs
of the whole gate, with identical pass sets**, before "complete" is written
anywhere.

- **Why three.** A first run can pass on state left warm by the previous one - a
  config file, a cache, a build stamp. Three in a row makes the state come from
  the repository each time.
- **The rule is a command.** `make three-green` runs `make -C rebuild walk`
  and `make check` three times, fails on the first red, and fails again if the
  verdict lines differ between passes. `RUNS=5 make three-green` raises the
  count when a change deserves it.
- **Fix the check, never the number.** A wrong check is repaired and the repair is
  recorded; it is not deleted, skipped or weakened to reach green.
- **A flaky run is a defect.** When run 1 and run 2 disagree, the subject is the
  difference - leaked state, a clock, an ordering - not "noise".
- **Three greens do not promote a claim.** They say the gate is repeatable; they
  say nothing about the console. That sentence belongs to `hardware-test-log`.

## 5. What this cannot prove

The pad delivering those numbers, the decoder playing a film, a track really
ending, frame pacing under load. Those need the console and a log pulled from it.
The walk proves the labels and the handlers agree; it does not prove the hardware
does what the handlers ask.

## 6. When to stop

Stop when every screen in the enum appears, every mapped button appears, every
effect a prompt promises appears at least once, the self-test passes, and three
consecutive full-gate runs are green. Do not add fixtures for states the app
cannot reach, and do not grow the walk to cover a screen that does not exist: an
unreachable state in a fixture is a lie about coverage.

## 7. Where this hands off

- **From:** `release-checklist` before a package is handed over, and
  `round-closeout` before a round is declared closed; it needs `ps4-pad-input`
  for the real button numbers and `ps4-screen-render` for what each screen
  should look like while it is being pressed.
- **To:** `hardware-test-log`, which carries the same list of controls to the
  console and records which ones answered there.
- **Stop:** three green runs and a log naming every screen and every mapped
  button. A control without an effect line is a defect, and the round is not
  closed.
