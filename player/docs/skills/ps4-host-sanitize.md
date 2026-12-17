---
name: ps4-host-sanitize
description: Build the host preview with AddressSanitizer and UndefinedBehaviorSanitizer and walk every screen, so a memory bug is found on the host instead of on the console. Use after touching drawing code that reallocates buffers, splits functions, or grew a new pointer.
---

# Finding memory bugs before the console does

There is no debugger on the console. A use-after-free costs one build, one FTP,
one install and one trip sheet; the same bug on the host costs twenty seconds.
This project has already caught one this way — the tail of a split function left
a texture upload and a `free()` inside a helper that returned early.

## Build it - and force the rebuild

```sh
rm -f preview/build/preview
make -C preview build/preview CFLAGS="-O1 -g -std=c11 -Wall -Wextra \
  -fsanitize=address,undefined -fno-omit-frame-pointer"
ldd preview/build/preview | grep asan        # must print libasan
```

The preview Makefile compiles and links in one `cc` invocation with `CFLAGS`, so
the sanitizer flags reach both halves; there is no separate `LDFLAGS` to add.
`-O1` keeps the stack readable; `-g` is what makes the report name a line.

**The `rm` is not optional.** Make does not treat a changed `CFLAGS` as a
prerequisite - the same defect the PS4 Makefile fixed with `build/.flags` - so
`make ... CFLAGS=-fsanitize=...` on an existing binary answers `is up to date`,
compiles nothing, and leaves you running the plain build while believing it is
instrumented. That happened once here: the first "clean sanitizer run" was the
normal binary. The `ldd` line above is the proof that the flags took.

## Walk every screen

```sh
export SDL_VIDEODRIVER=dummy
export LD_LIBRARY_PATH=$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu:\
$HOME/hostdeps/root/usr/lib/x86_64-linux-gnu/pulseaudio
export ASAN_OPTIONS=detect_leaks=0

for m in 0 1 2 5 22; do ./preview/build/preview one $m 0 1920 1080; done
for m in 0 1 2 5 22; do ./preview/build/preview one $m 0 960 540;  done
```

Both sizes, because the smaller canvas takes different arithmetic paths through
every layout. Add mode 17 for the archive and whatever mode the screen you
touched lives on (`ps4-screen-render` lists them).

A clean run is exit 0 and `wrote one-shot.bmp`, with no `ERROR:` or
`runtime error:` line. Verified on 2026-11-26: the sanitizer build compiles and
home and music both run clean at 1920x1080 and 960x540.

## Why leaks are switched off

`detect_leaks=0` is deliberate. SDL and the dummy video driver leave allocations
behind at exit, so a leak report here is noise about someone else's library. The
target is the two classes that kill a console run: use-after-free and buffer
overrun. If a leak report is wanted, run it once with leaks on and read only the
frames that name project files.

## What this does not cover

- **Timing.** Sanitizer builds are slow and their frame numbers mean nothing.
  Never benchmark one; never quote a millisecond from it.
- **The console.** It proves these paths are clean under this libc on this CPU.
  It cannot prove the PS4's libc behaves the same.
- **Paths the preview never takes.** The preview draws a `UiModel`; it does not
  decode a file, so the MP3/MP4/JPEG parsers are exercised only if a screen is
  driven with real media, which the preview does not do. Hostile input is a
  separate job and is **not** covered by this procedure.

## Then put the normal binary back

```sh
rm -f preview/build/preview
make -C preview build/preview CFLAGS="-O2 -std=c11 -Wall -Wextra"
ldd preview/build/preview | grep -c asan        # must print 0
```

Otherwise every later frame you render is a slow sanitizer build, and the first
person to bench something will wonder why it is three times slower.

## Where this hands off

- **From:** `ui-screen-authoring` or `ps4-screen-render` — the drawing code that grew a pointer or split a function.
- **To:** `ps4-console-loop` — a clean host run is a precondition, not a substitute for the console.
- **The join:** a memory bug found by the owner on the console instead of by the sanitizer on the host, which costs a console trip and the owner's evening.
- **Stop:** one clean walk of every screen. A failure found here stops the build until it is fixed; it is never recorded as a known issue.
