# Decisions


Moved out of `MANIFEST.md` section 5 on 2026-11-26, unchanged, in the

manifest split. Same text, same order, same dates. `MANIFEST.md` section 5

is the index and the pointer; the section number still refers to this

material, so a citation of `§5` elsewhere resolves here.


---


## Decisions — **M5 · decisions and their rejections**



- **The four remaining sections are the shell's, not six screens on one
  machine (2026-11-26).** Phase 2 puts the music library, videos, pictures and
  settings on the same spine-and-stage geometry as the home screen and deletes
  the shared prompt bar, so the actions live on the content: transport under the
  progress it moves, next/previous on the picture's own thirds, and in settings
  each row carrying its own value and arrows. Rejected: keeping the two-card
  settings column, which was a second layout language for one screen; rejected:
  a per-section header plaque, which is what made v119-v124 read as one app
  wearing six skins. Phase 2 does not cover the file browser, the full-screen
  video HUD or the full-screen visualizer - those three still draw the old
  chrome.

- **The interface is rebuilt as a spine and a stage, not a row of doors
  (2026-11-26).** Chosen on the owner's instruction to start the redesign over
  from the charter's rules rather than repaint the v124 screen. A section is a
  place on a six-row spine down the left edge, each with its own media colour;
  the stage beside it shows what the place holds now - the running look with its
  track and progress, or the place's own mark and count - and carries the two or
  three actions that belong to it, so no screen shows a prompt for a button that
  does nothing there (§3.1 of the charter). The archive is a new section, not a
  hidden page, because the owner asked for it to be findable. Rejected:
  recolouring the v124 home, which kept the five equal tiles and the strip of
  chrome across the foot that the charter names as the problem; rejected:
  folding the archive into settings, where nobody would look for an
  encyclopedia. Phase 1 covers the home screen and the archive only - the music,
  video, picture and settings screens still draw the old chrome and are phase 2.

Each entry: what was chosen, why, and what was rejected.

- **The interface is authored on a design system, not per screen (2026-11-25).**
  Chosen, on the owner's instruction: one type ramp, one spacing scale, four
  corner radii and one slab material, so a screen cannot drift into its own
  look. Boxes stop carrying structure - type size, air, shadow and a single
  accent do - because the previous pass (panels around panels, a numbered rail,
  chips everywhere) read as a decade-old interface even when each screen was
  tidy on its own. Rejected: continuing to refine each screen in place, which is
  what produced v121-v123. The owner's test for this pass: the gap between what
  the player looks like now and what it should look like must equal Windows 98
  to Windows 11, and the icon must still be their own PS4 artwork (never a mark
  invented here).
- **Native PS4 homebrew with OpenOrbis, C11, no Sony SDK.** Rejected: porting an
  existing player, or a scripting layer — both cost more than they save and
  neither teaches the platform.
- **SDL2 (the SDL-PS4 port in the toolchain) for UI and drawing.** Rejected:
  raw GNM — a month of work before a first picture.
- **Our own rasterizer for the visualizers** (`src/vis_art.c`) rather than
  pre-rendered video or shaders. Rejected: per-style shaders (the JS/GL era of
  the project) because the PS4 path is a software canvas. **Under review since
  2026-11-23**: the graphics standard in §1 requires the best the console can do,
  and the audit decides whether the software canvas is still the right home for
  any of the eighteen looks. Not overturned yet — nothing has been measured
  against a GPU path — but no longer settled either.
- **The graphics standard outranks the software canvas (2026-11-23).** Chosen:
  measure every look against what the console's GPU can do and move rendering
  onto it where that wins, rather than keeping on tuning the rasterizer. The
  requirement is the owner's; the plan is the audit's. Rejected: declaring the
  current look finished because the software path is what exists — that would
  answer the wrong question.
- **Quality trade-offs are logged, dated and revisited (2026-11-23).** The
  quiet defaults are decisions, not backgrounds: the quality ladder's step-2
  budget of 88 ms, `budget_ms = 62` as a manual way to prefer 20 fps over
  sharpness, and the stepped canvas at steps 2 and 3 all sit in §5 and §6 with
  their reasons. Rejected: leaving them implicit in `appcfg.c` defaults, where
  they read as design rather than as choices that expired.
- **GPU paths are tested in a fixed order, smallest sample first (2026-11-23).**
  piglet/GLES2 from the toolchain first, because the headers and a sample are
  already on this machine; then OpenGNM and its shader compiler; then the
  experimental stacks. Chosen so that a failure at each level is informative and
  cheap. Rejected: starting with the most capable stack — an unproven Vulkan
  layer on an unproven firmware is the worst place to discover a problem, and
  nothing about it would be measurable on the console first.
