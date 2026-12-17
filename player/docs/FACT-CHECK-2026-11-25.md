# Fact-check register, 2026-11-25

Six briefs (one model, six scopes - see `AGENT-PRACTICE.md`, "What a spawned agent is") were set against the manifest's load-bearing
claims: the SDL-PS4 port's present path, the console's clocks, frame pacing and
memory bandwidth, GnmDriver and video decoding, GoldHEN and firmware support, and
PS5 backward compatibility. Every claim below was checked against primary sources
where they exist - the port's own source, ps4libdoc's per-firmware dumps, Sony's
support pages, GoldHEN's releases - and against this project's own measurements.

Two rules apply to the table: a measurement is not wrong because its explanation
is, and an explanation is not a measurement. Most of what follows is the second
kind of correction.

## Confirmed

| Claim | Verdict | Evidence |
|---|---|---|
| Compatibility varies by firmware, not by model | **true** | one system-software image for launch/Slim/Pro; ps4libdoc dumps are firmware-indexed only |
| AvPlayer's 26 exports carry identical NIDs on 5.05, 6.72 and 9.00 | **true** | three ps4libdoc dumps, byte-identical NIDs |
| A `dlsym` handle comes from `sceKernelLoadStartModule` by path, never a sysmodule id | **true** | OpenOrbis Sysmodule docs; PKGi, Apollo, Piglet sample |
| The window surface is 24-bit `SDL_PIXELFORMAT_BGR888` | **true** | `PS4_CreateWindowFramebuffer`, `SDL_ps4video.c` |
| Presenting memsets the whole buffer, copies rows at 4 bytes a pixel, flips and waits | **true** | `PS4_UpdateWindowFramebuffer` |
| The port has no GPU renderer: `PS4_CreateRenderer` prints "please use software renderer" and returns NULL | **true** | `src/render/ps4/SDL_render_ps4.c`, compiled out in `SDL_render.c` |
| The SHARE menu is unavailable during PS4 gameplay on PS5 | **true, official** | Sony's backward-compatibility support page |
| GoldHEN's GitHub release page stops at 2.4b18 / firmware 11.00 while 12.52 works | **true** | release page vs psdevwiki; 12.52 support arrived in 2.4b18.7 |
| The eboot imports Piglet and PrecompiledShaders for code that never runs | **true** | `strings eboot.bin`, `gpu_vis.c` |
| Eighteen visualizer styles | **true** | `vis_style_name()` counted |

## Corrected

| Claim as recorded | Verdict | What is actually true | Action |
|---|---|---|---|
| "The console libc has **no working `CLOCK_MONOTONIC`**; `clock_gettime` fails" | **false** | `CLOCK_MONOTONIC` is exported from libkernel (id 4) and works - Sony's own shell timestamps with it. The pre-v111 `0.000` lines were an unchecked return over a zeroed `timespec` in our logger. `sceKernelGetSystemTimeWide`, which we had as a fallback, is a PSP/Vita call and not a PS4 export at all | **A6** in `AGENTS.md`, §9 |
| "The 21.6–24.5 ms `flush` floor is the full-frame canvas copy" | **false attribution** | The floor is a **vblank wait**: `FLIP_MODE_VSYNC` + `WaitOnFlip` over the flip equeue. The copy is ~8.3 MB read + 8.3 MB write ≈ 1 ms even on a pessimistic 10–20 GB/s CPU path; 22 ms would need 377 MB/s, slower than a USB 2.0 stick | **A7** in `AGENTS.md`, §9 |
| "No screen can exceed 30 fps until the present path changes" | **false as a cause** | The ceiling is **60 fps** with a floor near 1.4 vsyncs. A screen drops under 30 fps only when its own work exceeds a vsync - which the visualizers do, at 16–40 ms of rasterization | open problem 2 rewritten |
| "The console runs the same path about **4× slower** than the host" | **unverified** | Independent PS4 ports measure 5–13× per core against a modern desktop; our own host/console pair was never measured at one quality step, so no factor belongs in the rules | measurement rule rewritten |
| "The kernel and GoldHEN report an unresolved import" | **wrong author** | The message is emitted by the console's own module loader as `0xa0020101 PRX_NOT_RESOLVED_FUNCTION`; GoldHEN's presence is incidental | `docs/COMPATIBILITY-LAYERS.md` |
| "`libSceGnmDriver` is not loaded for free and must be loaded explicitly" | **overstated** | An eboot that imports it gets it resolved at start - opengnm and xash3d-fwgs call `sceGnm*` with no load. Explicit loading matters for a module loaded **later**, which is our case: AvPlayer → VdecSavc | kept, with the reason |
| AnyPS5 #3094 shows PS4 homebrew running on a PS5 without GNM | **misattributed** | AnyPS5 is a PC reimplementation on Windows with no PS4 hardware. Real PS5 backward compatibility runs the PS4 GPU in a legacy GCN mode and the PS5 module table carries `libSceGnmDriver` (0x80000052) | `docs/PS5-AND-FORWARD.md` corrected |

