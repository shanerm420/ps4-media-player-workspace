# The SDK surface, measured — 2026-11-30

The request behind this file was "make the SDK as good as Sony's, covering PS4
and PS4 Pro, with access to all functions including the quick menu and
background audio". Three of those are one question — *what does the installed
SDK actually expose?* — and that question has a number, not an opinion.

`tools/sdk-surface.py` reads the installed sysroot and counts, per module, the
functions the linker accepts, the declarations that are typed, and the
declarations that are `void name();` placeholders. A placeholder links and is
silently wrong about every argument and every return value, so "we can call it"
and "we know what it does" are different sentences, and this tool keeps them
apart.

## The measurement

Run against OpenOrbis v0.5.4, 2026-11-30:

- **163 headers**, **283 link stubs** (`libSce*.so`)
- **14,555 function declarations**
- **13,893 of them are placeholders — 95.5%**
- The typed 662 are concentrated: `Net` 36, `GnmDriver` 29, `Http` 31,
  `MsgDialog` 8, `libkernel` most of its small surface, including
  `sceKernelIsNeoMode`

That single ratio answers "access to all functions" precisely. Access is not the
problem: every stub links. Knowledge is the problem: for 95 of every 100
functions the header tells you nothing about what to pass or what comes back.

## The four questions, one at a time

### PS4 and PS4 Pro

**Detection: real and typed.** `sceKernelIsNeoMode()` is a typed declaration in
`libkernel`; `sceKernelGetCpuFrequency()` answers in Hz. `src/main.c` already
probes both at boot, logs `probe: neo mode N, cpu M MHz`, and picks a quality
tier from them — with the honest caveat that a Pro in base mode reports Neo 0
and a 1600 MHz clock, so the clock, not the flag, decides the tier.

**What the Pro does not give you:** a 4K framebuffer from homebrew. That stays
at "no project reports 2160p" in `docs/TOOLCHAIN-CAPABILITY-MAP.md`, which is
still the accurate state. `SystemService` does expose clock control
(`ChangeCpuClock`, `ChangeGpuClock`, `ChangeMemoryClockToBaseMode`,
`ChangeNumberOfGpuCu`) — all `void f()` placeholders, so the shape of those
calls is unknown until one is typed and run.

**Verdict:** the Pro is covered where coverage is possible today (mode + clock +
tier budget) and open where it is not (extra GPU, 4K).

### The quick menu

**No declaration exists anywhere in the sysroot** — `--find QuickMenu` returns
"not declared". It is system UI with its own renderer and its own input; an app
cannot add items to it, style it, or drive it.

What the app *can* do, and already does: `sceSystemServiceGetStatus` fills a
status block with `system_ui_overlaid` and `in_background`; `src/main.c` reads
it ten times a second, logs one line per state change, and answers the
keep-alive so a GNM app is not parked while the menu is over it. That is the
whole of the legitimate interaction, and it is implemented and host-tested.

### Background audio

Two different features hide under this phrase, and neither is available as
described:

1. **Our own audio continuing while the app is in the background.** The OS
   suspends the app; audio stops with it. There is no entitlement in this
   sysroot to keep a normal app's audio running behind system UI.
2. **Sony's system music (BGM) playing over an app.** `SystemService` declares
   `sceSystemServiceDisableMusicPlayer()` and `ReenableMusicPlayer()` — both
   `void f()`, untyped. `MusicCoreServerClient.h` declares 22 functions, **all
   22 placeholders**, and the capability map already records system BGM as
   **blocked**: `MusicCoreServerClient` is stubs and the OS mixes its own music.

**Verdict (measured 2026-11-30, eleven console runs):** neither feature is
deliverable. Our own audio cannot outlive the app. Sony's BGM can be *queried*
(bit 0 of `IsBgmPlaying`) and *stopped* — `DisableMusicPlayer` returns 0 and the
playback bit clears about 2 s later when the music predates our launch, in three
runs — but it cannot be started, driven or kept, and music the user starts after
our launch is untouched. The client library `libSceMusicPlayerService` never
initialises from a fake-signed title (`0x812F0003` on every entry point and pool
tried). Detail: `docs/API-TYPES-2026-11-30.md`, `docs/SESSION-NOTES-2026-11-30.md`,
ledger rows 261–263.

One caveat stays in the record: no run has yet sampled music playing with *no*
call, so "our call stopped it" is an inference from call-then-change rather than
a controlled attribution.

### "All functions"

Covered above: all symbols link; 95.5% of declarations are opaque. Anything
built on the opaque majority is an experiment until it is typed and run.

## What "better than Sony's SDK" can and cannot mean

It cannot mean parity. Sony's SDK is proprietary and NDA-bound, ships a
certification suite, debugger and profiler, and is not something this project
can obtain, reimplement or legally distribute. Any claim of matching it would
be false, and this project's rules do not permit false claims.

What it *can* mean, and what this document starts:

- **A per-function truth table instead of a name list.** 13,893 placeholders
  are 13,893 opportunities to replace a guess with a measured signature. That
  is a real, additive advantage over a header dump.
- **A one-command, no-root toolchain** (`tools/bootstrap-toolchain.sh`), which
  no proprietary SDK offers.
- **Every claim carrying its evidence** — the ledger, the package gate, the
  build id in the binary. The value is not more API; it is fewer unknowns.

**Filled in since:** [API-TYPES-2026-11-30.md](API-TYPES-2026-11-30.md) records
what public reverse-engineering sources settle — including a BGM surface the
capability map did not know about — and `docs/api-types.json` holds the
signatures with their URLs for `sdk-surface.py --types`.

## The plan that follows

1. **Type what we call, in call order.** Start with `SystemService` (76
   exports), then `AvPlayer` (24 declarations, 0 typed), then `AudioOut`. Each
   typed declaration is one fewer `void f()` in the tree.
2. **One probe package per subsystem** (`PROBE-audio`, `PROBE-bgm`,
   `PROBE-clock`), as the capability map already recommends, so declared
   functions become proven ones.
3. **Record the console result in the ledger**, never in this file alone.

## Commands

```bash
python3 tools/sdk-surface.py             # every module, worst first
python3 tools/sdk-surface.py --find X    # where is sceX, and is it typed?
python3 tools/sdk-surface.py --doc       # the markdown table
make sdk-surface                         # the first of those
```