- **No MilkDrop-style effect until a GPU path is proven (2026-11-23).** The
  warp-feedback idea is recorded as a candidate (§9), not a plan. Rejected for
  now: porting projectM wholesale — its presets are shader-and-equation driven
  and its licence needs checking, and it assumes a GPU path that does not exist
  here yet.
- **The GPU test is its own package, not a player build (2026-11-23).** The
  sample ships under `BREW00093` with its own content id, so it cannot overwrite
  the player and it does not consume a version number: the player is v116 now
  and the next player build is v117. The player's source was not touched.
  Rejected: folding the test into the player — it would put an unproven driver
  path into the app that has to work, and a crash would be ambiguous between the
  sample and the player.
- **No visualizer is rewritten for the GPU until a path is confirmed on this
  console (2026-11-23).** A failure of this sample is a fact about the sample,
  not a verdict on the console: log it, then test the next alternative one at a
  time, in the §9 order. Rejected: starting the port against piglet now — if the
  module or symbol situation is wrong at 12.52, the port is wasted work on the
  wrong API.
- **Header: fit the text to the emblem's edge (2026-11-23).** `text_fit()` trims
  and adds `...`, using the same geometry the emblem is drawn from so they cannot
  drift. Rejected: scrolling the line — motion in an otherwise still header, and
  it needs its own timer; hard clipping with no mark — it looks like a broken
  filename, which is what was reported.
- **`[quality] budget_ms = 62` stays an option, not a change (2026-11-23).** It
  would move Liquid to step 3: 20 fps at a third of the canvas instead of 15 at
  half. Recorded because it is the only interim lever that exists; rejected for
  now because it trades sharpness for smoothness and still misses the standard.
- **A 960×540 room baked once per skin, upscaled once, then blitted unscaled.**
  Rejected: drawing the room live (325 ms a frame on console) and blitting a
  scaled texture every frame (45 ms a frame, measured).
- **Built in slices, not all at once.** Rejected: pre-baking all four skins at
  startup (+1.3 s of launch) and making the bake cheaper by changing its maths
  (would change the look, and float rounding is not free to prove).
- **Quality ladder judged on the whole frame, not the rasterizer alone**
  (`vis_art_frame_ms()`). Rejected: judging paint only — it kept looks at a step
  the frame could not afford.
- **Keep the visualizer's cheap elements at every step.** Rejected: gating by
  `s_paint_step`, because the console settles at step 3 and never climbs back, so
  gated elements simply never appear.
- **Judge looks with the host renderer at a pinned step (`VIS_STEP`) instead of
  waiting for console screenshots.** Rejected: asking for a capture of every
  change — the round trip is slow and the host runs the same code.
- **Bench an untouched look as a drift control.** Adopted after the host was
  measured 6–10% slower between sessions, which made raw before/after numbers
  meaningless in both directions.
- **FTP is the only delivery path, both directions.** Packages go to
  `/data/pkg/` and are installed from Package Installer's Hdd source; logs,
  screenshots and `config.ini` come back over the same connection. Rejected:
  USB (the common tutorial route) — the owner does not use it, and writing steps
  for a method nobody runs is how a build loop rots. Also rejected: pushing
  packages through PayLoader/BinLoader on 9090, which sends payloads, not
  packages.

- **GPU test logging is its own package and its own module (2026-11-23).**
  The second logged build writes with `sceKernelOpen`/`sceKernelWrite`/
  `sceKernelFsync` from the first statement of `main()`, tries six locations and
  records every return code, redirects fd 1 and 2 at the first file that opened,
  fsyncs each line, and heartbeats for 30 s. It keeps title id BREW00093 and the
  same content id so it replaces the earlier logged build, and it uses no player
  version number. Rejected: a second `freopen` variant — the first failed
  silently, and a second guess would fail the same way with the same silence;
  rejected: logging built into the player — the player is not under test and its
  source stays untouched; rejected: USB-only output — the owner's loop is FTP
  and no stick is part of it, so USB is a fallback tried third, not the plan;
  rejected: a thread that writes asynchronously — one more moving part in a
  build whose only job is to be readable.
- **The stage log is v3, and v2 is superseded without ever running
  (2026-11-23).** Numbered stages plus a frame line every 60 frames turn a
  truncated file into a location, which is the whole point of the build. v3
  keeps the kernel-call writer, the six-path table and the fsync per line.
  Rejected: sending v2 as well — two packages with the same title id means the
  second install silently replaces the first, so there would be one result and
  two candidates; rejected: drawing the stage number on screen — it needs a
  texture and a program the sample does not have, and a clear-color tint would
  mean editing `Render()`, the drawing path this build must not change;
  rejected: creating a test half-float render target to prove support — a
  fragile driver is exactly what this run is measuring, so the extension list
  and the limits answer it without allocating anything.
