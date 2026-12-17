# The console around the app: quick menu, background audio, lifecycle

What a future app needs to know about the system the player runs inside. Written
2026-11-25 because the owner asked whether the recovered log says anything about
the PS button's quick menu and about music playing in the background. It did not,
and the honest answer is a short document rather than a guess.

Everything here is `unknown` until a console run produces the line that proves it.
Where a claim comes from the code, it says so; where it comes from nothing, it
says that too.

## 1. The quick menu (the PS button overlay)

**What the log had: nothing.** `app.log` from the v138 run contains no line about
the system UI, no state change, no mention of the PS button. Grepping the whole
file for `system` returns four boot lines and one memory line:

```
boot: system service module rc=0x00000000
mem  system: not reported on this platform, direct pool 4608 MB, video rgba 0 KB
```

That is the module loading and the memory class. It says nothing about whether the
quick menu was ever opened.

**What the code actually does.** Once every six frames it calls
`sceSystemServiceGetStatus()` into a struct with `system_ui_overlaid` and
`in_background`, and — when either is set and the GNM driver is loaded — calls
`sceGnmSubmitDone()`. The call exists for one reason, recorded in `src/main.c`:
the console parks a GNM application that stops answering while its system UI is
over it. Nothing logs the answer, so the only evidence that the sensor works was
that the app did not get parked.

**What changed in v140.** The same poll now writes one line each time the state
changes:

```
system: ui overlaid 1, in background 0 (the quick menu owns the screen)
system: ui overlaid 0, in background 0
system: status unavailable rc=0x… - the quick menu cannot be seen from this build
```

It is polled whether or not a GNM session exists, because the record is worth more
than the keep-alive. `system: status unavailable` is as useful as a state change:
it says the app is blind to the overlay on this firmware.

**What is still unknown.** Whether the quick menu can be opened without the app
losing time; whether the app keeps drawing behind it; whether closing it returns
input; whether a screenshot or a clip taken from it disturbs the frame clock. All
four are answered by one run that opens the menu twice.

**The console-side manual says nothing usable here.** Public documentation on
`sceSystemServiceGetStatus` in homebrew sources agrees on the two fields and on
nothing else. Treat the struct layout as our own declaration and keep it that way:
`uint8_t` fields read through one `memset`, never a wider read.

## 2. Music in the background

**No data, because there is no code.** The player has one audio path:
minimp3 → resampler → EQ → limiter → `sceAudioOut`, opened once at boot
(`aout_open rc=0x00000000` in every log). There is no call to any background-music
service, no `sceSystemServiceLaunchApp`, no `sceBgm*` entry point, and no handling
of `in_background` other than the GNM keep-alive above.

**What that means in practice.** When the app is backgrounded, its audio output is
suspended with the process; the console's own music player is the only thing that
keeps playing. So "background play for music players" is not a setting in this app
today, and no log line will ever show it working: it would need a service the
player has never called.

**What a future attempt would need**, in order, before any code is written:

1. A confirmed entry point that lets an application keep an audio stream alive
   outside the foreground — module name, function, firmware gate — from a
   licence-clean source. Nothing in this repository names one, and inventing one is
   exactly what G12 forbids without naming it first.
2. A console test that shows the system accepting it, separate from this app.
3. Only then a player build, because a wrong guess here can suspend audio at boot
   for every user.

Until those three exist, the answer to "does it play in the background" is **no,
and it is not a bug** — the app was never built to, and the console was never asked.

## 3. Lifecycle: what a run has to record

The minimum trail for a future run, in the order the console produces it:

| Event | Expected line |
|---|---|
| app started | `boot  main entered (build vX.XX-<hash>)` |
| quick menu opened | `system: ui overlaid 1, in background 0` |
| quick menu closed | `system: ui overlaid 0, in background 0` |
| app backgrounded from the PS menu | `system: ui overlaid 0, in background 1` |
| app returned | `system: ui overlaid 0, in background 0` |
| app closed | the file simply stops, mid-second, with no farewell — expected |

A file that jumps from `overlaid 1` straight to nothing, with no `stats` line in
between, is the signature of the app dying under the overlay. That is the one
question this document exists to make answerable.