## New facts worth having

- **The port's row copy is wrong.** The surface is 3 bytes a pixel; the copy moves
  4 bytes a pixel per row, so each row reads past its end. That is a bug in
  SDL-PS4, not in our code, and it is one more reason the present path is not the
  place to optimize.
- **The flip wait is an equeue wait.** `sceVideoOutWaitVblank` appears nowhere in
  that driver; the wait loops on `sceVideoOutIsFlipPending` and
  `sceKernelWaitEqueue`. `sceVideoOutSubmitFlip` itself does not block.
- **Flip rate cannot go above 60.** The enum is 60 / 30 / 20 Hz (0/1/2), a divisor
  of vblank. A 119.88 Hz output mode exists in the SDK but OpenOrbis exposes no
  wrapper and neither SDL-PS4 nor Mesa-orbis uses it.
- **`libSceVdecSavc` really does import `libSceGnmDriver`** (ps4libdoc 9.00
  `shared_object_names`), so the decoder-needs-GNM story is structurally true even
  though the "audio but no frames" symptom is only reported by one project.
- **12.50/12.52 are reported unstable** by the community: kernel panics during
  exploitation, and "unsupported firmware" replies for 12.52 in some tools. That is
  a plausible alternative explanation for an occasional boot failure on this
  console, and it belongs in the crash runbook before any code is suspected.
- **A way out of the present floor exists** if it is ever worth it: bypass SDL
  video, own the VideoOut buffers, and keep SDL for audio and pad only - the
  approach SRB2-PS4 takes. That removes the memset, the row copy and the flip wait
  from the app's frame entirely. Not built; recorded as the candidate.

- **A second SDL fork exists and it has the GPU path.** The tree the toolchain
  links (`OpenOrbis/SDL-PS4`, the znullptr port) is software-only and is the one
  this app runs on. `PacBrew/SDL` - the fork Cpasjuste packages in
  `ps4-openorbis-portlibs` - rewrites the PS4 driver around EGL/Piglet GLES and
  has no framebuffer present path at all. That is a ready-made route to SDL chrome
  plus a GL visualizer, and it is the first thing to price if the GPU work is ever
  reopened. Recorded, not adopted: swapping SDL forks would change every measured
  number in this project at once.

## Round two, same day: six more briefs

The second batch took the questions round one left open. It closed the biggest
one in the project and corrected my own correction.