- **Piglet/GLES2 is where the visualizer work goes (2026-11-23).** Confirmed on
  this console rather than argued: EGL 1.4, a config chosen, `GL_RENDERER:
  Piglet`, ES2 shaders with derivatives and float/half-float texturing, and
  120 fps on the sample. The plan is one look on the GPU with half-float render
  targets and a real bloom pass, in its own package, measured before anything is
  ported. Rejected: starting with GNM or OpenGNM — the smallest sample already
  works and OpenGNM's shader compiler is validated on 9.00, not 12.52, so it
  would add risk before any picture; rejected: moving the UI onto GL as well —
  the chrome, the text and the flip work today, and the 21.6–24.5 ms present
  floor stays whatever draws above it; rejected: rewriting a visualizer now —
  the cost of a GPU look is unmeasured, and an unmeasured rewrite is how a
  renderer change becomes a rewrite of all eighteen looks.
- **The round order is logging, then the proof of concept, then the plans
  (2026-11-23).** v118 prints the video and filename facts with no logic change,
  because that round cannot break rendering and it answers two open questions at
  once; then one GPU look measured at 1080p; then the handover plan and the
  60 fps budget written from those numbers. Rejected: the proof of concept
  first — it would leave the video and `??????` questions waiting on a renderer
  change for no gain; rejected: writing the 60 fps budget before Round 2 — a
  budget with an unmeasured cost per pass is a wish list, and the principles
  section forbids it.
- **The proof of concept carries no player version number (2026-11-23).** It
  has its own title id and its own name; v118 stays the player's next number.
  Rejected: calling it v119 — it would read as a player build in the package
  list, and it cannot replace the player anyway.
- **Every graphics decision is a rule with its evidence (2026-11-23).** §9
  *Graphics principles* records the loop and the status of each rule, and no
  later decision may repeat a rejected approach without a new reason. Rejected:
  deciding by taste or by what the host preview looks like — host numbers rank
  approaches, the console's numbers decide them.
