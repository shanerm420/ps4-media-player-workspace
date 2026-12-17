# Appendix — problems and fixes (moved from `MANIFEST.md` §6)

Moved verbatim on 2026-11-25. Nothing was deleted, reworded or weakened;
the manifest keeps the heading and a pointer so a reader still finds this.
Each entry is an incident, what it taught, and what changed because of it.

## Problems and fixes


Check here before trying a fix; do not retry a failed one without a new reason.

| Problem | Cause | What worked / what did not |
|---|---|---|
| **Follow-up to the GPU lab's dead capture: the step is the 2 MB `malloc`, and no GL call was ever reached** | **claim level: hypothesis** - narrowed by reading the source in execution order, not proved by a run. Reading `main.cpp` in execution order against run 2's log shows nothing but `malloc(960*540*4)` and five libm calls between the last line written (`capture: fbo=...`) and the next line that should have been written (`capture: look 0 PULSE draw`). No draw, no submit, no readback had happened yet, so neither the shader nor `glReadPixels` can be the cause of *this* death | **What changed.** The capture buffer is a 2 MB `static` in BSS, so the allocator is out of the path, and two log lines now bound the remaining candidates: `capture: buffer ready` (printed only if the static exists and control reached the maths) and `capture: bands ... ready` (printed only if `sinf`/`expf`/`fmodf` returned). Each look also logs `max=` over its readback, which separates a working readback of a black frame from a failed one. **Checked upstream rather than assumed:** the driver copy is at `be0f97a`, 0 commits behind `main`, and the readback support landed in `4d48d2d` - there is no newer fix to take. **Not claimed:** that the allocator was the whole fault. |
| **Two console runs of the GPU look lab (`PS4GL-Vis.pkg`) died before a single look reached the screen - cause still open, candidates narrowed** | **not established.** Run 1 (`d8ce4a5ebe37bda897becc56a4b2a0c1`) logged 166 B ending `vis: pad handle -2137325439` with `ps4gl: display buffers registered: 0`; run 2 (`0d660813c320ba2818fd190284764a19`) logged 216 B ending `capture: fbo=5 tex=4 status=0x8cd5` (`GL_FRAMEBUFFER_COMPLETE`). Both builds called `CaptureAll()` before the first present | **Eliminated rather than guessed.** (1) The log is not truncated: `ps4glLog` opens, writes and closes per line. (2) Target 0 is a null read before one present - the driver fills the screen colour buffer on present - so run 1's read was invalid whatever else was wrong. (3) The offscreen path itself is fine: the RGBA8 960x540 FBO reports complete, and it is the path `samples/selftest` exercises. **What remains, ranked:** the first draw of a 175 KB shader through the lab's pipeline (an unsupported path in `vis.frag` would make the compiler emit instructions the GCN block cannot run, which hangs rather than errors), and `SubmitAndWait`'s 2 s timeout firing after the draw. **Repair this round, before the cause is proved:** the capture no longer runs before the show - it starts after 120 presented frames, so a console run shows all 22 looks even if the capture still dies, and the log's last line names the step. **Not claimed:** that the capture works, or that the looks render on the console. |
| **Why BREW00201 v2 and v3 crashed at launch (`CE-34878-0`) with an empty log - cause found 2026-11-27** | **the package had no `/app0/sce_module`**: no `sce_module/` directory in the tree, so the gp4 shipped none, and the loader kills an app process that cannot find `libc.prx` and `libSceFios2.prx` there. The process never reaches `main()`, so the log - written by code in `main()` - is empty, which is exactly what came back | **Found by looking, not by another build.** (1) Locally: `sce_module/libc.prx` + `libSceFios2.prx` exist in the media player's tree and in `_scratch/gpu-test/bloom102`, and both packages have launched on this console; `gputest/` had no `sce_module` at all and its `pkg.gp4` prerequisites named only `eboot.bin`, `sce_sys/param.sfo`, `icon0.png` and `right.sprx`. (2) Externally, first-hand and dated: **orbis-win `docs/FINDINGS.md`, 2026-10-06** - *"hello crashed before main(): empty sce_module/ ... exception: 0xa0020102 (PRX_SCE_MODULE_LOAD_ERROR) ... Lack of a .prx file in /app0/sce_module is detected!!! ... Not a crash in our code - the process never reached main"*, and *"any installed OpenOrbis homebrew carries both"*. **The system fault this exposes:** `check-pkg.py` passed 16/16 on three packages that could never start, because it checked structure and identity and never checked the loader's prerequisites. It now fails by name on both missing prx and on a gp4 that does not ship `sce_module/*` - verified: the player passes 19/19, the sweep package fails exactly those two. **Claim level: cause supported by two independent lines of evidence, one local and one first-hand; not yet proven by a run.** **RETRACTED 2026-11-27 by the owner's own file - see the row below.** |
| **The loader theory is contradicted: the app did reach `main()` (`/data/gpu-sweep.json`) - owner's evidence, 2026-11-27** | the sweep process ran at least as far as `log_open()`: the owner pulled a **54-byte** `gpu-sweep.json` containing exactly the header `{"tool": "gpu-sweep", "version": 1, "results": [` and nothing else. | Read out of our own code: that header is written at `gputest/sweep.c:146`, with `setvbuf(..., _IONBF, 0)` at 145, **after** the log's first line at 138 - so a file holding it proves `main()` ran, `mkdir("/data/Alpha PS4 test kit")` succeeded and a log line was written and flushed. A package the loader killed before `main()` cannot produce it. **Consequence:** the missing `sce_module/` is not established as the cause of the empty log. The empty log is explained by v2's buffered stdio (the comment at `sweep.c:121-125` records exactly this), not by a process that never started; v3 made logging unbuffered. **Which build wrote the file is not yet established** - the settling test is a file listing with times, not another build: `ls -l /data/gpu-sweep.json "/data/Alpha PS4 test kit/gpu-sweep.log"` over FTP. **What it changes:** v4's added `sce_module` prx stay (every package that runs here carries them, and they cost nothing), but they are no longer a fix for this symptom. The crash is now located **after** the files open: `identify()`, the 24 MB of canvas allocation, or `gpu_init()` -> `scePigletSetConfigurationVSH` + `eglGetDisplay`, which is the same call that answered `Out of memory!` for `gd` on this console. **Why this cost three trips:** the model came from another project's console and was never checked against the files our own process writes. That is a G16 crossing error, and the new rule in `AGENTS.md` R31 now forbids the third attempt in the same signature without new evidence. **Claim level: main() ran - proven by our own file and our own line ordering; where it died - hypothesis, `gpu_init()` first.** |
| **BREW00201 v2 installed, launched, and crashed: `CE-34878-0`; the log came back empty** | not established. The signing is no longer in question: the tile launched, which v1 never did. Three candidates, ranked by what the record already says: (1) the tool is the first thing in this project to put **SDL's presenter and Piglet in one process** - §10 open question **12b**, never answered - and it calls `SDL_Init(SDL_INIT_VIDEO)` and creates a renderer *before* `gpu_init()`, while every probe that works uses EGL alone; (2) it never calls **`scePigletSetConfigurationVSH`**, which the working sample calls before `eglGetDisplay` to size the command buffers and video memory; (3) the empty log is stdio buffering: the file is opened with `fopen`, no line is flushed, and a crash in the first frames loses every line - the same class as the 2026-11-23 empty log. | **Nothing fixed yet.** The failure is recorded first and the repair is a round of its own (§11 Round 10), specified rather than improvised: SDL out of the tool; boot through the sample's exact sequence (modules, `scePigletSetConfigurationVSH`, EGL window surface, context); the UI canvas drawn as a textured quad and swapped; the log unbuffered, with a first line written before any module loads. **Claim level: the crash is verified on hardware (the owner's photograph); the cause is a hypothesis, unverified; the empty log is explained by construction, not measured.** **Process note, 2026-11-27:** the first attempt at this repair started in the code before any of this was written down, against R26 and G13. The owner stopped it. The rule now says so in `AGENTS.md`. |
| **BREW00201 installed and the console said the data was corrupted** | the package was built with the media player's signing recipe, not the GPU one: `--paid 0x3800000000000011` (player) instead of `0x3800000000000035` (what the Piglet sample and every GPU probe here use), no `--authinfo` blob, and no `sce_sys/about/right.sprx` in the gp4 | **Cause found by diffing against a package that has run, not by re-running the console.** `_scratch/gpu-test/bloom102/Makefile` is a package the console launched (BREW00102); the sweep's Makefile differed in exactly those three things. Fixed in v2 (`7a0c7f20e351a1d725b4e420522c80bd`): browser PAID, the fixed authinfo string, `right.sprx` copied in, `ATTRIBUTE 18/0`, `FORMAT obs`, `SYSTEM_VER 1020`, and its own 512x512 icon instead of the player's, which had made the broken tile look like the player. **Not yet proven on the console** - the rule this becomes: a package carries the recipe of a package that has already launched, and `check-pkg` cannot see this class of fault, so the recipe is copied, never re-derived. |
| **The logged GPU test's log came back empty** | unknown, and v1 could not report on itself: its `freopen` return was discarded | **Answered 2026-11-23, in the useful half.** Verified: v1's `eboot.bin` carries `/data/piglet-gpu-test.log`, so the redirect was compiled in; the owner says both packages ran the same way. Causes, most to least likely: (1) the redirect failed silently — not the path, which v3 proved writable, but `freopen`/stdio in this libc — and every line went to a stdout nobody can read, which fits "it ran the same as the shipped build"; (2) the pull happened before any flush, or in a transfer mode that produced a 0-byte local file; (3) a crash or hang before the first print; (4) output on a path the redirect does not cover. Ruled out: a wrong package — the archived pkg's eboot contains the path string. v3 answered both open halves: three of its six paths opened, `/data` root included (`path OK /data/piglet-gpu-test-v3.log (fd 5)`), so the filesystem was never the problem; what failed in v1 is the `freopen` on stdout. Nothing else in the run was lost — v3 wrote 3,300 frames' worth of log. **Three other logs the owner found — `Loader_Logs.txt`, `memory.log`, `UnityOrbisBridge.log` — were read and ruled out** (§9): none of them mentions BREW00093, Piglet, EGL or GL. |
| **Two files named `piglet-gpu-test-v3.log` came back, one 1,137 bytes shorter** | the logger opens three sinks and redirects fd 1 at the first, so only that one also receives the sample's own `printf` output | **Explained, not a fault.** Both files are the same run to the millisecond (first line 0.026, last line 28.104, the same 56 heartbeats), so they cannot be two runs and neither is truncated. The 8,343-byte file carries `Loading modules...`, `GL_RENDERER: Piglet` and the uniform dump, so it is `/data/piglet-gpu-test-v3.log`; the 7,206-byte copy is one of the two secondary sinks (`/data/pkg/` or `/data/ultimate-ps4-media-player/`), which are byte-identical to each other — which one it is depends on the folder it was pulled from, and both hold every logger line. Next time: one sink, plus the sample's own output through the same fd. |
| `boot: libGLESv2 rc=0x80020002`, then `SDL_GL_LoadLibrary No dynamic GL support in current SDL video driver (PS4)` | there is **no `libGLESv2.sprx`** on this console's system paths — `0x80020002` is the same code the v3 log gets for an unmounted USB stick | **Not a defect and not a path problem.** Piglet is the GL implementation here and is loaded by name (`libScePigletv2VSH.sprx`, `module_start() = 0`), not through SDL's `libGLESv2` lookup. GL work links Piglet directly, as the sample does; SDL keeps the window, the chrome and the flip. |
| **Bloom POC exits at the first `glViewport` with code 502** | the sample's `Render()` reads `glGetError` after its own viewport call; 502 is decimal 1282 = `GL_INVALID_OPERATION` | **Diagnosed 2026-11-24, fixed in BREW00096.** `CHK pre-render` is clean every frame and `CHK post-render glerr=0x0502` fires every frame: the error belongs to the sample's own draw, not to our passes. BREW00096 runs the loop instead of exiting, because the pre-render check drains the pending error first. Still to fix: the sample's draw itself, which a port cannot inherit. |
| **Bloom 3 drove the blur with a vec4 where the shader wants a vec2** | `u_blurRadius` is `GL_FLOAT_VEC2` (0x8B50); `glUniform4f` was rejected | **Fixed twice over.** A2 corrected the type; A5 found the real cause and BREW00102 confirms it: all 23 `SET` lines read `accepted` once the program is bound. The `glGenQueries`-without-`EXT` lead was taken up in BREW00103, which asks for the entry points and says so in the log if they are absent. |
| **The v118 `video: SRC` line prints `codec=` empty** | the `stsd` scan in `src_probe()` matched something that is not a sample entry, so the fourcc came out as NUL bytes | **Open, cosmetic.** `brand=isom` and `bytes=508151141` are correct, so the file and the probe agree; only the fourcc is blank. Real answer for this file is AVC/HEVC in an `isom` container, but that is inference — the next build should read the box tree properly or drop the field. |
| **The catalogue package's log header names the wrong title** | `gputest_log.cpp` carried the v3 string | **Fixed from BREW00101 on** (banner v7, then v8/v9); only the old catalogue still shows it. Historical, cosmetic. |
| **Round 2's bloom chain cannot be written as GLSL** | no shader compiler here; Piglet takes precompiled blobs from `libScePrecompiledShaders.sprx` | **Gate passed 2026-11-24.** The blobs exist and run: the probe fetches `texmap`, `bright`, `blur1`, `blur2` (`PROG … link=1`, six uniforms each on the blurs) and draws a real chain at 480x270 between 1080p targets. BREW00094's catalogue dumps the table. No GNM detour is needed for bloom. |
| 467 ms freeze on Square (three sessions) | `bg_build()` rebuilding the room for a new skin inside the key-press frame | **Fixed in v115, confirmed on hardware 2026-11-23**: 42 presses, no frame over 50.1 ms, worst paint 18.5 ms, paint 9.2–11.8 ms. Did not work: blaming the library list — the list build is ~2 ms and the log shows the time inside `paint`. |
| Filenames in non-Latin scripts show as `?????? ???????? ?` in the list | the bitmap UI font has no glyphs for them, or the name arrives in a non-UTF-8 encoding | **Open**, seen in the 2026-11-23 screenshot (one row of the videos tab). Two candidates to separate first: the name reaching the model already mangled, or the font lacking the glyphs. |
| A long now-playing line runs under the PS4 emblem in the header | `header()` drew title and status from `SAFE_X` with no width limit while the emblem owns the right of the same band | **Fixed in v117**: `text_fit()` fits both lines to 1116 px (the emblem's edge less margins) and ends long text in `...`. Host: builds, tests pass, short titles render unchanged. **Long-filename case needs the console.** |
| **Video: 16 fps, and `pull_fail=15397`** | not the decoder and not a real failure count — see §9 "Video decode, verified" | **Investigated, no fix.** The bound is the present path (`flush` 35–39 ms + `present` 6–19 + `conv` 5.9); `pull_fail` counts empty polls by construction. Next step is logging, not code: codec, nominal fps, duration, bitrate, and `pull_rounds`. |
| **No look fits a 60 Hz frame at native resolution, even on the host** | the CPU rasterizer's cost per pixel; nothing is GPU-backed | **Open, and it is the audit's first gap** (§6 audit rows, `files/round7/`). Fastest look 27.8 ms at step 1, slowest 75.4 ms; console multiplies that by 2.2–4. |
| Water one flat cyan with vertical bands | body lit by the per-column crest value, which pins at 1 across the tank | **Fixed in v113**: light from a smoothed height, palette scaled to the swell. |
| Glass read as a thin strip on console | panes, glow and pane highlights gated behind `s_paint_step <= 2` | **Fixed in v114**: those elements draw at every step. |
| 45 ms `flush` on every screen | blitting a *scaled* full-screen texture each frame | **Fixed in Round 2**: bake at 960×540, upscale once, blit unscaled. |
| Step-2/3 water detail lost | stepped canvas upscales 3× | **No longer accepted** under the §1 graphics standard (2026-11-23): a third-of-frame canvas is exactly the "low resolution" the requirement rules out where a better method exists. The audit says whether the fix is a GPU path or a cheaper full-resolution one; until then it is an open gap, not a settlement. |
| **Video plays at 16 fps, `pull_fail=15397` against `pull_ok=2592`** | unknown — one summary line from the 2026-11-23 run is all there is so far | **Open, investigate first.** `libSceAvPlayer` pulled 2,592 frames and failed 15,397 in 127.7 s of a 2153-frame file; `conv_max` 26.6 ms. Nothing yet separates a slow decoder pull, a starving reader and an expected pull-fail counter. Needs its own log at `log level=2` before any change. |
| **Liquid settles at step 2 = 15 fps** (66.7 ms, paint 33.4) | the ladder's step-2 budget is `quality.budget_ms` 88 ms, so 66.7 is "fine" and it never tries step 3 | **Open, and it conflicts with §1.** The `budget_ms = 62` dial trades sharpness for 20 fps — a trade-off, not a fix. Either the look gets cheaper at step 2 or rendering moves to the GPU; the audit decides which and §5 records why. |
| Four long frames remain: first visualizer frame 116.8 ms, 383.8 and 250.2 ms around a video open and close, six boot frames 119–661 ms during the 12,376-file scan | one-time bakes, player teardown, startup scan | **Accepted for now** (2026-11-23) as none is on a key press and none repeats. **To be re-checked by the audit**, which may call any of them unacceptable under §1. |
| **No GPU path has been tried, so "the best the console can do" is unmeasured** | all eighteen looks go through `src/vis_art.c` and an SDL software surface | **Open, the biggest gap in the project.** Index of candidate paths in §9; test order decided in §5. Not a defect yet — a missing measurement. |
| Piglet/GLES2 may need system modules `libScePigletv2VSH.sprx` and `libSceShaccVSH.sprx` | four sources, four answers — see §9 "The module question" | **Unresolved, and now testable.** The sample loads `libScePigletv2VSH.sprx` and `libScePrecompiledShaders.sprx` from `/<sandbox>/common/lib/` via `sceKernelLoadStartModule` and prints `Piglet module_start() = <rc>`; `sce_module/` in its PKG contains only `libSceFios2.prx` and `libc.prx`. So the sample expects the **system** copies. The console run decides it. |
| **`glUniform2f` refused at the location `glGetUniformLocation` returned** | **not the location at all: no program was bound.** `glUniform*` acts on the current program (ES2 spec), so a set was refused (`Invalid program!`, BREW00101) or hit another program's slot (`different types`, 97/98) | **Fixed in BREW00102, measured:** `glUseProgram` first, then 23/23 `SET accepted` and a real bloom on screen. BREW00100's probe-and-skip stays as a diagnostic, not as the fix. [superseded A4], [superseded A5] |
| `make: clang++: No such file or directory` when building a toolchain sample | the conda clang here provides `clang` → `clang-18` with no `clang++` | **Fixed**: `make CCX=clang`. Same for the player? No — the player's Makefile never uses `clang++`. Also seen: the compiler cache is empty after a workspace restore, and `bash ~/bootstrap-toolchain.sh` restores it in about two minutes. |
| `PkgTool.Core` aborts: `Couldn't find a valid ICU package installed on the system` | an old .NET binary on a modern Linux without ICU | **Fixed**: `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`. The project's own Makefile already documents this; the toolchain samples assume it is in the environment. |
| `PkgTool.Core pkg_build` aborts: `No usable version of libssl was found` | the same .NET binary links against OpenSSL 1.1 | **Fixed**: `LD_LIBRARY_PATH=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu`. |
| Sample README says Title ID BREW00071, its Makefile says BREW00093 | README not updated when the Makefile was | **Not a blocker**: the built PKG carries BREW00093 and `IV0000-BREW00093_00-PIGLETGPUR000000`. Trust the Makefile, and the PKG, over the README. |
| Video at 16 fps: could be the same class of problem as pPlay's software decoding | pPlay's author states it uses a software decoder and that 4K lags; our summary shows 15,397 pull failures | **Not yet evidence, only a lead.** Our path is `libSceAvPlayer` (hardware-assisted by design), so a software-decoder explanation does not transfer directly. Recorded so the hypothesis is not invented twice. |
| `1 key missing: liquid.surface_lift` warning | user's `config.ini` predates v113 | Expected: the default applies. Not a bug. |
| Host preview run printed nothing and segfaulted | stdout was buffered; the crash lost it | Use `stdbuf -o0`, or an AddressSanitizer build. |
| Heap use-after-free in the sliced bake | the upscale helper's tail (texture upload and `free`) was left inside it during the split | **Fixed**; caught by ASan on `one 0` before packaging. Worth repeating: build with `-fsanitize=address` after splitting a function. |
| `preview` BMP "Couldn't open" | relative paths resolve against `preview/`, so `../../_scratch` is one level too high | Use `../_scratch/...` from `preview/`. |
| BREW00098 config C dies on a uniform type | `[PIG]E-glUniform2f:8390 - illegal to set uniform data with different types` during the blur setup, followed by `[PIG]E-glUniform1fv:8073 - Failed to retrieve uniform info!` — a uniform is being set with the wrong type or the wrong name (A2 fixed `u_blurRadius`; the bloom programs' own uniforms were never type-checked) | not fixed yet. The fix is instrumentation first: log every uniform of `bright`/`blur1`/`blur2` at link time exactly as the texmap program already does, then set from those types. Do not guess a second time |
| A GL error from an earlier call is read as a later one | the log ends `glViewport failed: 502`, but `glViewport` did not fail: GL errors are sticky and the uniform calls above had already raised `0x0502` | check `glGetError()` before each stage, not only after the call being tested; the first read after a pass must be reported as "error inherited from the previous stage" when it is |
| The whole run stops at the first failing config | the probe bails out of the loop, so D and E never ran and the run produced two numbers instead of five | a probe must isolate each config: clear the error, run, record `err`, continue. One bad config voids its own row and nothing else (G1's degrade rule applied to a test) |
| Nothing on screen said what happened | the app exits to a clean shutdown with no visible result; the only record is the log file | the probe draws its own result: one row per config, PASS/FAIL and milliseconds, phasers showing the current config. If it dies, the last drawn row says where |
| Differencing cannot see the work | A empty 8.19 ms and B scene 8.32 ms, both the present floor; any draw cheaper than ~8 ms vanishes into the flip | measured in §9 R20. Measure by repetition: N passes per frame, fit the line, use the slope |
| The handover tree relocated the repository's README | the published tree's `README.md` is a six-line pointer whose links are written for the repository root; the instructions told the publisher to move it to `docs/ROOT-POINTER.md`, where `docs/README.md` and `AGENTS.md` no longer resolve | found by the publishing assistant before it pushed, not by us. `tools/check-links.py` reported `2 problems` on the relocated copy. The publisher now leaves the existing README alone and never copies the pointer over it, and `tools/push-docs.sh` keeps the original content and prepends the block instead of overwriting. Lesson: a generated file is verified in the place it will live, not the place it was made |
| **The GPU probe duplicates what the player already has** | `_scratch/gpu-test/bloom*/gputest_log.cpp` is a bespoke logger and the results panel is a hand-rolled glyph-quad renderer, while the player already ships `src/applog.c` (rotation, uptime stamps, levels) and its own UI text drawing | **Open, and now a rule (R29).** The duplication was justified while the probe was a 30-line throwaway; it is not justified now. Next probe build either links the player's `applog.c` and text renderer, or states in one line why the probe's copy must stay. Nothing is rewritten before that line exists |
| The published index said `measured` with no evidence | the generator validated the evidence cell while writing a different field, so 14 measured rules shipped with an empty `evidence` value in `files/RULES.index`; the CI workflow asserts the opposite, so the published copy would have failed its own gate | found by the outside reviewer, which refused to push a red build. The index now writes the evidence cell, and the generator fails if a measured rule reaches the file without evidence, so the local check and the CI gate test the same thing |
| Handover prose stated counts that drift | the instructions said 60 files and 52 pages; the next build was 62 and 54, so a correct archive looked tampered with | prose no longer states counts. `CHECKSUMS.txt` is the statement of contents and the link checker's exit status is the statement of health |

| PkgTool aborts "Content ID must be 36 characters long" even when the id is 36 | **Fixed 2026-11-25.** `PkgTool.Core pkg_build` takes the content id from `pkg.gp4`, not from the command line, so a stale `.gp4` keeps the old id forever. Delete `pkg.gp4` (or `make clean`) after changing `TITLE_ID`/`CONTENT_ID`. Id shape is 6 + 1 + 12 + 1 + 16 = 36, middle 12 = TITLE_ID + "_00" (Makefile header). |


# Working rules and build recipe (moved out of AGENTS.md 2026-11-25 for its byte budget)

## Build recipe on this machine (verified 2026-11-25)

```sh
bash ~/bootstrap-toolchain.sh          # clang 18.1.8 -> ~/.cache/ps4-toolchain
. ~/.cache/ps4-toolchain/env.sh
export OO_PS4_TOOLCHAIN=$HOME/openorbis/PS4Toolchain        # Makefile uses := $(OO_PS4_TOOLCHAIN)
export LD_LIBRARY_PATH=$HOME/openorbis/ssl11/usr/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH
make                                   # -> ED1234-BREM00001_00-0000000000000000.pkg
```

Three traps cost a round each: a later `export TOOLCHAIN` is invisible to `:=`
(`-isysroot` expands empty and clang looks for `/include`); `PkgTool.Core` needs
libssl 1.1 from `$HOME/openorbis/ssl11` or aborts; and `clang` must come from the
bootstrap, not the system.

Owner's rule, 2026-11-25: **build to the ceiling first, then dial back for the
frame budget.** Do not start from the cheapest version of a look — write the
full-quality scene, measure it, and cut only what the budget forces. The bench
line records both the first number and the final one.

Owner's rule, 2026-11-25: **before any job, pull from the Manifest where the
tools and resources for it live** (toolchain, scripts, samples, shader blobs),
use them, and clean the temporary notes up only once the work is approved.

Owner's instruction, 2026-11-25: rebuild **all eighteen** in one round so they
can be tested together, rather than a few at a time.

## The console is the constant (owner correction, 2026-11-25)

A PS4 is a fixed machine: one GCN GPU (18 CUs), eight Jaguar cores, fixed clocks,
one firmware class per update, no per-unit variance in what a shader or a
render target can do. **There is no "my console" and "your console".** So a
figure measured on this console under this firmware is the figure for every
console of that model — it is the standard, not a sample, and a second run does
not produce new information about the hardware.

Consequences that change how this project is worked:

- **Stop treating console numbers as unobtainable.** Everything needed to size a
  look is already measured and recorded: the present path's fixed cost, the
  per-frame cost of a textured quad (BREW00102/103), what a bloom chain costs,
  which formats complete (R2, R17), which programs link (blob `link=1`). Design
  against those numbers; do not wait on a new run to choose a budget.
- **A console run is for new code, not for the hardware.** New Piglet/shader code
  still needs one install-and-look, because that is new behaviour. The platform
  under it does not need re-verifying.
- **Work to the ceiling first, then dial back** to the measured budget — the
  ceiling is what the hardware can do, and it is known.
- The "software canvas" is an interim fallback. The standard's answer is the ES2
  path, which is already proven on this console.

## One console trip per round (owner instruction, 2026-11-25)

More than fifty console runs have already been spent on things that could have
been settled here, before the manifest existed. From now on:

- **Every open question for a round goes into ONE package, and that package gets
  ONE install, ONE run and ONE log pull.** No package goes to the console until
  every question this round can answer is already inside it.
- Anything answerable on this machine is answered here first: compile it, run the
  host preview, bench it, read the manifest's measured figures. A console run is
  only for new code touching the hardware, never for facts already in §7/§9.
- The package prints everything needed into one log: per-frame `paint`/`flush`/
  `pres`, the GPU figures, whether SDL's flip survived, and a `VERDICT` line per
  question so the log can be read without a second round.
- The handover states: exact package name and MD5, the install path, the source
  to select in Package Installer, how long to run, the exact log path, and the
  exact lines to send back.

## Roles, and when the owner is addressed (owner instruction, 2026-11-25)

- **The owner is the designer and lead project manager.** Aesthetic judgement,
  look direction, interface feel and whether a result is good enough are theirs.
- **The agent owns every build function.** Toolchain, compile, package, title
  ids, MD5s, logs, registers, gates, benches, source layout and the notes are
  the agent's work and are never put to the owner as a question.
- **Before addressing the owner at all, check the manifest.** §1-§12, this file,
  `PIGLET-NOTES.md`, `ROUND-NOTES.md`, `REDESIGN-CHARTER-2026-11-25.md`,
  `APPENDIX-PROBLEMS.md`, `HISTORY.md` and `files/round7/` are consulted first.
  If the answer is in there, use it and say nothing.
- **A question to the owner is only ever about design**, and only when the
  documents genuinely do not settle it. Everything technical is decided here,
  recorded here, and moved on from.
- No progress reports that ask for permission to continue, and no "should I
  proceed" messages: the work continues until a result or a real design decision
  is ready for them.

## No questions, and none dressed up as a next step (owner instruction, 2026-11-25)

The older "every reply ends with a Logical next step" habit is now restricted, not
abolished:

- If the next step is **the agent's own build work**, it is not addressed to the
  owner. It is recorded here and in the task sheet as a line starting `NEXT:`,
  and the reply simply states what is being built. A proposal the agent intends to
  carry out itself is not a next step, it is a question with a bow on it, and
  presenting it to the owner breaks the rule above.
- If the next step is **the owner's**, it is either a delivered artifact with its
  install/read instructions (a package, an MD5, a retest that only they can do),
  or a design decision the documents cannot settle.
- Nothing else reaches the owner. No "shall I", no "say go", no options lists, no
  progress reports that end in an expectation of a reply.

## Naming rule (2026-11-25)

Two different names, and they are not interchangeable:

- **The file the owner installs** is `Ultimate-Media-Player-vNNN.pkg` - the
  player's name and version, exactly as every package in `files/` has been
  named. `make handover` produces it (VERSION/PKGVER in the Makefile).
- **The content id inside it** is fixed and shipped: `IV0000-BREM00001_00-
  ULTIMATEMEDIA000`, title id `BREM00001`. Its shape is service id, hyphen,
  9-character title id, `_00`, hyphen, 16-character label (`PKG_LABEL_SIZE
  0x10`, A-Z and 0-9). Do not invent a label: a mangled one is what turned a
  working install into `CE-34629-4`.
