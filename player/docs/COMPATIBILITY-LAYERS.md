# Compatibility layers: what actually varies, and what this app does about it

Written 2026-11-25 after a research pass over the OpenOrbis documentation, its
samples, ps4libdoc's per-firmware symbol dumps and open-source PS4 homebrew that
uses the same libraries. The question was "how is the toolchain meant to be used
so the app runs everywhere", and the answer is narrower and more useful than it
first looks.

## The axis is firmware, not model

Sony ships **one system-software image** for the launch PS4, the Slim and the
Pro; a 4.05 update package installs on all three, and ps4libdoc's dumps are
indexed by firmware only. What differs between models is clocks, core count and
resolution - the things this app already measures at runtime - plus GPU and
Wi-Fi microcode inside the kernel. **No userland library export, NID or sysmodule
id differs by model.** A compatibility layer that branched on "which PS4" would
be solving a problem that does not exist; the layer here branches on "what did
this firmware answer".

## The failure this prevents

The console's own module loader reports an unresolved import as

```
=== Call to unpatched function is detected!!! ===
Required Module Name / Required Library Name / Required Function NID
```

and the process dies when it reaches that call. The message comes from libkernel's
loader (`0xa0020101 PRX_NOT_RESOLVED_FUNCTION`), not from GoldHEN - checked
2026-11-25. Three different causes produce
the identical message (OpenOrbis issue #116 and #280, plus a third-party report):

1. the stub's module/library pair does not match the module that really exports
   the NID (a converter bug: a PRX can hold several libraries, and module,
   library and file names need not agree);
2. the export genuinely does not exist on that firmware (issue #280:
   `_Unwind_RaiseException` on 11.00);
3. the providing module was never loaded, so the slot never got resolved.

Nothing in this app's own code can fix (1) - that is the toolchain's stub data -
but (2) and (3) are answerable at runtime, which is what `src/compat.c` does.

## AvPlayer is stable where it matters

From ps4libdoc's 5.05, 6.72 and 9.00 dumps, `libSceAvPlayer` exports the same 26
symbols with **byte-identical NIDs** on all three, including both frame getters:

| symbol | NID (5.05 = 6.72 = 9.00) |
|---|---|
| `sceAvPlayerInit` | `692EBA448D201A0A` |
| `sceAvPlayerAddSource` | `28C7046BEAC7B08A` |
| `sceAvPlayerGetStreamInfo` | `77C15C6F37C0750C` |
| `sceAvPlayerGetVideoData` | `A37F915A71D58928` |
| `sceAvPlayerGetVideoDataEx` | `25D92C42EF2935D4` |

So the video path does **not** need firmware branches, and there is no evidence
anywhere that `GetVideoDataEx` is missing on a firmware that has the rest of the
library. The pointers in `compat.c` are there so that "missing" is a log line and
a fallback if it ever happens, not a trap - not because a gap is known.

## Which modules have to be asked for

- **Explicitly, by this app:** `libSceAvPlayer` (not preloaded for a game
  process; `ORBIS_SYSMODULE_AV_PLAYER = 0x00A5`, documented in OpenOrbis) and
  `libSceGnmDriver` (the decoder thread inside AvPlayer calls into it; loaded by
  sandbox path with a `/system/common/lib/` fallback, which is what the console
  needed).
- **Asked for by internal id anyway:** audio out, pad, user service, net ctl
  (`0x80000001`, `0x80000024`, `0x80000011`, `0x80000009`), plus system service
  and video out in `main.c`. A normal game process already has them; asking is
  harmless and is what keeps the same binary working in a context that does not
  preload them.
- **Never stated by Sony or OpenOrbis:** that imports are auto-loaded. The split
  above is inferred from the loader's preload tables, the toolchain's own samples
  (which call `sceVideoOutOpen` with no load) and field reports. Treated as
  strong evidence, labelled as inference.

## What the layer is, in code

`src/compat.c` / `compat.h`, called once from `main.c` after the module block:

1. loads `libSceAvPlayer.sprx` by sandbox path, then `/system/common/lib/`,
   keeping the module **handle**;
2. resolves `sceAvPlayerGetVideoDataEx` and `sceAvPlayerGetVideoData` by **name**
   through `sceKernelDlsym(handle, ...)` - the documented pattern, and the one
   PKGi, Apollo and the Piglet sample use. A sysmodule id is *not* a dlsym
   handle;
3. asks for the four internal modules above and logs each result;
4. writes one `compat:` line per answer, so a log from any console says what it
   found;
5. leaves the pointers NULL when anything fails, and `video_orbis.c` then calls
   the linked symbol exactly as every earlier build did.

## What no layer can do, stated plainly

- **A module the loader cannot resolve at startup still kills the process before
  `main`.** The app imports thirteen libraries statically; if one is absent the
  binary never runs, and runtime probing cannot help. The only lever is keeping
  that import list honest - and the eboot still imports Piglet and
  PrecompiledShaders for GPU code that never executes (see
  `docs/TOOLCHAIN-E2E-2026-11-25.md`).
- **A stub with the wrong module/library pair cannot be repaired at runtime**;
  that is toolchain data. What the app can do is notice the export it wants is
  not there under that name and fall back, which is the case the layer covers.
- **Firmware 11.00 and 12.x are not in ps4libdoc.** The nearest evidence for
  newer firmware is a PS5 12.70 log resolving the same AvPlayer NIDs, plus this
  console running 12.52 and delivering video. Anything beyond that is unverified.

## Reading the log

```
compat: avplayer module handle=23
compat: avplayer GetVideoDataEx=yes GetVideoData=yes
compat: audio out rc=0x00000000
compat: pad rc=0x00000000
compat: user service rc=0x00000000
compat: net ctl rc=0x00000000
```

`handle=` negative or `=no` on an export means the app fell back rather than
trapped, and the line names which. A non-zero `rc=` on a preloaded module is
expected on some contexts and is not an error worth chasing unless a feature
that needs it also fails.