- **The gate is a one-way crossing, and the test measures the carrier
  (2026-11-27).** Every check in this repository — the package gate, the render
  match, the log line, the string on screen — proves something about the artefact
  that stayed here, not about the thing that was supposed to cross into a
  console, a release or a later round. `SQ SHUFFLE` is the case that settles it:
  a label that passed every render for a dozen versions over a key that has never
  existed. Consequences, now written as `crossing-gate` and G16: a maker's own
  run is evidence about one machine; N identical runs are one observation; a
  label with no code path behind it is a tag and must be built or removed; and
  every verdict is verified, failed, or **decided** — acted on, unverified, still
  worth shipping, with a settle condition, a named settler who has something at
  risk, and a reversible cost. Rejected: naming the top of the ladder "grand
  wisdom" and asking the same question where nobody can answer it — six
  role-framed passes of one model rejected it for the same reason, that the
  criterion requires a witness and that altitude is defined by having none.
  *(Corrected 2026-11-28: one model, six prompts, not six traditions; one
  observation in six voices. `docs/AGENT-PRACTICE.md`, "What a spawned agent
  is".)* Rejected: the
  disinterested witness, because a party with nothing at risk can only be
  persuaded, not consulted. Rejected: repetition as evidence, because a second
  run of the same thing is the same observation with a longer story.

- **A skill is a rebuild schedule, and a certificate expires (2026-11-27).** The
  owner added, mid-round, that a skill has to be rebuilt over and over across a
  lifetime to be mastered. Adopted as the fifth law of the trade and as a change
  to what a verdict means. The evidence is stated at its real strength: skill
  decay from *d* ≈ −0.01 immediately after training to −1.4 after more than a
  year unused, with cognitive tasks losing more than physical ones (Arthur et
  al. 1998); optimally spaced review beating massed review by 64% on recall
  (Cepeda et al. 2008); deliberate practice explaining ~26% of variance in games
  and under 1% in professions (Macnamara et al. 2014, corrected 2018); and
  ISO/IEC 17024 recertifying person certifications on a schedule. Consequences:
  every hardware row and every passed exam carries a date; `HARDWARE-TESTS.md`
  gained **stale** as a distinct state, not a failure; the exam's proofs expire
  when the firmware or toolchain moves; re-derive at a quarter of the period the
  claim must last; and the museum gains one entry per round that ships a defect.
  **Rejected:** treating the four proofs as a certificate held once — the
  research on spacing and decay makes a single sitting a snapshot, and the
  project's own history is the proof that documents outlive their truth.
  **Rejected:** a thirty-ninth playbook for teaching — a playbook is a procedure
  for a job, and the teaching artefact is the shape the procedures belong to, so
  it lives in `docs/TRADE.md` and the Method segment stays at eight.
  **Rejected:** normalising the older fourteen hand-off sections into the newer
  From/To/Stop wording — their Before/During/After and Needs/Blocks carry more,
  and the check was written to test the property instead; the first version of
  the check demanded my vocabulary of their prose, which is the check measuring
  its author. **Rejected:** claiming this build is reproducible — bit-identical
  packaging was measured impossible at v136, so `docs/REBUILD.md` promises
  provenance (`BUILD_ID` read out of `eboot.bin`) and says plainly that nobody
  can reproduce a specific package byte for byte.

- **FEX as a design theory for the renderer (owner-proposed 2026-11-30,
  under review, untested).** The owner brought FEX-Emu — a usermode x86/x86-64
  binary recompiler for ARM64 Linux — and said it "might help us as a Hybrid
  Theory". The product does not transfer: this console is x86-64 already, and a
  JIT on it would need a compiler and executable-writable memory the retail
  system does not give us. What transfers is the architecture, in three rules:
  **(1) translate once, cache the result, link the pieces** — the pattern that
  took TESSERACT from 240 to 38 ms (edges rasterized once into a layer, blurred
  once, sampled twice per pixel), and that `lut_build()`, the baked background
  and the hashed still-frame cache already follow; **(2) never translate what
  can run natively, and cross at the narrowest interface** — FEX forwards GL and
  Vulkan to the host's own drivers through a single thunk opcode rather than
  emulating the GPU, which is the same boundary a GPU pass over our canvas
  would cross (one textured quad, not a second renderer); **(3) trade fidelity
  per target, not globally** — FEX's `TSOEnabled` knob buys 7% by dropping x86
  memory-model emulation for guests that do not need it, the same shape as a
  per-look quality key. **Rejected:** porting or vendoring FEX itself — wrong
  ISA, wrong direction, and the package would need a code generator on the
  console. **Rejected:** calling the theory a solution — our measured floor is
  `flush`/present at 21.6-24.5 ms, so a hybrid that only speeds `paint` cannot
  by itself break 30 fps. Evidence and numbers:
  `docs/FEX-HYBRID-2026-11-30.md`.

## 2026-11-30 — the bar is the console's ceiling, not the 50 ms proxy

**Decision.** A look's bar is a 1080p frame that holds 30 fps: **33.3 ms in
total**, of which the present path already spends 21.6–24.5 ms, leaving **8.8 ms
for everything this project draws**. Stated, gated and held in
`docs/AAA-BAR-2026-11-30.md`; recorded as R35–R38 in `docs/KNOWLEDGE-BASE.md`.

**Why it changed.** G8's 50 ms line is three vsyncs — about 20 fps. It was
chosen when nothing could be measured against a real target, and it let a look
pass at a frame rate no AAA title on this hardware ships at: *Killzone* targeted
1080p at a solid 30 fps, *Horizon* 30 fps, *The Last of Us Part II* 30 fps on
base PS4. A bar that a look passes while the console would stutter is not a bar.

**What made it possible.** The present path's cost is measured (R5/A7), so the
subtraction is arithmetic rather than ambition: 33.3 − 24.5 = 8.8.

**Rejected.**

- *Keeping 50 ms as the target and calling 30 fps a stretch goal.* Rejected: a
  goal with no gate is a wish, and this project has the receipt — eighteen looks
  passed the line while none of them can hold a 30 fps frame.
- *A per-look ratchet on the host bench.* Tried first, then withdrawn on
  evidence: four sweeps of unchanged code moved single looks by up to +38%, so
  it was measuring the neighbours. The gate holds the **total** (±20%) and fails
  a single look only at +60% — a breakage.
- *Trimming the manifest to fit the new text.* Rejected: the manifest says its
  own overflow moves to an extended document with a pointer. The detail went to
  this file and to `docs/PLAN-DETAIL.md` Round 11, and §2 kept the pointer.
- *Calling a host sweep proof of an improvement.* Rejected: the merged post pass
  was proved by interleaved A/B (−8.8%, 14/18 frames byte-identical); the gate is
  a guard rail, and R37 says so in its own words.

**Also decided the same day, by measurement.** Half-float bloom planes are
**rejected** (+3.5% against a flag-matched build, pixels within 1/255) — the
format lever is a texture-unit lever and this path has CPU arrays. The isolation
run that rejected it found **`-mavx`**: −8.1% with 18/18 frames byte-identical,
and the console `Makefile` passes no ISA flag at all. It is a **candidate, not a
change**, until the toolchain and the console accept it. Evidence:
`docs/AB-HALF-2026-11-30.md`, `docs/LEDGER.md`.

