# Compatibility: what varies, what this app can see, and what a row means

Written 2026-11-29 with v170, the build that first logs the firmware string.
This file exists because "works on PS4" is not a claim: a PS4 is a model, a
firmware, a jailbreak and a south bridge, and only some of those are visible to
a userland homebrew package.

## The four axes, and which ones matter here

| axis | examples | visible to this app? | affects this app? |
|---|---|---|---|
| **Firmware** | 5.05, 6.72, 7.02, 7.55, 9.00, 9.60, 10.01, 11.00, 12.52 | yes, `sceKernelGetSystemSwVersion()` | yes - module set, AvPlayer behavior, pad API |
| **Model generation** | CUH-10xx/11xx/12xx (base), CUH-20xx/21xx/22xx (Slim), CUH-70xx/71xx/72xx (Pro) | partly - `sceKernelIsNeoMode()` says Pro or not | yes where memory, decode or clocks differ |
| **Jailbreak / HEN** | GoldHEN 2.4b18.14, others | no | yes - it is what lets the package install at all |
| **South bridge** | Aeolia, Belize, Baikal | **no** | **not from userland** |

**The south bridge is recorded here because it was asked for, not because the
app can use it.** Aeolia (early base models), Belize (Slim) and Baikal (Pro) are
the bootloader/kernel-level chips discussed in PS4 Linux work; the difference
matters to a kernel, an exploit chain or a hardware initialisation sequence, not
to `scePadRead`, `sceAudioOutOpen` or `sceAvPlayerAddSource`. This app links
against `libSce*` userland libraries and never touches a south-bridge register.
**That is an inference from the platform literature, not a measurement this
project has taken**, and no row below may claim otherwise. If a future console
run contradicts it, the contradiction is evidence and this paragraph is wrong.

## The matrix

Every cell starts as `not tested` and only a console log moves it. There is no
"should work" column, because that is not a status.

| model | south bridge | firmware | status for v170 | evidence |
|---|---|---|---|---|
| CUH-10xx / 11xx (base) | Aeolia (inferred) | any | not tested | - |
| CUH-12xx (base) | Aeolia (inferred) | any | not tested | - |
| CUH-20xx / 21xx / 22xx (Slim) | Belize (inferred) | any | not tested | - |
| CUH-70xx / 71xx (Pro) | Baikal (inferred) | any | not tested | - |
| CUH-72xx (Pro) | Baikal (inferred) | any | not tested | - |

Firmware rows are added under a model when a log exists, not before. The
project's own console is a PS4 Pro on 12.52 with GoldHEN 2.4b18.14, evidenced by
the v1.03/v1.04 test-player logs and the owner's photograph; that is hardware
evidence for a different package and **does not transfer to v170**.

## What v170 logs, one line per fact

At boot, before the first frame:

```
console neo=1                          Pro (1) or base (0)
compat: firmware 12.52 (0x12520000)    the string and the numeric value
compat: avplayer module handle=N       the decoder module loaded, or a negative code
compat: avplayer GetVideoDataEx=yes    which frame-pull symbol this firmware exports
compat: audio out rc=0x00000000        each internal module this app calls into
compat: pad rc=...
compat: user service rc=...
compat: net ctl rc=...
```

Then whatever the run actually did: `audio: port open=yes`, `video: open ...`,
`picture: decoded WxH`, `config: loaded`. Those lines are the compatibility
result; the module handles alone are only the prerequisites.

A spoofed system reports a different firmware string, so the row quotes the log
line and the numeric value together; a disagreement between them is a finding.

## How to produce a row

1. Install `Ultimate-Media-Player-v170.pkg` from `/data/pkg/`.
2. Run it for two minutes: play one track, open one picture, try one film.
3. Pull `/data/PS4 Media Player/player.log`.
4. Send the `console neo=`, `compat:`, `audio:`, `video:`, `picture:` and first
   `frame:` lines, with the model number and the jailbreak version.
5. The row is written with the claim level from `hardware-test-log`: built,
   verified in build, or verified on hardware. Nothing above that.

## What is already known to differ across firmware

Recorded because it shapes what a row should look for, and each item is marked
with where the knowledge comes from:

- **Module availability** - `compat:` handles answer this per console. Measured
  by the app on the console that runs it; nothing here is assumed for a firmware
  the project has not seen.
- **AvPlayer symbol set** - `GetVideoDataEx` vs `GetVideoData` is asked at boot.
  Which one a firmware exports is read from the log, not from a table.
- **Pad reporting** - the d-pad is a hat on this console's mapping and L3 arrives
  as button 10/11; measured on the project's console, and a different firmware
  could report differently. The walk proves the handlers, not the numbers.
- **Neo mode** - `sceKernelIsNeoMode()` distinguishes Pro from base, which is the
  only model axis the app can see. Memory and decode ceilings follow from it.

## Researched 2026-11-29: what the public record settles

No console has run v172, so every row in the matrix above stays `not tested`.
What research *does* settle is which axes exist and which of them this app can
see. Sources: PSDevWiki (Southbridge, Homebrew Enabler), GoldHEN's release notes,
and the PS4 Linux projects' hardware notes; recorded as researched, not measured.

### Firmware is an axis, and GoldHEN support is the real gate

- GoldHEN 2.4b18 (the GitHub release) supports 5.05, 6.71/6.72, 9.00, 9.60,
  10.00/10.01, 10.50, 10.70/10.71, 11.00.
- The ko-fi channel builds go further: psdevwiki lists 2.4b18.9 as supporting
  11.02, 11.50, 11.52, 12.00/02, 12.50, 12.52, 13.00. **This desk's console is a
  PS4 Pro on 12.52 with GoldHEN 2.4b18.14** - a build the GitHub page does not
  list, which is why the release page is recorded as wrong for this machine.
- Consequence for this app: a package can exist for a firmware where the exploit
  does, and no package can run where GoldHEN does not. The compatibility question
  is therefore "is the exploit chain alive on this firmware", not "is this
  model supported".

### Southbridge: model number often does not settle it

From PSDevWiki's board table and two independent Linux projects:

| chassis | southbridge |
|---|---|
| CUH-10xx, CUH-11xx (fat) | Aeolia (CXD90025G) |
| CUH-12xx (late fat) | Belize (CXD90036G) |
| CUH-20xx (Slim) | Belize or Baikal |
| CUH-21xx, CUH-22xx (Slim) | Belize 2 (CXD90046GG) or Baikal (CXD90042GG) |
| CUH-70xx (Pro) | Belize |
| CUH-71xx, CUH-72xx (Pro) | Belize 2 or Baikal |

Two independent sources say the same thing plainly: **the model number alone
cannot tell Belize 2 from Baikal**, because both shipped under the same chassis
numbers depending on the motherboard. GoldHEN from 2.2.3 onward displays the
southbridge, and Linux reports it via PCI ids - neither is available to a
userland app on OrbisOS.

### What this app can honestly report

- firmware string (`sceKernelGetSystemSwVersion`) - logged as `compat: firmware`.
- Pro vs base (`sceKernelIsNeoMode`) - logged as `console neo=`.
- GoldHEN version and southbridge: **not visible to the app**. They come from
  GoldHEN's own UI or a Linux boot, and belong in a row typed by the owner.

So a compatibility row here is: firmware string + neo + the app's own
`audio:`/`video:`/`picture:`/`frame:` lines, with the southbridge filled in from
GoldHEN's display if the owner chooses to note it. Nothing is inferred into a
row that the console did not say.
