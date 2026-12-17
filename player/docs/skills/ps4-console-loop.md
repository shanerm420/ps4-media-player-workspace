---
name: ps4-console-loop
description: Move a build onto a jailbroken PS4 over FTP, install it, run it, pull the log and read it - in the one order that does not waste a console trip. Use whenever a package has to be tested on hardware, or a console run produced evidence.
---

# The console loop, in one order

The console is the decider and it is expensive: one build, one upload, one
install, one trip sheet. Everything below exists to spend as few of those as
possible.

## Getting it there

1. Build. The package is `IV0000-BREM00001_00-ULTIMATEMEDIA000.pkg`; the
   installable is the `.pkg` alone.
2. Copy it into the archive as `Ultimate-Media-Player-vNNN.pkg` and `md5sum` it.
   That copy becomes the next rollback, so the number in the name and the hash
   must agree with what you upload.
3. FTP it to `/data/pkg/` on the console. GoldHEN's server is port **2121** and
   must be enabled in GoldHEN → Server Settings.
4. On the console: **Package Installer** → source **Hdd [hdd:/data/pkg/]** →
   pick the version. FTP installs nothing by itself; this step is not optional.
5. Run it. Then pull back, from `/data/ultimate-ps4-media-player/`: `app.log`,
   `app.old.log`, `config.ini`, and any BMP in `shots/`. Probe logs go to
   `/data/Alpha PS4 test kit/`.

There is no USB path, no `usb:/` source and no payload server in this setup. A
step nobody can run is worse than no step.

## Reading the log before investigating

The schema is `[uptime] LEVEL tag message`. Read the **last ten lines first**: a
stage marker with no successor names the step that stopped.

Decide hang or crash before anything else. A hang holds the last frame and stops
logging; a crash ends the log mid-line or leaves kernel fault text.

Then, in this order (G2): check the MD5 is the package you meant; read the tail;
remove **one** variable and re-run once, not five times; reinstall the previous
package to prove the console is healthy; only then write the cause down.

## Lines that already mean something

- `long frame … (budget 56)` is rate-limited; the same line inside 3 s is a
  count, not three events.
- An empty audio pull logging `rc=0` is normal, not a decode error.
- A high `paint` with an unchanged `flush` is a synchronous bake on the draw
  path, not slow drawing.
- The per-second summary carries `paint`, `flush`, `pres` and `over`. `paint` is
  the UI draw, `flush` is `SDL_RenderFlush` (the real drawing), `pres` is the
  flip wait.
- `config loaded … (N keys, M missing, B bad, U unknown)`: `bad` or `unknown`
  rising is a migration bug in our code, never a user error.
- A quality step change names the look and the measured figure that caused it.
  The ladder climbing back is expected; the drop repeating is not.

## What a run can and cannot establish

A console run establishes frame times in milliseconds and vsyncs, whether the
package installs, and what the log says. It does not establish that a screen
looks right (pull the screenshot), and a host number never predicts a console
number — host results rank approaches, the console decides.

## Report

Say which package was installed by version **and** MD5, how long it ran, what
was pulled, and quote the lines that decided the verdict. Anything you did not
read is not evidence.

## Where this hands off

- **From:** `ps4-pkg-build` — the package and its MD5 are the input.
- **To:** `hardware-test-log` — the loop produces evidence, and the row is where it becomes a claim.
- **The join:** fourteen packages (v140-v153) built, archived and never run, because "built" was treated as the end of the loop rather than the start of it.
- **Stop:** one probe per run on failure (G2). A third reinstall without a new variable is the stop.
