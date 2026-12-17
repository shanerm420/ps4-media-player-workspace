# Toolchain capability map, 2026-11-26

Six research briefs and a local inventory of the installed toolchain, organised as
known knowns, known unknowns, unknown knowns and unknown unknowns, ending in the
checklist of what is missing before any PS4 app can be built without a surprise.

**Measured surface, 2026-11-30:** [SDK-SURFACE-2026-11-30.md](SDK-SURFACE-2026-11-30.md)
— 163 headers, 14,555 declarations, **95.5% placeholders**, and what that means
for the PS4 Pro, the quick menu and background audio.

**Verdict.** This toolchain can build a wide class of applications, but not "anything
conceptualised". The envelope is: 2D software rendering and flips (proven here), GLES2
through Piglet **with precompiled shader binaries** (proven by two independent ports, no
Sony modules needed), raw GNM draws (hardware-verified by opengnm), PCM audio on several
ports, full pad input including motion, touchpad, lightbar and rumble, ordinary file I/O
on `/data`, sockets plus HTTP/SSL, save data (API present, unproven for homebrew title
ids), and hardware H.264 decode at 1080p. Outside it: PSN, trophy sync, system background
music, VR, a second graphical process, and - for now - compute on real silicon and 4K from
homebrew. Anything needing a 3D scene has to accept one colour target, 16-bit depth, no
MSAA, no float targets, and - in a `gde`/Piglet package only - a 768 MiB direct pool.

## What this round found that touches us directly