| Claim or question | Verdict | Evidence |
|---|---|---|
| A Piglet/GL surface can share the screen with SDL's software window | **false - closed** | mesa-ps4's EGL platform: "the console has exactly one scan-out… two owners of the same device"; shadPS4 refuses a second open with `RESOURCE_BUSY`; SDL's own driver already holds a VideoOut handle. No project anywhere mixes SDL software UI with Piglet |
| The 11-23 renderer decision ("Piglet for visuals, SDL keeps chrome and flip") is buildable | **false** | follows from the line above: text and chrome must move into GL with the visuals, or neither moves. `MANIFEST.md` §5 amended |
| `sceVideoOutSubmitFlip` blocks for a vblank | **false** | it returns once submitted; the block is SDL's own `WaitOnFlip` spin on `sceVideoOutIsFlipPending` with two buffers |
| The 8.3 MB copy costs ~1 ms (my A7 wording) | **corrected again** | measured on PS4: 8.3 MB frame copy 2.3 ms (~3.5 GB/s, mesa-ps4), 720p present 1.2 ms (AJ). So ~5 ms copy+memset and ~17 ms wait out of 22 ms. A7 now quotes the measurement, not my arithmetic |
| The PacBrew/SDL fork is a drop-in with a GPU path | **no** | its driver is EGL/Piglet only, no framebuffer path, and it needs `libSceShaccVSH.sprx` - the runtime shader compiler retail firmware does not ship. Every project using it ships 4.74 devkit modules, which this project may not do |
| AvPlayer "audio but no frames" is unexplained | **explained** | the pipeline is audio-clocked: frames flow only while audio is pulled at real-time pace. Also `AddSource(url)` fails on 11.02 (needs `fileReplacement` callbacks on your own stack), `autoStart=1` fires PLAY without READY, and NV12 comes back with `pitch = align64(width)` |
| Software H.264 is impossible on this CPU | **false** | 720p60 measured at 62 fps on a Pro (FFmpeg, own VideoOut present); 1080p24-30 realistic; 1080p60 only with fast-decode flags and no CPU scaling |
| The app must do something when the system UI opens | **yes, and it is known what** | once GnmDriver is loaded the system cannot suspend until `sceGnmSubmitDone`; the non-game stop reason is `CPU_FAULT_SUBMITDONE_TIMEOUT_IN_SUSPEND_ASYNC`. Poll `isSystemUiOverlaid`/`isInBackgroundExecution`, stop flipping, call submitDone while away - which is what v139 already does |
| `APP_VER` should be `01.44`, not `1.44` | **convention says padded; our value is what works** | psdevwiki documents `XX.YY` (e.g. `01.00`) and LibOrbisPkg defaults to it, but every OpenOrbis project writes unpadded and installs. Changing padding now risks the installer reading the new string as *older* (`SCE_APP_INSTALLER_ERROR_APP_VER`). **Decision: stay unpadded until a console test, then decide** |
| `CE-33481-9` is the param.sfo-key error | **not supported** | that code is `SCE_SYSFILE_UTIL_ERROR_KEY_NOT_FOUND`; the documented content-id mismatch is `CE-34629-4`. Our earlier attribution was inference and is now labelled as such |

## Round three: the last publicly answerable questions

| Question | Answer | Evidence |
|---|---|---|
| Can presentation skip the vblank wait? | **Yes, with a queue** - depth about 16 flips, and mesa-ps4 blocks only once the producer runs ahead. The cost is tearing when a cheap frame laps the display and up to ~16 frames of latency. No project shows >60 fps on screen: the flip rate is 60/30/20 only | `wsi_orbis.c` comments and measurements; OrbisDesk's async presenter showed 115-140 presents/s delivering ~57 |
| Does `FLIP_HSYNC` tear or shorten the wait? | **Unknown, publicly** - the constant exists with no documented semantics; shadPS4 ignores the value, GPCS4 never implemented the call, and no project uses it | OpenOrbis `_types/video.h`, emulator sources |
| Is a Pro faster than a Slim for our app? | **Not unless Boost Mode is on** - in base compatibility mode the Pro runs the CPU at 1.6 GHz and cuts memory bandwidth. Cache is identical, so single-thread CPU work scales with clock (1.3x), nothing more | Digital Foundry; WWHD port's "turn on Boost Mode" |
| What does our video path actually support? | **`FILE` and `HLS` source types are real; MP4 is the only container with verified playback** - MKV and TS are untested anywhere (A13). MKV, TS, VP9, AV1 are not; HEVC is claimed by some projects but unverified on hardware. Sony's own Media Player app supports far more, but that is a different pipeline - not evidence about AvPlayer | reverse-engineered `orbis_avplayer.h`, shadPS4 `IsStreamSupported`, Stremio's container sniff, Sony's Media Player format page |
| Does firmware 11.00's removed unwinder symbol endanger us? | **No - audited** | our eboot contains **zero** `_Unwind_*`, `__cxa_*` or `_Z*` strings: the app is C11, exceptions are never generated, and the linker dropped libc++ entirely. The hazard affects C++ binaries that throw |
| Are more symbols missing on 12.x? | **Unknown and unknowable publicly** - ps4libdoc has no 11.00 or 12.x dump, so nobody can diff. The insurance is the same: never let `_Unwind_*` come from the system module, which for us is already true | ps4libdoc branch list |

