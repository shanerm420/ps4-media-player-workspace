# What a PS4 app is, and how this toolchain differs from the one Sony ships

Written 2026-11-25, at the owner's request: "explain what PlayStation and Sony and
OpenOrbis do differently from what everyone else does, specifically for the PS4,
including methods in the Sony SDK, and infer from the updated system what blanks
are still missing". Sources are public: OpenOrbis v0.5.4 headers and docs, the
SDL-PS4 port, the GDC 2016 memory presentation, Digital Foundry's Pro analysis and
psdevwiki. Sony's NDA SDK manuals are not public, so anything marked **inferred**
is reasoning from what is public, not a quotation from them.

## 1. The shape of the machine

A PS4 title is not a PC program drawing to a console. It is a FreeBSD-9-derived
Orbis OS process talking to Sony's own services, and almost every assumption a
desktop program makes is either wrong or expensive here.

- **Graphics is GNM, not OpenGL.** Sony's graphics API is a low-level command
  buffer interface: the app allocates GPU-visible memory, writes PM4 packets into
  its own buffers and submits them. There is no driver-managed context to hide
  that work. There is also no `libGLESv2.sprx` on a retail console — our own boot
  log records `libGLESv2 rc=0x80020002`. Piglet, the GLES2 implementation used by
  system software, can be loaded by homebrew and is the only GL-shaped path we
  have; that is what `src/gpu_vis.c` uses.
- **Memory is named by who controls it, and by which bus it is on.** "Direct"
  means the app reserves physical memory and maps it itself, at an alignment it
  chose; "flexible" means the OS manages it. "Onion" and "Garlic" describe the
  buses (CPU-friendly and GPU-friendly), not separate pots of RAM. So a port does
  not simply `malloc` — it decides which side is going to read the buffer and
  pays for getting that wrong on every frame.
- **Display is a flip queue.** VideoOut owns display buffers; the app renders into
  one and submits a flip. Submitting is not the same as waiting: the app has to
  pace itself, and a full queue is a state to handle rather than a thing that
  blocks politely. Our present path goes through SDL's PS4 video driver, which
  memsets the whole 8.3 MB buffer, copies the rows in, submits the flip and waits.
- **Audio is a port, not a stream.** AudioOut takes buffers of a fixed number of
  PCM frames (256–2048 in the reverse-engineered implementation) on a chosen
  profile. The resampler and limiter in `src/audio_core.c` exist because of it.
- **The app can be interrupted at any time.** The system menu, rest mode, a
  controller that sleeps, or the user closing the app from the PS menu are normal
  states, not error paths. Anything not written down is lost.

## 2. Sony's SDK versus OpenOrbis

The official SDK is a supported product: GNM and GNMX, AvPlayer, the audio
decoders, SaveData, UserService, AppContent, SystemService, PSN, plus the
proprietary linker and the real signing chain. OpenOrbis is a homebrew
replacement: headers, link-time stubs and packaging tools, with the README warning
that headers and stubs are incomplete and GPU support still on its roadmap.

Concretely, the parts that matter to this app:

| Concern | Sony SDK | OpenOrbis (what we have) |
|---|---|---|
| GPU | GNM/GNMX command buffers, supported | Piglet via EGL/GLES2, homebrew-only, and no GLES in SDL's accelerated slot |
| Video | AvPlayer + VideoOut wrappers | `libSceAvPlayer` declarations, VideoOut headers, partial docs |
| Audio | decoders, AudioOut | AudioOut is solid; MP3/decoding is our own minimp3 |
| Saves | SaveData containers, per-user | headers exist, incomplete prototypes; we use `/data/...` files |
| Lifecycle | launch params, suspend callbacks | `SystemService.h` declarations with little usable signature |
| Signing | real, per-title | `create-fself` produces a fake SELF, installable only on a jailbroken console |
| Linking | Sony linker | GNU-ld/LLD with `link.x`, a hand-written section map |

That table explains several things this project kept rediscovering: why a package
must be installed through Package Installer (fake-signed), why AvPlayer needed
hand-written prototypes, and why `param.sfo` has to be exactly right — the
launcher is the only thing validating our metadata.

## 3. What the public sources settle that our own notes had wrong

1. **SDL2 on PS4 has no accelerated renderer.** The PS4 render driver in the
   SDL-PS4 port is compiled out (`SDL_VIDEO_RENDER_PS4 && 0`); the software
   renderer is what runs, and it reports `SDL_RENDERER_SOFTWARE`. A `RenderCopy`
   that scales therefore runs `SDL_BlitScaled` on the CPU, and
   `SDL_HINT_RENDER_SCALE_QUALITY` has no effect on that branch. v128's claim that
   "the GPU scales the canvas" was false. It was measured and reverted in v134;
   what v128 genuinely bought — a canvas-sized upload instead of 1080p — is kept.
2. **"8.3 ms present floor" was a misreading.** 8.3 ms is the 120 fps frame
   budget. A PS4 port measuring direct VideoOut reports about 1.2 ms of present
   cost. Our 21.6–24.5 ms `flush` is our own full-frame copy, not the hardware.
3. **`sceKernelIsNeoMode()` is a mode, not a model.** A PS4 Pro in base mode
   reports 0, correctly. It is right for choosing budgets, wrong for claiming "this
   is a Pro".
4. **Canvas row alignment is a cliff.** A PS4 port measured a 1436-wide upload at
   ~50 ms against ~1.7 ms at 1440. Our step-3 canvas was 546 px — 2184 bytes a row,
   not a multiple of 16. v133 pads it.
5. **SDL and Piglet cannot be composited.** A window-surface flip and an EGL
   surface are separate presentation paths. A GPU look would arrive with no UI over
   it, which is why the GPU takeover stays off until the chrome is drawn in GL too.

## 4. Blanks inferred from the system, and what v134 does about them

- **A controller that disappears.** The app opened pad 0 once at boot and never
  looked again. On a console the pad sleeps, is swapped, or is taken by the system
  menu. **Fixed:** `SDL_JOYDEVICEREMOVED` drops the handle, `SDL_JOYDEVICEADDED`
  reopens it, and a once-a-second retry covers a pad that wakes without an event.
- **Settings lost to a power cut.** `config.ini` was opened for writing in place,
  so a close mid-write left a truncated file. **Fixed:** write `config.ini.tmp`,
  flush, close, then `rename()` over the real file.
- **Interruption without warning.** The app now recovers input after an
  interruption; audio and video already stop on their own paths. A suspend
  callback is **not** implemented, because OpenOrbis has no usable signature for
  one and inventing an ABI we cannot test is worse than not having it. Recorded as
  an open question, not as done.
- **Saves versus `/data` files.** Deliberate: `/data/ultimate-ps4-media-player/`
  is readable over FTP, which is how every console run is diagnosed. SaveData would
  hide that behind a container for no benefit to a single-user media app. If the
  app ever gains per-user profiles, this is the decision to revisit.

## 5. What remains genuinely unknown

- Whether Piglet can own the presentation while SDL keeps the interface, which is
  the only route to 60 fps at 1080p with the current architecture.
- What a suspend/resume callback looks like on 12.52 under GoldHEN, if it exists
  at all.
- Whether the 16-byte row alignment actually changes the console's `flush` cost.
  It is free on the host, which is why it shipped unproven rather than unshipped.