| Finding | Why it matters here |
|---|---|
| **The memory pool is set by the app's identity, not the `CATEGORY` string** - `PAID` + authinfo + `sce_module` layout - and the Piglet identity reports **768 MiB direct / ~255 MiB flexible** while plain `gd` reports **~4.4 GiB direct but only ~384 MiB flexible** (nx-on-orbis proved it with one ELF signed three ways; Ship of Harkinian measured the same 768 MiB) | We ship `gd` and log a 4608 MB direct pool, so a `gde` GL app defaults to 768 MiB direct and ~256 MiB flexible, raisable to 1792 by `DMEM_FLAG` though no source says `gde` may set it. The renderer question now has a measured price rather than a blocker, and the decision stays **under review**, not settled |
| **`ATTRIBUTE` bit 16 (`0x10000`) is "CPU mode (7 CPU)"**, bit 23 (`0x00800000`) is NEO mode | We set `ATTRIBUTE = 2`, only the default logout bit. But no public homebrew measurement supports the bit buying a core, and the best datapoint contradicts it: Conker-PS4 ships `gd` with `ATTRIBUTE 2` and logs per-core use of **seven** cores. The open question is "how many cores do we actually get", not "should we set the bit" |
| **TLS is broken in a `-pie` eboot** (toolchain #290, opened 2026-11-02): `thread_local` reads 0, because the CRT never calls `__init_tp`/`__copy_tls` and 473 `%fs:0x` sites bypass `__tls_get_addr` | Our `src/` contains **zero** TLS declarations. `third_party/stb_image.h` defines `STBI_THREAD_LOCAL` but only uses it for failure strings. No exposure - and this rules out `_Thread_local` for any future cache or per-thread scratch, because the reported cause is a missing bootstrap, not a missing flag |
| **`sceMsgDialogGetResult` always returns button id 2** (#266, since 2024) | We ship no dialogs. If we add one, YES/NO is unusable and we must either write our own in-canvas dialog or find the struct fix |
| **`scePadInit` has a crash report** (#285, CE-34878-0, closed unfixed) | Pad init is already on our list; it now has a known failure mode to watch in the first console log |
| **No TLS, no dialogs, no save data, no screenshot code in `src/`** | Those are additions, not repairs. Each has an untyped ABI or a known bug, so each is a small project of its own |

## The inventory we can link against

Installed toolchain: **164 `orbis/*.h` headers**, **422 `libSce*.so` link stubs**, and the
usual C/C++ runtime plus SDL2. A stub means the NID resolves; it does not mean the call is
typed. Counting real prototypes against `void name();` placeholders per module:

| Module | Typed | Untyped | What that means |
|---|---|---|---|
| `MsgDialog` | 8 | 0 | fully usable - except the result bug |
| `Http` | 31 | 74 | main path typed, URI helpers are not |
| `Net` | 30 | 138 | sockets typed, everything exotic is not |
| `GnmDriver` | 29 | 105 | draws typed; indirect/validate/Razor not |
| `Pad` | 16 | 69 | read/lightbar/vibration typed; motion **enable** not |
| `SaveData` | 12 | 22 | mount/umount/search typed |
| `AudioOut` | 11 | 54 | open/output/volume typed |
| `VideoOut` | 10 | 117 | open/buffers/flip typed; the rest is names |
| `AvPlayer` | **0** | **24** | every call, including `Init` and `GetVideoData`, has no prototype |

So the practical rule holds across the whole SDK: **you get the NID, not the API.** Any
module we adopt costs a hand-written header plus one hardware run to confirm the layout.

## Known knowns

Things we have proven here, with the evidence file, or that a named project proved on
retail hardware:

- Flip, buffer registration, and the ~17 ms present wait on our own console (§9).
- Software 2D at 1080p, texture upload, the visualizer's look ladder (`vis_art.c`).
- `sceKernelLoadStartModule` by sandbox path, and `sceKernelDlsym` for AvPlayer's two
  video-data calls (`compat.c`, v144).
- Audio out at 48 kHz, one grain blocking as the clock; default port volume is **not**
  0 dB - it must be set explicitly (OrbisDesk hardware log).
- Pad read with buttons, sticks, triggers, touch and timestamp (OpenOrbis `Pad.h`).
- Package build, install, 17/17 gates, and the toolchain's one weak spot fixed in
  `make` (v143).
- Glibc-free C11 app: **zero** `_Unwind_*`, `__cxa_*` or `_Z*` strings in our eboot.
- Hardware H.264 decode at 1080p60 is **measured** on an original PS4, FW 9.00:
  58.5-59.1 presented fps at 20 Mbps, decode 3.98-5.6 ms, NV12 conversion 1.9 ms, local
  drops 0.5-1.3% over 3-8.5 minute runs. The bottleneck is conversion and buffer
  contention, not the decoder. (A PS4 Cast 480-frame figure once cited here is retracted:
  that project says it cannot test on a console.) AvPlayer's **source types** are `FILE`
  and `HLS`; its container list is undocumented (A13).
- GLES2 through Piglet with **shader binaries only**: ioQuake3 ships 124 blobs and boots
  with both Sony shader modules deleted; Ship of Harkinian runs OoT at 60 fps.
- GNM draws on retail: 600 frames of a triangle at 60 fps via `sceGnmSetVsShader` /
  `SetPsShader` (opengnm-psbc, FW 9.00).
- `/data` is writable from an ordinary app (OpenOrbis `net_http` sample writes there);
  `/app0` is the read-only package mount; USB appears at `/mnt/usb0..7` only after the
  jailbreak patches the sandbox.
- One PKG carries exactly one content id and one category; reinstalling with the same
  title id is the working update path, and `/data` is outside the content so it survives.

## Known unknowns

Each entry says who can close it and what evidence would do it.

| Unknown | Closer | Evidence that closes it |
|---|---|---|
| Our frame times at the real ceiling, with Boost Mode on | console | one `paint` line per second |
| `compat:` block output, and whether dlsym fallbacks fire | console | first log after install |
| Isolated `paint` cost at 60 fps | console | ladder run with the flip wait understood as a wait |
| Thermals over five minutes | console | first vs last minute of one log |
| Poll-to-photon latency | console | two frames or fewer, measured (G4) |
| A look seen on a television | owner's eyes | one photo or one sentence |
| 12.x symbol and struct drift | nobody, publicly | ps4libdoc has no dump past 9.00; insurance is the unwinder audit |
| `FLIP_HSYNC` semantics | nobody, publicly | OpenOrbis defines it (=2) with no documented meaning and emulators ignore the value, but at least one project (XCloud4, release notes) says it uses the constant — so "nobody uses it" was wrong; what it does is still unknown |
| Compute dispatch on real silicon | community | opengnm's own docs contradict themselves; no published GPU result |
| HEVC decode from homebrew | community | hardware block exists (`libSceVdecShevc`); nobody has shown it |
| 4K through Videodec2 on a Pro | community | no project reports 2160p from homebrew |
| `sceSaveDataMount` with a `BREW` title id | us, on console | one mount + write + remount |
| Whether `ATTRIBUTE` bit 16 gives a 7th core to homebrew | us, on console | A/B: same build, bit on and off, six threads timed |
| MsgDialog result bug workaround | us or community | one dialog run reading a real button id |

## Unknown knowns

The dangerous quadrant: things we act on every day and have never written down as
assumptions. Each is a candidate for a probe, not a fact.

1. **That our link stubs match the console's firmware.** They are generated from
   ps4libdoc, which stops at 9.00; we run 12.52. Every NID we call has worked so far,
   which is evidence but not proof for the ones we have not called.
2. **That the SDL2 we link is the PS4 fork we think it is.** The present path, the
   4-bytes-per-pixel copy from a 3-bytes-per-pixel surface, and the flip are all that
   fork's behavior.
3. **That a package built here installs cleanly on a console that has never seen ours.**
   Every install so far has been an overwrite on one machine.
4. **That `/data` survives a reinstall in practice**, not just in the content model.
5. **That our 18 looks are aesthetically right.** None has been seen on a television;
   "distinct" was measured as pixel difference, which is not the same thing.
6. **That the build reproduces on another machine.** `BUILD_SRC` hashes `src/`,
   `third_party/` and the `Makefile`; the packages themselves are clock-stamped.
7. **That AvPlayer is the video path.** It is the one we resolved; Videodec2 is the one
   the measured 1080p60 projects use, and it needs Onion/Garlic memory and GnmDriver.
8. **That "no Sony SDK material" still holds** as we add precompiled shader blobs, which
   must be captured from a devkit-side compile, never copied from a PUP.
9. **That the memory pool we log is the pool we get.** 4608 MB is the big-app figure; a
   `gde` package would see 768 MiB, and nothing in our checks would notice the change.
10. **That our gates test what matters.** They catch a stale build, a truncated eboot and
    a missing icon; they do not catch a wrong struct layout or a missing NID until the
    console runs it.

## Unknown unknowns

You cannot list them; you can only build the instruments that would surface them.

- **One tiny package per subsystem** (`PROBE-*`): audio beep, pad print, dialog, savedata
  mount, USB stat, HTTPS GET, screenshot. Each is 20 lines and one console run, and each
  converts a whole column of the matrix from "declared" to "proven".
- **A second console or a second model** - the base/Pro difference is 1.3x at best and a
  different memory pool, and every third-party result in this file is single-console.
- **Fault injection**: pull the USB stick, kill the network mid-stream, truncate
  `config.ini`, fill `/data`. Recovery paths are where unknown unknowns live.
- **Differential builds**: same source, one flag changed (`gde`, `ATTRIBUTE` bit 16,
  `-O2` vs `-O3`), and compare the log's own numbers.
- **A read-back audit of every struct we define ourselves**, field by field against a
  second source, since a wrong offset is silent until it corrupts something.
- **A long soak**: two hours of the same content, watching for the pool leak class of bug
  (RetroArch's zink path leaked 9,280 bytes per frame before anyone noticed).
- **Ask what the console logs that we do not parse.** The `[PIG]` and `kernel` lines have
  already answered two questions we did not know to ask.

## Capability matrix

Status: **proven here** (we run it), **proven elsewhere** (a named project, retail
hardware), **declared only** (NID resolves, ABI is yours, no known success), **blocked**
(needs a privilege or a file we cannot ship), **impossible** (contradicts the platform).

| Subsystem | Status | Envelope | Cost to adopt |
|---|---|---|---|
| Flip / VideoOut | proven here | 1080p, 60/30/20 flip, ~17 ms wait, queue ~16 | - |
| 2D software | proven here | full-screen RGBA, any blend we write | - |
| GLES2 (Piglet) | **proven here** (sample, 2026-11-23) | **float and half-float render targets work, derivatives present, shader texture LOD present, timer query present** - measured on this console; MSAA absent, no MRT evidence, VAO/instancing unproven, max texture 4096, `glTexStorage2DEXT` fast, `glCopyTexImage2D` from the default FB costs seconds in other ports | the Piglet identity, 768 MiB direct, and the present path rewritten |
| Shaders | **proven here, in the sample** | this console loads `libScePrecompiledShaders.sprx` (handle 22) and ran the sample with **no** `libSceShaccVSH.sprx`; ioQuake3's 124 blobs are real, but its "62 programs", "1.5 MB" and "both modules absent" are unverified prose, and whether capture is per-stage or per-program is unsettled (A16) | system precompiled shader entries first (works here now); capture only if a custom shader is truly needed |
| GNM draws | proven elsewhere | of Sony's 207 `sceGnm*` exports, ~122 are stubs and ~85 real (the orbis backend uses **74** real externs); the "60 fps" reports are vsync soaks, and the only measured FPS in that project are 3.15-5 | our own command-buffer layer, or opengnm/freegnm |
| Compute | declared only | `sceGnmDispatchDirect/Indirect` typed, PM4 characterised; **no public on-console attempt** as of 2026-11-26 (OpenGNM's hardware runs are draws and an EOP write) | an experiment nobody has published |
| AudioOut | proven here | 48 kHz, S16/float, mono/stereo/8ch, several ports, 256-frame grain ~5.3 ms | a second port for UI sounds |
| Audio decode | declared only | OpenOrbis models AT9/MP3/AAC only; AC-3/E-AC-3/DTS live in `AudiodecCpu*`; every shipping project uses FFmpeg instead | bundle a decoder, not the system one |
| 3D audio | declared only | `Audio3d` and `Ngs2` are 100% untyped; no homebrew user found | write our own spatializer |
| AvPlayer | partly proven | `FILE` and `HLS` source types are confirmed; **MP4-only is unsourced folklore** - no project has reported a container rejection. NV12 out; needs GnmDriver loaded | already half-done in `compat.c`; containers are an open test |
| Videodec2 | proven elsewhere | AVC 1080p60 **measured**: 58.5-59.1 presented fps, 3.98-5.6 ms decode, 1.9 ms NV12 conversion, 0.5-1.3% drops (original PS4, FW 9.00); needs Onion/Garlic memory; HEVC and 4K unattempted | a second video path |
| Containers | ours to write | MKV/TS/fMP4 are pure CPU; 1080p H.264 software decode is ~24 fps on Jaguar | FFmpeg-class dependency |
| Images | proven here | stb_image covers PNG/JPEG/GIF/BMP; hardware decoders exist but buy nothing at UI sizes | - |
| Input | proven here | buttons, sticks, triggers, touch (2 fingers), motion, lightbar, rumble | motion **enable** call is untyped |
| Dialogs | declared only | `MsgDialog` typed but result bug; `SaveDataDialog` stubs only; `ErrorDialog` typed, no sample | our own in-canvas dialog is cheaper |
| Screenshot | declared only | system capture writes to the gallery, returns no pixels; own-image needs readback + `JpegEnc`/`PngEnc` | readback path |
| Save data | declared only | mount/umount typed; no confirmed homebrew `BREW` title mount; Apollo uses kernel mounts instead | one probe run |
| Filesystem | proven elsewhere | `/data` writable and global, `/app0` read-only, `/mnt/usbN` only under the jailbreak | - |
| Networking | proven elsewhere | BSD sockets; HTTP/SSL with init order and a cert callback that accepts everything | our own CA bundle if we want real TLS |
| Packaging | proven here | one content id per PKG, hundreds of MB of assets fine, reinstall = update | PlayGo digest space bug in LibOrbisPkg at scale |
| Cores / memory | partly proven | `gd` ~4.4 GiB direct / ~384 MiB flexible; Piglet identity 768 MiB direct / ~255 MiB flexible; identity sets it, not `CATEGORY`; no base-PS4 numbers exist publicly | one-line A/B, plus a core-count probe |
| VR | blocked | `Hmd*` are stubs, no homebrew exists | - |
| PSN / trophies | impossible | hardware attestation denies modified consoles; trophy sync needs PSN | - |
| System BGM | **allowed, semantics open** | console run 2026-11-30: `DisableMusicPlayer` and `ReenableMusicPlayer` both returned **0** - no authority refusal, unlike `sceLncUtilLaunchApp`'s `0x8094000F`; `IsBgmPlaying` returned `0x0035C000`, which is not a flag and did not move across the disable; `BgmCpuBudgetAvailable` = 1, `BgmCpuBudgetAcquired` = `0x80020000`. `MusicCoreServerClient` is still 22/22 stubs and the OS mixes its own music over us | `probe-bgm/` v1.01 (samples the value), `docs/API-TYPES-2026-11-30.md` |
| Second graphical process | impossible | one scan-out, one owner | - |

## Can we build it? Classes of application

| Class | Today | Binding constraint |
|---|---|---|
| Media player (ours) | yes | AVC 1080p; MP4/AAC through AvPlayer |
| 2D game or tool | yes | none beyond our own code |
| 3D GLES2 game | yes, with work | Piglet identity, 768 MiB direct, no MSAA, depth-texture FBO unproven |
| Emulator frontend with GLES2 core | yes, with work | same, plus CPU: no 8-bit index buffers, every draw costs a CRC widen |
| Network client / downloader | yes | own certificate acceptance |
| Save-editing tool | yes, with work | kernel mount path or a proven `SaveData` probe |
| Compute-heavy (physics, encoding) | no | compute unproven; CPU is 1.6-2.1 GHz Jaguar |
| VR | no | stubs only |
| Anything with PSN, trophies, cloud saves | no | attestation |
| 4K video from homebrew | unproven | only Sony's own Media Player reports 2160p |

## The checklist: what is missing to build anything

Each item names who closes it and the evidence that marks it done. Items C1-C4 make the
toolchain trustworthy; C5-C10 prove the surfaces we have never touched; C11-C17 are the
console's; P1-P7 are the instruments that surface what we have not thought of.

**Trust**
- [ ] **C1 Shader pipeline.** Capture blobs with `glPigletGetShaderBinarySCE`; ship them;
      boot with both Sony shader modules absent. *Done when:* a look renders on a console
      with `libSceShaccVSH.sprx` deleted.
- [ ] **C2 3D layer decision.** Compare opengnm/freegnm against GLES2 for our needs, in
      writing, with the memory pool as a first-class cost. *Done when:* one decision, with
      the 768 MiB figure on the record.
- [ ] **C3 Typed headers for what we adopt.** One header per module, field-offset comments,
      a second source per struct. *Done when:* `make check` includes a struct self-test
      that fails on a layout change.
- [ ] **C4 TLS and unwinder posture.** Zero `_Thread_local` (now true), zero `_Unwind_*`
      (now true), and a check that fails if either returns. *Done when:* the check runs in
      `make check`.

**Surfaces**
- [ ] **C5 Dialogs**: one probe; expect the result bug, then decide own-dialog vs system.
- [ ] **C6 Save data**: mount, write, remount with a `BREW` title id.
- [ ] **C7 Screenshot**: readback + `JpegEnc`/`PngEnc` to `/data`.
- [ ] **C8 USB**: `stat` each `/mnt/usbN`, compare `st_dev`, list a directory.
- [ ] **C9 HTTPS**: `net_http` init order, own CA bundle, no blanket accept.
- [ ] **C10 Second audio port** for UI sounds, gain-checked against the music port.

**Console**
- [ ] **C11** Frame times with Boost Mode on.
- [ ] **C12** Thermals, first versus last minute.
- [ ] **C13** Poll-to-photon latency.
- [ ] **C14** A look on a television.
- [ ] **C15** The `compat:` block.
- [ ] **C16** `ATTRIBUTE |= 0x10000` A/B: six threads timed with and without.
- [ ] **C17** `CATEGORY gde` A/B: what pool does the app actually report.

**Instruments**
- [ ] **P1** A `PROBE-*` package per subsystem, kept in the archive.
- [ ] **P2** A second console or model.
- [ ] **P3** Fault injection: no USB, no network, bad config, full `/data`.
- [ ] **P4** Differential builds (flag flips, opt levels).
- [ ] **P5** Field-by-field struct audit against a second source.
- [ ] **P6** A two-hour soak watching the pool line.
- [ ] **P7** A log-grep pass for lines we do not parse yet.

## What this means for the media player

- The GL renderer is now priced: exclusivity **and** a sixfold memory cut. It stays
  rejected until a 3D scene is the product and 768 MiB is enough.
- The video path is AVC 1080p; HEVC, 4K and MKV are ours to decode or not to support, and
  the documentation must say MP4/AAC rather than implying a general player.
- Audio decode and containers are CPU work we own; the system decoders are not a shortcut
  any shipping project took.
- The 7th core and the `gde` pool are two cheap A/B runs that could change a plan, and both
  are one line of package metadata.

## What we are not going to build

VR. PSN or trophies. System background music. A second graphical process. A 4K claim
without a homebrew measurement. Compute shaders until somebody publishes a hardware
result. Each is recorded here so a future plan cannot quietly assume it.

## Round two, same day: what closed

Six more briefs on the items above that looked researchable, then a read of `AGENTS.md`.
Nine items moved, and four claims were corrected - two of them ours, and two that came
from third-party ports and lose to what this console reported in November.

| Item | Verdict |
|---|---|
| **Pool size and what sets it** | **Corrected (A8).** `PAID` + authinfo + `sce_module` layout decides the budget, not the category string - nx-on-orbis signed one ELF three ways and got the big-app pool, a 768 MiB pool, and a layout that would not start. Plain `gd`: ~4.4 GiB direct, **~384 MiB flexible**. Piglet identity: 768 MiB direct, ~255 MiB flexible. **Every published number is a Pro; no base-PS4 pool measurement exists** |
| **`gde` alone is not enough for GL** | **Unsettled, and one claim of ours was wrong.** Conker's packaging helper carries a RetroArch-style `ATTRIBUTE 0x20814016` + `ATTRIBUTE2 0x6` branch with a comment that the sample's set gives no EGL display - credited to love-ps4 - but its own shipped package is plain `gd` with `ATTRIBUTE 2` (A15). So identity includes category, authinfo and `sce_module` layout; the exact attribute set is an open probe |
| **"No HDR, no float targets, derivatives unverified"** | **Rejected by our own console.** The Piglet sample run here on 2026-11-23 enumerated `EXT_color_buffer_half_float` **present** (half-float render targets work), float textures and float linear filtering present, `OES_standard_derivatives`, `EXT_shader_texture_lod` and `EXT_disjoint_timer_query` present; only `EXT_color_buffer_float`, `EXT_float_blend`, framebuffer fetch and sRGB are absent. The port-derived claim (RGBA8 only, HDR dead) is a different console state, and our own reading wins. **Contested at most one thing: MSAA**, which no source shows |
| **"You need devkit shader modules or captured blobs"** | **Already solved here.** This console loads `libScePrecompiledShaders.sprx` and runs the sample with `libSceShaccVSH.sprx` never requested. Blob capture is an alternative, not a prerequisite |
| **Does `ATTRIBUTE` bit 16 buy a 7th core?** | **Unsupported, evidence points the other way.** No homebrew measurement with `sceKernelGetCpumode` or 7-thread scaling; Conker logs seven cores with `gd` and `ATTRIBUTE 2`. The probe counts usable cores instead of setting a bit |
| **NID drift across firmware** | **Closed in our favour (A9).** A NID is a truncated SHA-1 of the export *name* plus a fixed salt, so names keep their NIDs on every firmware; the export *set* is what changes. No 12.52 dump circulates, so a diff stays impossible - but the wrong-address failure cannot happen |
| **TLS on `-pie`** | **Closed as "not a flag".** #290 is open with no comments and no PR; the reporter's cause is that the CRT never bootstraps TLS, so `__tls_get_addr` would not populate the block either. No shipping project passes `-ftls-model`; LÖVE adds a `__cxa_thread_atexit_impl` shim. Zero TLS stands, and it is not one flag from being lifted |
| **`sceMsgDialogGetResult`** | **Closed: no fix, no workaround.** #266 still open; the header's result struct is 44 bytes with `buttonId` at offset 8. Own in-canvas dialog |
| **Pad init crash (#285)** | **Closed as "no cause found"** - closed by its author with "it just fixed itself". The ladder from a shipping port: internal USR and PAD modules, `sceUserServiceInitialize`, `sceUserServiceGetInitialUser`, `scePadInit`, `scePadOpen` (A10). Our app reads the pad through SDL, so this matters only if we go direct |
| **Struct layouts** | **A fifth source class: emulators.** shadPS4 carries SaveData, Pad, AvPlayer, CommonDialog, AudioOut and Videodec2 declarations - field order and reserved arrays, not offset tables. Cross-check only, so a header we write carries `static_assert` on size and offset |
| **Compute, HEVC, 2160p** | **No change, now precise:** no public on-console attempt for any of them as of 2026-11-26 |
| **AvPlayer containers** | **Unresolved by evidence, not by test:** the only container with verified hardware playback is MP4; HLS is a separate source type that opens but is confirmed only for fMP4 audio; nobody has published a bare TS or MKV attempt. Wording must be "unsupported by evidence", never "rejected by the API" |
| **Shader capture granularity** | **Resolved: per stage.** Capture happens on a shader handle before linking and `glGetProgramBinaryOES` resolves NULL on this firmware. The system table (`scePrecompiledShaderEntries`, sentinel-terminated) ships only Sony's `texmap/*` and `swordfish/*` shaders - a 2D transform pair and UI shaders, no lighting |

What this does to the checklist: **C1 shrinks** to a decision (system precompiled shader
entries, which already run here, versus our own captured blobs), **C16 changes** to
"count usable cores", **C2 carries** the 768 MiB figure and the attribute requirement,
**C3 gains** the emulator cross-check plus `static_assert`, and **C4 is now the only safe
posture** rather than a cautious one.