## Round four: capability claims tested

| Claim | Verdict | Evidence |
|---|---|---|
| "`CATEGORY gde` is what gives Piglet its memory" | **Corrected - A8** | nx-on-orbis signed one ELF three ways: big-app pool, 768 MiB pool, and a layout that would not start. `PAID` + authinfo + `sce_module` layout decides; the category string is one input |
| "Piglet has no float or half-float render targets, and HDR is dead" | **Rejected by our own console** | the sample run here 2026-11-23 enumerated `EXT_color_buffer_half_float` present, float textures and float linear filtering present, derivatives and shader LOD present. The port claim describes a different console state; ours wins until remeasured |
| "`gde` is sufficient for EGL" | **Unsettled** | one project's packaging helper carries a RetroArch-style attribute set, with a comment that the sample's set gives no EGL display - credited to love-ps4, not measured there; that project's own package is plain `gd` (A15) |
| "A devkit shader module is needed" | **No, not here** | this console runs the sample off `libScePrecompiledShaders.sprx` with `libSceShaccVSH.sprx` never requested |
| "The 7th-core bit buys a core" | **Unsupported** | no homebrew measurement with `sceKernelGetCpumode` or 7-thread scaling; Conker logs seven cores with `gd` and `ATTRIBUTE 2` |
| "NIDs may have drifted on 12.52" | **Closed - A9** | a NID is truncated SHA-1 of the export name plus salt `518D64A6…`, so names keep their NIDs on every firmware |
| "TLS is one build flag away" | **No** | #290 open, no comments, no PR; the CRT never calls `__init_tp`/`__copy_tls`, so `__tls_get_addr` would not populate the block |
| "Struct layouts can be taken from OpenOrbis" | **Partly** | emulator sources give field order (shadPS4: SaveData, Pad, AvPlayer, CommonDialog, AudioOut, Videodec2); offsets are computed, so `static_assert` is mandatory |
| "The pad crash has a known cause" | **No** | #285 closed as "fixed itself"; the ladder is USR/PAD modules → `sceUserServiceInitialize` → `GetInitialUser` → `scePadInit` → `scePadOpen` - **A10** |
| "Compute / HEVC / 2160p are just unproven" | **Sharper** | no *public on-console attempt* exists for any of them as of 2026-11-26 |

## Round five: the lie audit

Six briefs instructed to *falsify* the claims this project rests on, then an arithmetic check
of our own numbers. Six claims failed. Two were fabricated attributions, one was a
misattribution, one an inverted branch read, one an overstated repo, and one a whole
third-party result that has to be retracted.

| # | Claim as it stood | Verdict |
|---|---|---|
| **A11** | "A PS4 port measures an 8.3 MB frame copy at 2.3 ms (~3.5 GB/s)" | **Confirmed (with a caveat) - the first round's verdict was wrong.** No source was found in round one, so it was called fabricated. Round two found it: mesa-ps4's `wsi_orbis.c` records "the copy … costs **2.3 ms of a 21.9 ms frame** - over a tenth of the frame to move 8100 KiB". 8,294,400 B / 2.3 ms = 3.6 GB/s, matching "~3.5". The citation stands; what was wrong was only that we said "a PS4 port" instead of naming it. **Lesson recorded: an agent failing to find a source is not evidence that none exists** |
| **A11b** | "frame times come out as whole multiples of 16.7 ms" | **Corrected, and the first-round model was also wrong.** 21.6 ms is 1.30 vsyncs. Round two proposed `ceil(work/vsync)` (no extra vblank) - but that cannot produce 21.6 ms either, and the same round's own quote (a 21.9 ms frame for a 5.2 ms copy) refutes it. The model that fits **all five** of our points and theirs is **total = one vblank + work**: 0 + 16.7 = 16.68; 4.9 + 16.7 = 21.6; 5.2 + 16.7 = 21.9; 16.6 + 16.7 = 33.34; 50 + 16.7 = 66.7; 66.6 + 16.7 = 83.3. The "multiples" wording was the symptomatic claim, not the model |
| **A12** | "opengnm: 85 of 207 `sceGnm*` are real; 600 frames of a triangle at 60 fps" | **Misattributed and overstated.** The 122/207 stub count is a finding about **Sony's firmware**, not opengnm; "~85" is approximate and the backend uses **74** real externs; the stub return is not uniform. The 600-frame run is a **vsync-paced no-error soak** from `opengnm-psbc` that validated shader binaries - not a performance measurement; the only measured FPS in the project are 3.15, 4.61 and 5 |
| **A13** | "AvPlayer plays MP4/H.264/AAC; MKV, TS, VP9, AV1 are not supported" | **Folklore with a traceable origin.** `FILE` and `HLS` source types are real; the container list is unsourced, and the sentence is verbatim the **Apple AVPlayer** story, which shares the name. Stremio blocks MKV in its *own* code before calling the library and lets non-`ftyp` input through; no project has reported a container rejection. TS inside HLS is plausible because HLS on this platform usually means TS segments. Sony's Media Player proves the *hardware* handles MKV/TS, not that AvPlayer does |
| **A14** | "PS4 Cast: hardware H.264, 1080p60 run of 480 frames with 5 late drops" | **Retracted as evidence, replaced by better evidence.** The repo is AI-authored, its `PROJECT.md` says the author **cannot test on the console**, and its own notes record ~40% drops on 720p. But round two found the measured figures that were missing: the Moonlight fork's field reports give **58.5-59.1 presented fps** at 1080p60/20 Mbps on an original PS4 FW 9.00, **3.98-5.6 ms decode**, **1.9 ms NV12 conversion**, and 33-276 local drops over 3-8.5 minutes. Decode is 24-33% of the frame; the shortfall is conversion and buffer contention |
| **A15** | "Piglet needs `gde` plus `ATTRIBUTE 0x20814016` + `ATTRIBUTE2 0x6`, as Conker ships" | **Inverted branch read.** Those values exist in Conker's packaging helper on the *retroarch* branch; `package-conker.sh` selects the **plain** branch (`gd`, `ATTRIBUTE 2`). The EGL-failure note is second-hand inside that file, credited to love-ps4. What survives: nx-on-orbis's three-layout measurement (same ELF; no `sce_module/` does not start; Piglet-style starts at 768 MiB; OpenOrbis sample layout starts at ~4.4 GiB and ~2.1 GHz) and SoH's 768 MiB / ~255 MiB |
| **A16** | "ioQuake3 ships 124 blobs (~1.5 MB) covering 62 programs and boots with both Sony modules absent" | **Partly confirmed, with the disputed part resolved.** The per-stage question is settled: capture happens on a **shader handle before linking**, `glGetProgramBinaryOES` resolves NULL on this firmware, and the export is a getter whose parameter name came from the alias - so **per-stage is right**, and 124 blobs = 62 programs follows. Unverified remains the 62-program list (prose only), the ~1.5 MB (looks ~25% high) and the "both modules absent" boot (prose, no artifact) |

### Round five, note on method

Round one called the 2.3 ms citation fabricated because six searches found nothing. Round two,
asked to *verify the correction*, found it in a file nobody had opened. That is the loop
working as intended: a failed search is a null result, never a verdict, and any "does not
exist" conclusion needs a second round before it goes into a document.

## What this does not settle

The exact hardware errno for an invalid clock id, PS4 DRAM bandwidth measured on
real hardware, whether `ORBIS_VIDEO_OUT_FLIP_HSYNC` tears instead of waiting, and
any first-hand log of a PS4 eboot calling `sceGnm*` successfully on a PS5 in
backward compatibility. Each is named rather than assumed.
