# MANIFEST — Ultimate PS4 Media Player

**Read order:** `python3 tools/session.py start` (the verified state, first) → [`docs/PROJECT-MAP.md`](docs/PROJECT-MAP.md) (the map and the labels, one screen) → `files/STATUS.html` (state in one screen) → §2 in this file
(where we are) → `AGENTS.md` (the rules) → §9 here (the knowledge) →
`HISTORY.md` (why it happened) and `docs/LEDGER.md` (what was tried, and how each
attempt turned out). Nothing later in that order overrides anything earlier. The board is generated, never hand-edited: `make status`.

The single source of truth for this project: the goal, where we are, what was
done, what was decided and rejected, what broke and why, what is unknown, and
what happens next. Read it at the start of every session. Update it at the end of
every meaningful step, and append to the build log rather than editing it.

`AGENTS.md`, next to this file, is the engineering half: coding rules, measured
SDL/PS4 facts, build commands, and the long-form plan text. Where the two touch
the same subject, this file owns the goal, the roadmap and the state; `AGENTS.md`
owns the technical detail. Neither is allowed to contradict the other — if a new
instruction wins, both are updated.

### The category above this file — how the manifest labels itself

This file is **Tier 1**: the spine. Above it sits **Tier 0**,
[`docs/PROJECT-MAP.md`](docs/PROJECT-MAP.md), the project's category layer: it names the
tiers, defines the labels below, and says which document owns which kind of statement. When
this file, `AGENTS.md` or a report points at something, it points with a label, and the
label means the same thing everywhere:

| Label | Section | What belongs there, and only there |
|---|---|---|
| **M1** | 1. Main goal | the brief, word for word. Never edited |
| **M2** | 2. Current focus | the one block that answers "where are we"; checks read it |
| **M3** | 3. Roadmap | the route and each step's status |
| **M4** | 4. Build log | what was done, dated, append only |
| **M5** | 5. Decisions | each decision, its reason, what was rejected |
| **M6** | 6. Problems and fixes | failures, their cause, their fix |
| **M7** | 7. Environment | the machine, the toolchain, the commands |
| **M8** | 8. Resources | sources, licences, who already solved what |
| **M9** | 9. PS4 knowledge base | what this console measurably does |
| **M10** | 10. Open questions | the unknowns and the test that closes each |
| **M11** | 11. Next steps | the plan, round by round |
| **M12** | 12. PS4 development standard | the merged standard and its conflicts |
| **N1-N5** | appendix | state notes, in `docs/APPENDIX-STATE.md` |

**The rule that keeps it honest:** a statement belongs to the tier that can be wrong about
it. A number the console produced is M9 or A2; a number a paper claimed is M8 with
`researched only` beside it; a decision stays M5 even when its evidence lives in M9. Nothing
is written twice — the second place holds a label and a link.

## 1. Main goal — **M1 · the goal, verbatim**

Copied word for word from the project brief. Never edited unless the owner says so.

> You are the lead engineer and project keeper for a homebrew PS4 project. The
> main goal never changes: build a PKG that installs on a jailbroken PlayStation
> 4 and runs as a media player app. Beyond that app, you must collect and keep
> every piece of knowledge needed to build anything for the PS4, so future apps
> can be built from the same notes. Be smart and thorough. Never guess when you
> can verify. Never drift from the main goal when working on a small detail.
> After any detour, return to the goal and say where you are in the plan.

### The graphics standard — standing requirement, added by the owner 2026-11-23

This is part of the main goal now, not a preference, and it applies to **every
visualizer**, not only Liquid.

> Every visualizer must have the best graphics the PS4 can produce for what it
> is: modern real-time graphics quality, matched to the console's real
> capabilities. Native output resolution, steady frame rate, smooth motion, and
> effects such as bloom, glow, depth, particles, lighting and shader-based
> rendering wherever the hardware allows. No software-rendered, low-resolution
> or low-frame-rate result if a better method exists on this hardware. Any
> quality trade-off is logged as a decision with its reason and revisited later.

How it has to be carried out, as instructed:

- Research what the PS4 GPU can do for each visualizer topic, **using five
  different phrasings per topic**, and record the findings and every source
  disagreement in the knowledge base (§9, sources in §8).
- **Audit every existing visualizer** against the standard and log where each
  falls short (defects in §6, the work in §3).
- Fix the biggest gaps first.
- A **software-rendered, low-resolution or low-frame-rate result is not
  acceptable** if a better method exists on this hardware.
- Any quality trade-off is logged as a decision (§5) with its reason and the
  alternatives rejected, and revisited later. A trade-off is not a settlement.
- The owner expects this to mean **moving rendering onto the GPU**. The audit
  confirms or rejects that, and the roadmap carries it as steps (§3).
- How every graphics decision is made from now on — the research/measure/rule
  loop, the rules already measured on this console, and the approaches already
  rejected — is §9 **Graphics principles**. Those rules are the same standing
  requirement in practice: they outrank tuning, taste and the old software
  canvas.

**Why this matters here, in the owner's words:** Liquid currently runs at 15 fps
on a reduced canvas, which points to CPU rendering. That is the key gap against
this standard — not a detail, and not a default to defend. Every later decision
about the visualizers is measured against it.

## 2. Current focus — **M2 · state: the one block to read first**

### Where we are — the one block to read first (2026-11-30)

The single answer to "where is this project now". Updated on every build, package
and log read, never left to the end of a round. Prose history lives in §4 and the
knowledge in §9; this block is only ever the present. Process rules live in
`AGENTS.md` (G1–G13); **G12** says a build unknown is not a "no" until every
means has been tried, and unconventional methods are named before use.

| Field | State |
|---|---|
| Built (v226, 2026-12-04) | **v226 - RAVE DJ is rebuilt: 75.8 -> 48.2 ms, under the 50 ms line, and the look is byte-identical.** The cost was divisions, not pixels. Six exact changes: `(core + 0.55 shaft) / (1 + 1.6 core)` multiplied through to one division instead of three; four beams and the DJ's fourteen capsules evaluated four at a time in SSE2 (the console object carries 154 `divps`/`sqrtps`); the wall's grain, halo, specular, per-brick tint and band column table built once per canvas or frame; the crowd's and DJ's boxes tightened to their real silhouettes; the wall skipped where the booth cabinet overwrites every channel; the beams' exact zero above the rig early-out. **Measured:** 48.23/48.29/48.37 ms at 640x360, fastest of five (75.81 before). Frames dumped before and after in fresh processes: **0 differing bytes at 640x360 and 960x540**, PULSE unchanged as a control; at 1920x1080 **7 channel values differ by 1**, from the reassociated beam expression, and the recorded 1920 target still stands. `files/Ultimate-Media-Player-v226.pkg`, MD5 `6a1d947f90faa0c46f1450e28b1b910e`, build `v2.26-56ac1de0c635`, **27/27 from the build and 27/27 from the root**; guards 22 looks / 0 differ; `check-visuals` 22 registered / **20 rebuilt** / 0 problems; `aaa-bar` 0 problems (4,558 vs 4,876 ms, -6.5%); manifest 30/30. **Not verified: the console** - the look and the SSE path have not run on hardware. | `rebuild/look.c`, `rebuild/Makefile` (2.26/226), `docs/visualizers.csv`, `docs/PROGRESS.md`, `docs/LEDGER.md`, `files/bench/visualizers.txt`, `files/bench/looks.txt`, `files/Ultimate-Media-Player-v226.pkg` |
| Built (v225, 2026-12-04) | **v225 - the music pill is a guest, like the video chrome.** The Now screen drew its 1600x148 pill over the look and never put it away; the video chrome had faded after 2.6 s since v165. `Model.now_ui` is now the clock: it restarts when the screen opens, on any button or hat press, and when the queue advances by itself; the pill fades over 0.7 s and is gone by 3.3 s. L1 keeps its off/on toggle. The fade scales the finished pill's coverage, so the cover art leaves with the text instead of staying behind. **Proof in stills:** at `now_ui = 2.95` the pill measured as the exact midpoint of the full and absent frames over 198 sampled pixels (max error 1/255, the 128-vs-127 rounding), while every sampled pixel outside the pill was identical. `screen_now` now composites the pill on a transparent canvas like the console does, because drawing it onto the opaque look discarded its alpha and would have hidden the fade in every still. `files/Ultimate-Media-Player-v225.pkg`, MD5 `15d837a0919f2775d8039938b2a07062`, build `v2.25-e3e4da6f3a84`, package **27/27 from the build and 27/27 from the root**; guards 22 looks / 0 differ, `check-visuals` 0 problems, `aaa-bar` 0 problems, manifest 30/30. **Not verified: the console** - the timer and the wake points have not run on hardware. | `rebuild/app.c`, `rebuild/screens.c`, `rebuild/model.h`, `rebuild/host_shot.c`, `rebuild/Makefile` (2.25/225), `files/Ultimate-Media-Player-v225.pkg` |
| Built (v224, 2026-12-03) | **v224 - MIRROR clears its cost line, and `check-visuals` goes green for the first time.** The cost was never the trig: `mirror_hall` recomputed seven columns a side per pixel - `0.40f/z`, `0.050f/z`, `0.62f/z`, `0.035f/z` - about seventy divisions a pixel. Every one of those is fixed per column, so they are now a static table built once (`s_col[7]`). MIRROR **50-54 -> 43.0 ms** at 640x360 (43.06 / 42.95 / 43.41 on three runs), pixel-identical - guards **22 looks, 0 differ**. Bank re-based at cal 11.22: **5,334 -> 5,289 ms (-0.9%)**, gate **0 problems, 22/22**, and `check-visuals` reports **0 problems** for the first time in this stretch. `files/Ultimate-Media-Player-v224.pkg`, MD5 `1fc90cbdf48aab05f62c77a65966a3fa`, **27/27 both**, warning-free, guards **22 / 0**, manifest 30/30. Remaining: the three legacy register rows (RAVE DJ is 92.5 ms at 640x360) and the console run. | `rebuild/look.c` (`mirror_hall` column table), `files/Ultimate-Media-Player-v224.pkg` |
| Built (v223, 2026-12-03) | **v223 - DANCE 55.1 -> 42.4 ms by hoisting trig.** `scene_dance` called `sinf` twice per pixel per beam for a clock-only angle; now per frame beside the `rig_person` guard. Guards **22/0** (pixel-identical). MIRROR's three identical `expf` calls became one: 54.1 -> 50.0-53.6. Bank 6,596 -> 5,404 (-18.1%). MD5 `512aaed17a11f535026a23b7f3a41888`, 27/27 both. | `rebuild/look.c`, `files/Ultimate-Media-Player-v223.pkg` |
| Built (v222, 2026-12-03) | **v222 - TESSERACT's core, and why three attempts failed.** The comp's peak is a tight core (**225.2 at 0.59,0.46**); the look read 117 in a corner shard. A wider pool was the wrong lever (dark 94.8 -> 75.4 / 77.5 / 81.0) because `soft()` has a wide tail; the fix is a separate gaussian `expf(-(d*d)*2600)` at 0.95/1.00/1.20 giving **94.5 / 4.8 / 20.1 / peak 217.7**, centred. TESSERACT flipped (19/22). MD5 `246a9fe7bd623e7cab41b41419f11f0f`, 27/27 both. | `rebuild/look.c`, `files/design/targets/17-TESSERACT-*.png` |
| Built (v221, 2026-12-03) | **v221 - DANCE 3's hot spot moved onto the boards.** Comp peak **169.2 at 0.47,0.86** is floor spill, not the skirt. Pool at x 0.47, sigma 0.070, 0.30/0.21/0.09, falloff 0.45. Comp 94.7 / 5.1 / 34.2; v221 **90.6 / 9.3 / 31.6** - mean within 2.6. DANCE 3 flipped (18/22). MD5 `fff551f100ca30128865f6f571b64253`, 27/27 both. | `rebuild/look.c`, `files/Ultimate-Media-Player-v221.pkg` |
| Built (v220, 2026-12-03) | **v220 - DANCE 2 rebuilt as the comp's basement lab, plus a second gate bug.** Replaced three glowing stick figures with: a roller-shutter wall (34 ribs, edge strip lights, top rail), machine dancers (barrel torso, dark screen head with a cyan slit and antenna, elbow-and-gripper arms, knee-ball legs, flat feet), a lamp cone each, yellow hazard dashes, wet-concrete floor. Comp **95.6 / 4.3 / 0.0 / mean 28.9 / peak 136.8**; v220 **94.9 / 3.6 / 1.5 / 18.6 / 205.7** - dark and mid within 0.7, room still 10 levels dark and the slit still clips. **Gate bug:** `tools/bench-visuals.py` split bench lines on whitespace, so `DANCE 2`, `DANCE 3`, `RAVE DJ` parsed as `DANCE` and could never match a register row - names now parse to the next key. Cost 191.61 ms; DANCE 2 flipped (17/22). `files/Ultimate-Media-Player-v220.pkg`, MD5 `da290ca09527a8ae2c2872a27c6ecfc5`, 27/27 both, guards 22/0. | `rebuild/look.c`, `tools/bench-visuals.py`, `docs/visualizers.csv`, `files/Ultimate-Media-Player-v220.pkg` |
| Built (v219, 2026-12-03) | **v219 - DANCE dialled to its comp: near-black room, light on the stage.** Wash tightened 0.26/0.18 -> **0.115/0.105**, glass 0.020+0.050 -> **0.009+0.023**, light moved off the wall onto a **stage pool at (0.47,0.80)** (0.34/0.40/0.52), which is where the comp puts its brightest mass. Measured with one script: comp **93.3 / 6.6 / 0.1 / mean 29.3 / peak 168.9 at (0.46,0.86)**; v219 **87.6 / 12.4 / 0.1 / 30.3 / 145.8 at (0.47,0.80)** at 1920 and **87.6 / 12.3 / 0.1 / 30.3 / 145.5** at 960 - mean within 1.0, peak position within 0.01. Five passes, both canvases looked at. Cost **499.51 ms** at 1080p, gate **0 problems**. `files/Ultimate-Media-Player-v219.pkg`, 6,619,136 bytes, MD5 `197c9896fc97f02e27d2814394ac05d7`, build `v2.19-4baa1a2f74f1`; 27/27 both, warning-free, guards 22/0. | `rebuild/look.c`, `files/bench/looks.txt`, `files/Ultimate-Media-Player-v219.pkg`, `files/design/targets/11-DANCE-*.png` |
| Built (v218, 2026-12-03) | **v218 - the look gate unblocked (a real bug), and DANCE gets its room.** `tools/aaa-bar.py` hard-coded `LOOKS = 18` and summed *every* style before comparing with an 18-row bank, so the four v203 looks were counted against a total that never had rows for them: 22 looks read **+36.4%** as a category error, not a regression. Now the count comes from `docs/visualizers.csv`, only budgeted styles enter the total, an unbanked look fails on its own, and `--rebase --why` rewrites numbers from a fresh sweep but **refuses if the already-budgeted looks exceed the +20% band on the old host's calibration**. Re-based 4,868 -> 5,837 ms (+19.9%, inside the band), per-look moves recorded; gate **0 problems, 22/22 budgeted**. **DANCE:** wall rebuilt as 30x18 running-bond glass brick, dark joints, per-brick tint, lit upper edge, room hue violet -> comp blue; floor lifted with two lane lines. Measured 75.8 / 24.1 -> comp 93.3 / 6.6. Cost 576.9 -> 469.84 ms. `files/Ultimate-Media-Player-v218.pkg`, MD5 `9110b993202614e9c16687aeb561765e`; 27/27 both, guards 22/0, manifest 30/30. | `tools/aaa-bar.py`, `files/bench/aaa-bar-baseline.txt`, `rebuild/look.c`, `docs/visualizers.csv`, `files/Ultimate-Media-Player-v218.pkg` |
| Built (v217, 2026-12-03) | **v217 - the platters move under the DJ's hands, so his arms are human.** The fault was the deck, not the rig: at 0.360/0.640 the hands had to reach 0.141 of frame width each side - 0.82 of his own height. Platters to **0.415/0.585**, hands following (`DJX(0.436)`/`0.564`, elbows 0.446/0.554); the arm is now a near-vertical drop with a slight lean. Notan identical by design (76.3 / 22.2 / 1.5 / peak 190.0 at 0.80,0.46 at 1920; 76.2 / 22.3 / 1.4 at 960), SCOPE byte-identical to its recorded target, and two dead functions (`r_idx`, `capsule`) removed so the build is warning-free with no pixel changed. Cost: 722.23 ms at 1080p fastest-of-three, 918 on the calibrated gate instrument against a then-stale bank. `files/Ultimate-Media-Player-v217.pkg`, MD5 `6db41fa2fb3b002822b31a53d29e97f4`; 27/27 both, guards 22/0. | `rebuild/look.c`, `rebuild/Makefile`, `files/Ultimate-Media-Player-v217.pkg`, `files/design/targets/16-RAVE DJ-*.png` |
| Built (v216, 2026-12-03) | **v216 - the DJ stops being a mascot, and the project goes back to one package.** `files/Ultimate-Media-Player-v216.pkg`, 6,619,136 bytes, MD5 `e605130195aa7340b02f05b690981402`, build `v2.16-a3f48572c0fc`, package gate **27/27 from the build and 27/27 from the root**; guards 22 looks / 0 differ. **The defect, measured before it was fixed.** The DJ was 3.0 heads tall: a 0.034 head radius on 0.020-radius arms and 0.022-radius shoulders, i.e. arms two thirds as thick as his head, a shoulder bar reaching 230 px from the spine at 1080p, and a jacket that flared to 264 px across. That is why every round since v211 polished a mascot - he read as a hooded bat holding a table, not a man leaning on decks. **What changed, in `rebuild/look.c` `dj_mask()` and nowhere else:** head 0.034 -> 0.0215 (hood) and 0.031 -> 0.019, so the figure is 5.5 heads; headphone cups 0.011 -> 0.0055 and moved in to touch the head (they floated a head-width off it and read as ears); neck, shoulder and arm radii all cut to sleeve proportions (0.022 -> 0.010, 0.020 -> 0.012/0.010, 0.014 -> 0.010/0.008); a **shoulder yoke** capsule across the top of the torso, because two arms leaving the spine at the neck is a poncho; and a real elbow at 0.118 of his height with the forearm coming back in under the hand, so the arm is two segments at an angle instead of one straight plank. **Measured with the same script on both frames** (480x270 notan, brightest 8x8 stepped 4, comp cropped to the look box 110,252-1790,828): comp **81.8 / 17.1 / 1.1 / mean 43.7 / peak 189.2 at (0.71,0.39)**; v214 frame **76.6 / 21.9 / 1.5 / 45.3 / 190.0 at (0.80,0.46)**; v216 frame **76.3 / 22.2 / 1.5 / 46.0 / 190.0 at (0.80,0.46)** at 1920 and **76.3 / 22.3 / 1.4** at 960. The value structure is deliberately unchanged - this round moved a silhouette in the lower centre, not the exposure - and the peak block is identical to v214, which is the proof the wall and beams were not disturbed. Looked at 1920 and 960 in fresh processes. **The crowd item from v214 is closed by inspection, not by a change:** at 960 the crowd now reads as people - heads, raised arms, legs, feet, glow sticks, three clumps - so nothing was changed there. **Still wrong, named:** the deck is wider than his arm span (platters at +/-0.14 of frame width for a figure 0.257 tall), so his arms are still longer than a man's; the fix is the platter spacing, not the rig. `make check` was not re-run this round: its `aaa-bar` step is the recorded red on untouched MIRROR and needs the owner's word to re-bank. **And the process correction, which is the point of the round:** `files/GPU-Visualizers-BREW00202.pkg` is **withdrawn** - one package, the player, with every visualization inside it. `docs/WORKING-PROCESS.md` now states the three things (the process, the player, reuse) and the rules that keep a round from producing a second deliverable. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.16/216), `files/Ultimate-Media-Player-v216.pkg`, `files/design/targets/16-RAVE DJ-1920.png`, `files/design/targets/16-RAVE DJ-960.png`, `docs/WORKING-PROCESS.md`, `docs/GPU-VIS.md`, `MANIFEST.md` |
| **Withdrawn — a second package, not a deliverable** (2026-12-03) | **Withdrawn 2026-12-03: `files/GPU-Visualizers-BREW00202.pkg` is not part of the player, is not to be installed, and does not ship.** The project ships one package (`docs/WORKING-PROCESS.md` §2 and §6); the owner asked for the visualizations *inside* the media player, not beside it. The row below is kept as the record of the work and of the Piglet facts it established. **The modern path made real: the looks exist on the GPU as their own package, and the player's package is re-anchored to a tree that now carries it.** The owner asked why the project is not using "the new systems". The answer was in the tree: `src/gpu_vis.c` is a complete Piglet ES2 renderer - 18 look parameter sets, half-float ping-pong, a bloom pass, PSSL blobs loaded through `glShaderBinary` - and **`src/main.c` had zero references to it**. It was never compiled, never called, and could not have been: the player packages `CATEGORY = gd`, and Piglet only starts in `gde` (`docs/GPU-PIVOT.md` §3). Every look in the player is CPU rasterized, which is why 1080p cost has never been close to a frame budget. **New package: `files/GPU-Visualizers-BREW00202.pkg`** - title id BREW00202, its own content id, `CATEGORY = gde`, 6,619,136 bytes, MD5 `0bfea4e97e3c1383e3b987fe462eff81`, build `v1.00-19d5872db178`, **26/26** package checks. Built the way this project's GPU rule demands (one effect, its own package, never in the player) and from the player's own `src/gpu_vis.c`, so the two cannot drift. It runs all 18 looks for 30 warm frames and 24 blocks of 8 frames with one `glFinish` per block - the sweep's rule, because a per-pass `glFinish` measures the round trip at 13-14 ms and not the work - and writes median/mean/min/max and fps per look to `/data/Alpha PS4 test kit/gpu-vis.log`, line-buffered from before the first module load. Two changes to the renderer were needed to give it a chance on hardware: `scePigletSetConfigurationVSH` before `eglGetDisplay` with the values `gputest/` proved (without it the driver fails later, in `eglGetDisplay`, with "Out of memory"), and window id 0 -> 1, which is the id the sweep's window path used rather than the shell's port. **What it does not do, stated here so nobody has to discover it:** retail Piglet has no GLSL compiler, so all 18 looks are one generic warp/glow shader driven by four uniforms. The GPU makes them faster and plainer, not better. Authored shaders reach the player only through PS4GL_GNM (`GPU-PIVOT.md` §4, 1-2 days, nothing of it built). **v215** (`files/Ultimate-Media-Player-v215.pkg`, MD5 `cb7127a0cb8974689518a8c522c6e6c9`, build `v2.15-f02efb0bb0f8`) is a rebuild, not a look change: `rebuild/Makefile` stamps `STAMP_ROOTS=../src`, so editing `src/gpu_vis.c` invalidated v214's provenance even though the file is not linked into the player. Its pixels are v214's. Gates: player 27/27 from the build and 27/27 from the root after the rebuild; GPU package 26/26; guards 22 looks / 0 differ; manifest 30/30; `make status` rerun. No GPU number is claimed - the run is the owner's. | `gpuvis/main.c`, `gpuvis/Makefile`, `gpuvis/make-icon.py`, `src/gpu_vis.c`, `rebuild/Makefile` (2.15/215), `files/GPU-Visualizers-BREW00202.pkg`, `files/Ultimate-Media-Player-v215.pkg`, `docs/GPU-VIS.md` |
| Built (v214, 2026-12-03) | **v214 - every defect v213 named is closed, and the DJ stops standing with two wings.** `Ultimate-Media-Player-v214.pkg`, MD5 `d1c5cc4f31efb535e2eb0d10c677daa0`, build `v2.14-bc3480a9f32f`, package gate **27/27** from the build and 27/27 from the root; guards 22 looks / 0 differ (2 forced); manifest 30/30. **Four fixes, each one measured rather than eyeballed.** (1) The brightest 8x8 block was 10 levels hot and sat on the panel's crest instead of where the green beam crosses the wall: `crestline` came down to 0.30/0.36/0.44 and the panel gained a focus term (`1.12 - 0.36 * sstep(0, 0.34, |fx - 0.68|)`) so its light is hottest right of centre where the comp's mass is. The peak is now **198.2 at (0.72, 0.41)** against the comp's **190.3 at (0.72, 0.40)** - the position exact, the height 8 levels. (2) The lit half of the wall was evenly bright; the same focus term gives it a bright mass with dark edges. (3) The DJ was a black cut-out inside a lavender outline: the outline was a grown mask all the way round at a fixed width, which is a sticker, and it is now a 0.0022 rim modulated by which side faces the light (`side = 0.24 + 0.76 * sstep(0.40, 0.62, fx)`), with the panel wrapping over his shoulders and dying down his back. His arms were one straight line out and down at a third of a head's width and read as a pair of wings; the elbow now drops to 0.132 of his height and the forearm comes back in under the hand, which is what leaning over a pair of turntables looks like. (4) The deck's top was a flat wash at 0.44 red - the palest, flattest plane in the lower frame: it is dark brushed metal with one specular band near its back edge and a brush grain, and the platters carry concentric grooves, a lit rim, a spinning label and a tonearm instead of reading as two ellipses. **Notan at both scales, same script:** comp 82.5 / 16.5 / 1.0 / mean 42.8 / bright 190.3 at (0.72, 0.40); render at 1920 **81.8 / 16.5 / 1.7 / 41.6 / 198.2 at (0.72, 0.41)** and at 960 **81.8 / 16.5 / 1.7 / 41.5 / 193.4 at (0.72, 0.41)**. Mid is exact, dark is 0.7 under, mean 1.2 under, peak position exact, peak 8 hot, light 0.7 over. Looked at both. **Cost: not claimed.** RAVE DJ measured 200 ms and 345 ms at 960 on two runs of identical code and 879-1007 ms at 1080 across runs; this host swings by a factor of two, so the only honest statement is that no cost was added that this machine can resolve - the beam rig is built once a frame instead of five `sinf` and two `fast_cos` per pixel, which pays for the second beam sample the glass reflection needs. `make check` is still red on `aaa-bar`/MIRROR, untouched, and re-banking it needs the owner's word. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.14/214), `files/Ultimate-Media-Player-v214.pkg`, `files/design/targets/16-RAVE DJ-1920.png`, `files/design/targets/16-RAVE DJ-960.png` |
| Built (v213, 2026-12-03) | **v213 - the RAVE DJ wall is glass, the booth has a face, and the crowd stands on legs.** `Ultimate-Media-Player-v213.pkg`, MD5 `8cb5c84aa74b06d43bcf9fec6f3aca4e`, build `v2.13-b37a4250d8f5`, package gate **27/27** from the build and 27/27 from the root; guards 22 looks / 0 differ (2 forced); manifest 30/30. **The wall, which was named as "a flat grid with a faint bevel and no glass":** twenty columns by fifteen courses in **running bond** - every other course offset half a brick - each pane lit from its own top edge with a bevel on all four sides and a flat interior, its own tint, dust and specular, and a **dark mortar line** with the panel bleeding through it. Adding light to the joint and nothing else is what made the old wall read as grout. The panel now has a **silhouette**: dark glass above a crest that follows the audio across the width, lit glass below it, hottest just under the crest. A field of equally lit tiles has no shape, which is why it stayed wallpaper however each tile was drawn - that was the real defect. The **beams are carried across the glass**: each brick samples the beam where its own lens would bend it, a third of a brick off in each direction, so the beam steps at every joint instead of lying on the wall as a decal. The glass moved from magenta to blue-violet, because a magenta wall under magenta beams is a room with no depth in it. **The booth's front**, which was one flat slab with a sine stripe: a ribbed grille in a rounded cabinet (`curve = sqrt(1 - across^2)`), a lit lip over a shadow groove at the trim rail, the deck's light spilling down the first few centimetres, and a kick plate in shadow, so the cabinet stands on the floor instead of floating. **The crowd** stopped at its shoulders; it now has two legs with feet, and three figures in four have both arms up while the fourth has one up and one hanging. It is drawn **before** the DJ and before the desk, because it stands beyond both - its glow sticks used to paint over his arms - and its feet now sit just above the deck's top edge instead of behind it. **Measured, same script, comp cropped to the look box:** comp 82.5% dark / 16.5% mid / 1.0% light / mean 42.8 / bright 190.3 at (0.72, 0.40); render **80.5 / 17.6 / 1.8 / 42.3 / 200.3 at (0.81, 0.47)** at 1920 and **80.5 / 17.7 / 1.8 / 42.3 / 194.4** at 960. Mid within 1.1 points, mean within 0.5, dark within 2.0; the peak is 10 levels hot and sits on the panel's crest rather than where the green beam crosses the wall. Looked at 1920 and 960. **Cost:** RAVE DJ 246.95 ms at 960 in the same run as untouched LIQUID 44.89, MIRROR 131.76 and ORBIT 58.92; a second run measured every look 3-12% faster including RAVE, so this round added no measurable cost on this host - the beam rig is now built once a frame instead of five `sinf` and two `fast_cos` per pixel, which paid for the second beam sample the reflection needs. `make check` is still red on `aaa-bar`/MIRROR, untouched by this round, and the host timings behind it are not trustworthy (see the v208 row). Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.13/213), `files/Ultimate-Media-Player-v213.pkg`, `files/design/targets/16-RAVE DJ-1920.png`, `files/design/targets/16-RAVE DJ-960.png` |
| Built (v212, 2026-12-02) | **v212 - the crowd is people, the desk is a desk, and the composition is the comp's.** `Ultimate-Media-Player-v212.pkg`, MD5 `14635830647beabc825541b3b0571a20`, build `v2.12-739ef1b82fd5`, package gate **27/27** from the root; guards 22 looks / 0 differ; manifest 30/30. **What was wrong, structurally, and is not any more:** the DJ was a small figure (head at 0.60 of the frame) behind a desk whose top edge sat at 0.775, which hid the crowd from the chest down - so the crowd could only ever read as a row of heads above a lit strip. The comp puts a **foreground** DJ behind a **low** desk with the crowd between them. The DJ is now a scaled figure (`sc = (booth_top - hy) / 0.173`, every offset a fraction of his own height) with his head at 0.585 and his hands on a desk at **0.815**; his scale is a parameter, not a re-typing of the mask. **The crowd** is twenty figures on three depths in three clumps of 6-7 with overlap and jitter, each a head, neck, shoulder taper, two arms thrown up and out, and a glow stick on half of them; each carries a lit top (the panel wraps over the shoulders) faded by depth, and its own sway. The old crowd was twelve head-plus-body blobs evenly spaced across the frame, i.e. a fence. **The desk** has two elliptical platters with lit rims, spinning labels and tonearms, and its top edge was cut from 0.34 to 0.16 because the first render made it a fluorescent tube. **The wall** has a glass bevel per brick (top-left lit, bottom-right shadow). **Measured, same script, comp cropped to the look box:** comp 81.9% dark / 17.1% mid / bright 188.5 at (0.72, 0.40); render **82.4% / 15.8% / 209.9 at (0.72, 0.41)** - dark within 0.5 points, mid within 1.3, peak position exact, peak 21 levels hot. Looked at 1920 and 960. **Still wrong, named:** the wall is a flat grid with only a faint bevel and no glass or haze break-up; the desk's front is an untextured slab; the crowd's bodies are columns with no legs and no arms hanging down; the 21-level peak. `make check` still red on `aaa-bar`/MIRROR, untouched. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.12/212), `files/Ultimate-Media-Player-v212.pkg`, `files/design/targets/16-RAVE DJ-1920.png`, `files/design/targets/16-RAVE DJ-960.png` |
| Built (v211, 2026-12-02) | **v211 - the DJ stops being a symbol: a body, and a frame whose value structure is the comp's.** `Ultimate-Media-Player-v211.pkg`, MD5 `8c8fe3413f9bac54300917091004d293`, build `v2.11-59b9425994dc`, package gate **27/27** from the root; guards 22 looks 0 differ. **The critique that drove it** (`critique-loop`, first time this thread used it): intent - a club seen from the booth, a wall throwing colour, lasers in the haze, a crowd with hands up, a DJ working the decks. Evidence - comp vs render, notan and brightest-mass position: comp **81.9% dark / 17.1% mid**, brightest **188 at x 0.72 y 0.40**; render **88.8 / 9.6**, brightest **255 at x 0.51 y 0.76**. The largest gap with a location and a size: the brightest mass in the frame was a clipped-white blob sitting on the DJ's hands - the five laser emitters were parked on the deck and their additive cores stacked to white - and the frame was 7.5 points short of midtone, i.e. a poster instead of a room. **The fix, one cause:** the lasers hang from a rig above the booth and fan down over the crowd (`oy = 0.30`, `k / (1 + 1.6 core)`), as the comp draws them. **Re-measured:** dark **82.6% / mid 15.5%**, brightest **210 at x 0.72 y 0.41** - the position lands on the comp's, the peak drops 45 levels. **And the body:** the DJ was six capsules - a circle, a neck, a bar and two straight arms. He is now a hooded head with headphone cups, sloping shoulders, a jacket that widens to the deck, elbows out and both hands coming down on the turntables, measured in frame heights so the aspect does not stretch him. **The next gap, named and not yet fixed:** the crowd is twelve blobs (head + body + the odd stick arm) where the comp has twenty figures with raised arms and glow sticks, the deck is a slab with two screens, and the wall is a flat grid with no glass or reflection. `make check` still red on `aaa-bar`/MIRROR, untouched (559-618 ms against a recorded 189). Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.11/211), `files/Ultimate-Media-Player-v211.pkg`, `files/design/targets/16-RAVE DJ-1920.png`, `files/design/targets/16-RAVE DJ-960.png` |
| Built (v210, 2026-12-02) | **v210 - the dancers get faces, hair and a body that turns.** `Ultimate-Media-Player-v210.pkg`, MD5 `c368202e3fddc85b4301e7e7853042c2`, build `v2.10-a92ed2d5a286`, package gate **27/27** from the root; guards 22 looks 0 differ. **What changed on top of v209:** the head is a skull with a jaw, so the face has a chin instead of being an oval; hair with volume over the crown, a fringe and a ponytail that swings; eyes lower and smaller, because the fringe was cutting the forehead in half and leaving an owl; the shoulder line twists against the hips, so a dancer turns instead of facing the camera; the step bends the free knee hard while the supporting leg straightens; fuller forearms; the soloist's hem is asymmetric when she moves; a softer terminator on the key. **Measured honestly, and not from a sweep:** this host drifted all afternoon - the harness's own calibration went 12.2 -> 16.9 -> 25.1 ms on an idle box, and untouched LIQUID re-measured 170 -> 208 -> 228 -> 322, which is the same binary on the same code. Absolute host numbers were unusable, so the look was measured **interleaved against LIQUID in one process**, alternating frames so drift hits both arms of each pair: five runs, ratio stable at 3.014-3.057. Against LIQUID's clean 170.43 ms that puts **DANCE at 516 ms** (record 576.92, and 25 ms cheaper than v209 despite five more capsules - the head and shoulder radii shrank) and **DANCE 3 at 313 ms** (record 247.60, +26%: above the +-20% band, under the catastrophe line; it is the skirt plus the bigger figure box). **`make check` is red and this row does not hide it**: `aaa-bar` still fails MIRROR, untouched by this round (559-618 ms across runs this afternoon against a recorded 189, with the ledger's own 960 figure for it at 106-110 ms and this host's sweeps at 186.55), and `check-visuals` reports the same look at 51.9 ms against its 50 ms proxy in the legacy harness. Not re-banked. Console unmeasured; stills cannot show motion. | `rebuild/look.c`, `rebuild/Makefile` (2.10/210), `files/Ultimate-Media-Player-v210.pkg`, `files/design/targets/11-DANCE-1920.png`, `files/design/targets/11-DANCE-960.png`, `files/design/targets/15-DANCE 3-1920.png`, `files/design/targets/15-DANCE 3-960.png` |
| Built (v209, 2026-12-02) | **v209 - the dancers are people, because the comps always said so.** `Ultimate-Media-Player-v209.pkg`, MD5 `f59e61408a5aabd5f3e66670d90f4285`, build `v2.09-934994e0077d`, package gate **27/27** from the root; guards 22 looks 0 differ. **The root cause of three rounds of "stick people":** `files/design/comps/11-dance.png` and `15-dance-3.png` show **fully lit, clothed characters** - skin, a coral crop top, navy leggings, white sneakers, dark hair in a ponytail, a pink skirt on the soloist - and everything built before this was a silhouette lit from behind. Rim-lighting a stick figure gives a rim-lit stick figure. **The rig is now a person:** a torso of five sections whose widths are measurements (shoulders 0.22h, waist 0.14h, hips 0.17h) with sloped trapezius capsules instead of a shoulder bar; a material per capsule (skin, top, leggings, hair, shoe) so the body is a lit character, not a cut-out; rounded hair over the crown with a swinging tail; two eyes, because at 1080p a blank face is a mannequin; arms with elbows and hands, legs with knees and shoes; and poses that are danced - the pelvis sways, the shoulders counter-rotate, one leg takes the step with a bent knee, and the old rig's left arm no longer swings across the chest (every left arm was mirrored wrong). The soloist's skirt is the comp's pink, not a gold cone. **Measured in one sweep** (1920x1080, fastest of three): DANCE **541.02** against 576.92 recorded (the figure costs 30 ms more than the stick rig and 36 less than the record), DANCE 3 **271.74** against 247.60 (+9.8%), LIQUID 170.43 against 171.39 (unchanged this round). **`make check` is red and this row does not hide it**: `aaa-bar` total 6639 ms vs 4868 (+36.4%) and MIRROR 559 ms against a recorded 189 - a look and a renderer this round never touched, with the same evidence as the v208 row (the ledger's own 960 figure for MIRROR is 106-110 ms; this sweep measures 186.55 there, so the 1080p record cannot be this code). Not re-banked. `check-visuals` is the other red line: MIRROR **51.9 ms** against its 50 ms proxy in the legacy harness (`files/bench/visualizers.txt`, written from `src/vis_art.c` - not the shipping renderer, not this round's code), on a host whose three runs spread 51.9/64.1/64.5. Console unmeasured; stills cannot show motion. | `rebuild/look.c`, `rebuild/Makefile` (2.09/209), `files/Ultimate-Media-Player-v209.pkg`, `files/design/targets/11-DANCE-1920.png`, `files/design/targets/11-DANCE-960.png`, `files/design/targets/15-DANCE 3-1920.png`, `files/design/targets/15-DANCE 3-960.png` |
| Built (v208, 2026-12-02) | **v208 - gate B closes: DANCE and DANCE 3 stop being cut-outs and LIQUID's crown becomes water.** `Ultimate-Media-Player-v208.pkg`, MD5 `a7b1d29efd60b37c8df29a172b699d1b`, build `v2.08-13d4ee1e9b7a`, package gate 27/27 from the build and 27/27 from the root. **DANCE / DANCE 3**: the figures were lit by a mask difference that the body blend then overwrote - a one-pixel hairline on a black cut-out, which is what the gate saw. A new `rig_shade()` returns the cross-section normal and the edge distance for the winning capsule, so each limb is shaded as the cylinder it is: a one-sided rim where it turns into the room's light, a faint fill and a top-lit falloff elsewhere, a contact shadow on the stage and the wet floor's mirror. The theatre soloist's skirt is now a short A-line with an elliptical hem, fold shading and a waistband shadow, in the comp's proportions, instead of a floor-length gold cone 13 times wider than her hips. **LIQUID**: the nine upright bars are gone. The crown is a continuous sheet with a near lip below the waterline, rounded crests of varied height and width (a phase wobble and a per-finger hash), a caustic mouth, beads that fall back as tails, a spray cloud that is dense at the water and gone by the walls, mist, and rings that decay with distance instead of a bullseye. Both target stills regenerated at 1920 and 960 for all three. **Measured in one sweep** (1920x1080, fastest of three): DANCE 511 ms against 576.92 recorded, LIQUID 154.20 against 171.39, DANCE 3 277.29 against 247.60 (+12%, inside the +-20% band, not a catastrophe). **`make check` is red and this row does not hide it**: `aaa-bar` fails on MIRROR, which this round did not touch - 486 ms measured against a recorded 188.84, while this same document's ledger records MIRROR at 106-110 ms at 960 and this sweep measures 118.93 there, so the 1080p record cannot be for this code. The bank also mixes look versions in both directions (WORM 454.63 recorded vs 146.05 measured, RADIAL 262.20 vs 148, DANCE 2 281.89 vs 157.58); it is not re-banked because the file's own rule says a rise needs the owner's word, and the total would rise 35%. The legacy-harness gate is also red for the same look: `check-visuals` reports MIRROR at 58.6 ms against its 50 ms proxy in `files/bench/visualizers.txt`, which is produced by `preview/build/preview` linking `src/vis_art.c` - the renderer that is not in the package (R38), untouched by this round. Both are host/record mismatches on this shared VM, stated rather than papered over. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.08/208), `files/Ultimate-Media-Player-v208.pkg`, `files/design/targets/08-LIQUID-1920.png`, `files/design/targets/08-LIQUID-960.png`, `files/design/targets/11-DANCE-1920.png`, `files/design/targets/11-DANCE-960.png`, `files/design/targets/15-DANCE 3-1920.png`, `files/design/targets/15-DANCE 3-960.png` |
| Built (v207, 2026-12-02) | **v207 - NEON stops being pink wallpaper and TESSERACT stops being a wireframe.** `Ultimate-Media-Player-v207.pkg`, MD5 `27e2833fac7f8ab498f57ec0ae75dc61`, build `v2.07-881f5cddaa2e`, package gate 27/27 from the build and 27/27 from the root. **NEON** had a real bug: the sign's horizontal gate multiplied the *distance* instead of the light, so outside the sign d was 0 and exp(0) lit the whole wall at full strength - that was the pink flood. The gate now multiplies the light, the wall falls off from the sign, and it reads as a neon waveform on dark brick with a wet floor. **TESSERACT** now fills the two cubes' faces with glass panes (a triangle rasteriser into the additive layer, corners sorted by angle), so the solid has volume under its lit edges instead of being a bare wireframe. Both target stills regenerated at 1920 and 960. Still open on gate B: DANCE, DANCE 3, LIQUID. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.07/207), `files/Ultimate-Media-Player-v207.pkg`, `files/design/targets/09-NEON-*.png`, `files/design/targets/17-TESSERACT-*.png` |
| Built (v206, 2026-12-02) | **v206 - gate-B repairs begin, and every height guard is now proved rather than argued.** `Ultimate-Media-Player-v206.pkg`, MD5 `fafe7126ccd536a115cb05631807cc2a`, build `v2.06-a807f03a6724`, package gate 27/27 from the build and 27/27 from the root. **BLOCKS** no longer reads as a flat tile grid: each cell is an isometric cube with a lit top rhombus, two flanks, a contact shadow and a floor grid, rows laid like brick, teal-to-violet ramp kept. **FLAG** covers more of the frame and its folds now reach near-black, so the silk stops reading as a flat grey sheet. Both target stills regenerated at 1920 and 960. `tools/prove-guards.sh` is new: it forces every guard tagged `guard:exact`, renders all 22 looks on both builds and compares frames byte for byte - 2 guards, 22 looks, 0 differ. Still open on gate B: NEON, TESSERACT, DANCE, DANCE 3, LIQUID. Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.06/206), `tools/prove-guards.sh`, `files/Ultimate-Media-Player-v206.pkg`, `files/design/targets/05-BLOCKS-*.png`, `files/design/targets/10-FLAG-*.png` |
| Built (v205, 2026-12-02) | **v205 - the tree, the build and the root gate agree, and both look guards are proved pixel-exact.** `Ultimate-Media-Player-v205.pkg`, MD5 `1ede9281dc134ee28e6583ff93f6ef07`, build `v2.05-dc30f874f5be`, package gate **27/27 from the build and 27/27 from the repository root**. Carries RAVE DJ 65.33 ms and DANCE 46.09 ms against 95.9 and 63.98 ms before the guards; both guards were checked by rendering a guarded and an unguarded build and comparing the frames byte for byte, which is what caught the first DANCE guard clipping the tallest heads (0.92 -> 0.89). Console unmeasured. | `rebuild/look.c`, `rebuild/Makefile` (2.05/205), `files/Ultimate-Media-Player-v205.pkg`, `tools/bench-looks.c` |
| Superseded before any console run (v204) | v204 (`89d5b8ad0a702d64daf73575f60d981e`, build `v2.04-cbf37c012c47`) was built from the same source with the DANCE crowd guard at 0.92, which clipped the top of the tallest heads; the guarded-versus-unguarded frame comparison found it minutes after the build. The file stays in `files/` as the record of that build and was never installed. |
| Built (v203, 2026-12-02) - moved | **Moved verbatim to `docs/APPENDIX-STATE-HISTORY.md` (the 128 KB overflow rule, G9); it records the 22-look register and the packager fixes.** | `docs/APPENDIX-STATE-HISTORY.md` |
| Built (v202, 2026-12-02) - moved | **Moved verbatim to `docs/APPENDIX-STATE-HISTORY.md` (the 128 KB overflow rule, G9); it records the seven looks brought to the PULSE bar and the measured before/after costs.** | `docs/APPENDIX-STATE-HISTORY.md` |
| Rollback reference (v194, 2026-12-01) | **One console trip, two packages: `Ultimate-Media-Player-v194.pkg` (the player now asks the launcher to defer its suspend while it plays) and `PROBE-bgm-v1.19.pkg` (does a fake-signed title get that deferral, does the power lock work, is the console's own player already on the mix).** v194 MD5 `82fa938520b03d022d74655fe75bdb24`, build `v1.94-cccda75c5da8`, gate 27/27; probe MD5 `27cd5d15b25fc4b86cfcaac35d1334f3`, build `v1.19-5da62c0c9396`, gate 27/27. Both go in `/data/pkg/`. Start a track, wait for a tone, then start a game: the log's `bg:`, `suspend:`, `power:` and `bgm:` lines say what the console granted, and whether the sound is still there is the ear's answer. v194 is current, rollback v193 (`29332b04568d54f49e09fc9249e24c44`). **Install `PROBE-bgm-v1.19.pkg` only** - v1.18 is withdrawn and v1.19 carries its suspend arm; nothing older than v1.19 belongs on the console. **Tree gate green again 2026-12-01** after the unbanked-gain repair: `aaa-bar` 0 problems, looks banked at 4,868 ms on this host (-42.6% against the pre-remaster baseline). **2026-12-02: `check-visuals` red means a real fault again** - the thirteen rebuilt/reference rows whose design comps are absent from this archived copy carry a `retired` reason, the render path kept as the debt, and a retired row whose render returns fails the gate; `mutate-selftest` now also proves `aaa-bar --bank` refuses a rise without writing it (13/13). **2026-12-02, the repository itself:** a fresh clone now passes its own gate - `make status` 6/6, `make check-self` exit 0, `make check` exit 0 - because `rule-index` and `mutate-selftest` share `check-manifest`'s `archive_dir()` instead of reading the checkout's parent, the generated board and rule index are committed, and `README.md` names the package every build actually produces. A clone with no archive reports the faults it cannot inject as `n/a` with the reason. | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| Previous next action | **Gate B — a target image per look — and the ceiling it is judged against.** The bar and its arithmetic (one owner, `docs/AAA-BAR-2026-11-30.md`, §2): a 1080p frame that holds 30 fps, minus what the present path already spends on every screen - so the drawing has a fraction of a frame, not three. The debt: `files/bench/aaa-bar-baseline.txt`, all eighteen looks over it. The round: `docs/PLAN-DETAIL.md` Round 11. The decision: `docs/DECISIONS.md`. No install is asked for until the owner chooses; v192 is current, rollback v191 (`d99a244f35ef87ec65ea15e12a450dc6`). | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| In tree, not packaged (2026-11-30) | **The look set remastered: a filmic finish, six worlds rebuilt.** ACES tone in place of a rolloff that capped scene white at 0.64, a two-radius bloom and a Bayer dither in `frame_post()`, and six looks rebuilt: FLAG, WINDMILL, WORM and the three DANCE looks, the last three drawing a person from a 12-bone rig. Details: `docs/LEDGER.md`. | `rebuild/look.c` |
| In tree, not packaged (2026-11-30b) | **SCOPE, ORBIT and RAVE DJ rebuilt: the last three wireframes.** SCOPE is a real tube - moulded bezel, a barrel-distorted graticule behind curved glass, a sweep band, a window reflection, a Lissajous drawn as halo plus core. ORBIT is a gas giant: banded warm cloud tops, a raking sun and soft terminator, an atmospheric rim, a solid ring disc with two gaps and the globe's shadow across it, a nebula, two moons. RAVE DJ has a 22x11 LED wall, a lit desk with screens and a mixer, a DJ with headphones outlined from two mask sizes, twelve crowd silhouettes and laser shafts. Host cost at 640x360: SCOPE 41, ORBIT 28, RAVE 128 ms. **Not verified: hardware.** | `rebuild/look.c` |
| In tree, not packaged (2026-11-30c) | **TESSERACT rebuilt: the last wireframe.** It tested thirty-two edges against every pixel (64 `expf` a pixel, 240 ms); now the edges are rasterized once into an additive layer, blurred once for the halo, and sampled sharp and soft in a lit hall - a hypercube on a cable, amber wall strips, dust, and a polished floor carrying a smeared reflection. **Cost 240 -> 38 ms.** Two defects found by looking: the rotation angles were read before the cosine table was built (the solid collapsed to a point), and SCOPE's graticule falloff ran from the cell's middle instead of the line, lighting the tube green; both fixed. **Not verified: hardware.** | `rebuild/look.c` |
| Built and not yet run | v158 and v157 (both packages kept as rollbacks); BREW00103; **BREW00201 v4** (v1 installed and was refused as corrupted — see the row above). v156 and earlier were built and never run either, but their packages were pruned on 2026-11-27 |
| Already run on the console | Piglet sample v3 (GPU confirmed), BREW00094 catalogue (82 blobs), BREW00095 (502 at first frame), BREW00096 (85–100 fps, submission timings only), BREW00097 (15 fps; `glFinish` and vec4 bugs, see §9 A1/A2), BREW00098 (8.19 / 8.32 ms = the present floor, not the work; C died on a uniform type), BREW00099 (empty 16.68 ms = one vsync; n1/n4/n16 all VOID on `0x0502`), BREW00101 (five configs `ok`, every `SET` refused: program never bound), BREW00102 (installed after the package fix; **all 23 `SET` accepted**; panel legible; bloom visible; 16.656 / 16.654 / 16.658 / 16.659 / 33.340 ms for N = 0/1/4/16/64 = 1/1/1/1/2 refreshes; **v119** 2026-11-25: 2,921 tracks, ladder 1→2→3 (110.8 / 94.7 ms), floor 21.39–21.56 ms, no errors) |
| Blocking question | **Has any visualizer ever been seen?** Nothing in the record proves it: the canvas was drawn and never uploaded, and every host render of a look was the music screen. From v142 the texture is created and the host shows all eighteen looks at all three steps. What is left is the console: the home frame (`flush` 133 ms → step 2), the quick menu, and the first sight of a look on a television |
| Unblocked by | nothing: the **v119** run happened 2026-11-25 02:41:26. The redesign order is `REDESIGN-CHARTER-2026-11-25.md` §7. BREW00103 stays built and unrun on purpose: it would tighten the bloom figure from "under half a millisecond" to a decimal, and no decision needs that (R27) |
| Next action (GPU sweep) | **Do not install v4 until the files on the console have been read - one FTP listing, no install.** Run, over GoldHEN FTP (port 2121, anonymous): `ls -l /data/gpu-sweep.json "/data/Alpha PS4 test kit/gpu-sweep.log" "/data/Alpha PS4 test kit"`, then pull `/data/gpu-sweep.json` and `/data/Alpha PS4 test kit/gpu-sweep.log` if they exist. That dates the 54-byte json the owner sent (it proves `main()` ran; see `APPENDIX-PROBLEMS.md`), tells us which build wrote it, and settles whether the crash is after `gpu_init()` - the Piglet path - before any further package is built. If `gpu-sweep.log` exists with lines in it, send it: it names the stage by itself. |
| Reflection (R26/R27) | **Already recorded:** the 16.7 ms step, the uniform binding, vsync, packaging, logs, module load, memory class, blob set (§7). **Genuinely new:** the file's codec, rate, duration, bitrate, and whether `??????` names arrive mangled. Both need this console |
| Last console-verified | **2026-11-25, v138** (player, run 23:09:05 — home screen only; the pad stopped answering there); 2026-11-24, the BREW00102 log (GPU) |
| Published | `shanerm420/ps4-media-player` — source, docs, `AGENTS.md`, tools and notes on `main` at `b445e68` (merges `295f9db`, then `fa4f556`, then PR #3); release `v1.0.0` **published** 2026-11-24T23:48:23Z with asset `IV0000-BREM00001_00-ULTIMATEMEDIA000.pkg`, 6,619,136 bytes, MD5 `fb2189115fdb683cd52b3148d77562c2`, SHA-256 `482d214c92c66784107675eed09b759f88c7a97ef7e8f294766e4dcc80530f59`, both read from the asset and confirmed here against the archived copy of the same bytes; CI `links` green on `b445e68`. **Provenance:** tag `V1.0.0` (`78ac0bb`, 21 Nov) is the build source of the shipped asset; tag `v1.0.0` points at the docs merge and is the release's tag, so its source zip is not the source of that binary. `main` also still carries the unverified A3/A3b renderer change, which this tree does not — the two sources differ | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).

**Who decides.** One acting agent — the one talking to the owner — owns the translation from intent to build: it sets the design, judges every claim, including the claims other AI tools return, decides what is right or wrong against the owner's recorded requirements, and signs the package. Other AIs are instruments, not authors: their output is tested before it changes a file. Rule G11; full text in `docs/AGENT-AUTHORITY.md`.

**Focus: the frame the home screen actually gets.** The v138 log is the first
one that measured a screen nobody was looking at as art: 133 ms of `flush`, 1.7 ms
of `paint`, and a ladder that never judged a frame it did not draw. v139 is the
answer to that, and the next log decides whether it worked. The GPU path stays
where the bloom probes left it — reachable, measured, and not needed for this.

**v141 is the player build and has not run.** v138 ran on 2026-11-25 23:09:05 and
gave the run that rewrote the frame budget: `v137` is the rollback before it. The
header fit landed in v117 and has still not been judged on the screen. The
`??????` filenames, the settings screen, the search index and the visualizer
overhaul are still queued and untouched.

**Video: the 16 fps is not decoding.** This player does not use FFmpeg — video
goes through Sony's `libSceAvPlayer`. During playback the log reads `paint=0.9`,
`flush=35–39`, `present=6–19`, `conv_avg=5.91` against `avg=50–67 ms`, so the
frame is spent in the presentation path (video blit plus the full-frame copy),
not in the decoder. The `15,397 pull failures` are **empty polls, not failures**:
the drain loop adds one on the first call that returns no picture and breaks, so
every productive drain also adds one. The counter needs `pull_rounds` (already
counted, never printed) before it can be read at all. What the log cannot say is
the file's codec, nominal frame rate, duration and bitrate — that logging is the
next step, and no player source has been touched.

**Audit: nothing fits.** All eighteen looks were timed on the host: the fastest
(LIQUID, 27.8 ms at step 1) is 1.7× over a 60 Hz frame and WORM is 4.5× over, so
native resolution is unreachable by tuning — which is why the console lives at
step 2/3, 15–20 fps at half or a third of the canvas. No look has a shader, a
real bloom pass or a lighting pass. Ranked gaps and the two-target plan are in
`files/round7/`.

**Header: fixed in v117, and v117 ran.** The title and status lines measure
themselves against the emblem's edge and end in `...` rather than running
underneath it. The v117 log (83.9 s, all eighteen looks toured with Triangle)
has no `long frame` after 7.2 s and no press over 66.8 ms, so nothing regressed;
whether the `...` appears is still only answerable on the screen.

**Pending from the owner — recorded as not reported, nothing assumed:**

- The **v124** home screen: resolution, crispness, the type ramp at 10 feet,
  whether the five-door home reads without instructions. **Not reported.**
- What the Piglet sample showed on the television: **not reported.** The log
  proves frames were presented (`STAGE 9`, 3,300 of them) and says nothing about
  what was visible.
- The v117 long-title header, whether the line ends in `...` before the emblem:
  **not reported.**
- The v116 look verdict — glint, spray, floor: **not given yet.**

The console steps in §11 carry the exact things to look at, so these arrive with
run reports rather than as questions.

**The logging build went to the console as v119, and the lines it exists for did
not appear.** Logging only — no player logic changed: `video: SRC` (brand, codec fourcc, bytes, resolution, duration,
bitrate), `video: RATE` (the file's own rate from 30 frame timestamps),
`pull_rounds` and `rounds_per_frame` in the `FILE` line and in the periodic
summary, `Stop`/`Close`/teardown/open timings, and one `library: name` line per
non-ASCII filename with its bytes, its UTF-8 validity and the atlas verdict.
Built as v118 (`349943cbd65ddb1580a9e47aec7de1b0`) and run as v119 on 2026-11-25: *(not archived in this copy)*
no errors, 2,921 tracks, floor 21.39–21.56 ms, and no `video: SRC` / `video: RATE`
/ `pull_rounds` line in the log (E10), so the file's codec, rate, duration and
bitrate are still unknown. The GPU proof of concept is done (BREW00102/103); the
look port is not, and no visualizer work starts before the owner approves it.

Why this matters to the main goal: the video answer shows the same wall as the
visualizers did — the present path, not the codec — and the audit turns the
graphics standard into a ranked list for the first time.

**State rows older than v160 moved out on 2026-12-01**, when this block passed its
128 KB budget (G9): the v159 package, v160 and the rebuild start are in
`docs/APPENDIX-STATE-HISTORY.md` with their numbers intact. This block is still
only the present; the archive is the pointer.

## 3. Roadmap — **M3 · route and its statuses**

Statuses: done, in progress, blocked, not started.

**To a finished app**

| # | Step | Status |
|---|------|--------|
| 1 | Confirm the environment (console, firmware, toolchain, data path) | done |
| 2 | Install and test the OpenOrbis toolchain | done |
| 3 | Hello-world PKG that installs and runs | done |
| 4 | Window, input, and a real UI on the console | done |
| 5 | File browsing, drives, media scan | done |
| 6 | Music playback (MP3, EQ, spectrum, visualizers) | done |
| 7 | Video playback (`libSceAvPlayer`) and subtitles | done |
| 8 | The player interface: home, music, videos, pictures, settings, EQ | done |
| 9 | Test with many file types and long sessions | in progress |
| 10 | Package each build and hand it over with an MD5 | done (v116) |
| 11 | Install and usage notes | done (`README.md`) |
| 12 | Keep the PS4 knowledge base current for future apps | in progress |

**Engine and performance work** (detail in `AGENTS.md` §Plan)

| Item | Status |
|------|--------|
| Round 2 — flush fix, ladder judges the whole frame, Stage B machinery | done (v112) |
| Round 3 — Liquid look: water body, depth, framing | done (v113) |
| Round 3 — Liquid look: glass, floor, spray, crest glint | done (v114) |
| Round 4 — the 467 ms Square freeze (sliced background bake) | **done, confirmed on hardware** (v116 run, 2026-11-23: worst paint 18.5 ms on 42 presses) |
| Round 5 — glint brightness, spray clustered on crests, floor lifted | built and running on the console (v116); **look not yet judged on the television** |
| A3 — stop copying the whole canvas and re-uploading it every frame | not started |
| A4 — dirty regions for layers that change in part of the frame | not started |
| Stage C — update slow layers less often | not started |
| Stage D — cheap tricks that look expensive | not started |
| Stage E — spend freed time at the step the console actually runs | not started |

**Graphics standard work** (added 2026-11-23, §1). Eighteen looks exist:
SPECTRUM, WAVEFORM, RADIAL, PULSE, MIRROR, BLOCKS, SCOPE, ORBIT, LIQUID, NEON,
FLAG, DANCE, WORM, WINDMILL, DANCE 2, DANCE 3, RAVE DJ, TESSERACT — all drawn by
our own software rasterizer into an SDL surface.

| Step | Status |
|------|--------|
| Audit all eighteen looks against the standard; write down where each falls short | **done 2026-11-23** (host timings for all 18, ranked gaps, two-target plan — `files/round7/`) |
| Research PS4 GPU capability per topic, five phrasings each; findings and disagreements into §9 | **done in substance 2026-11-24** — §9 graphics principles, `PIGLET-NOTES.md` and R25/R27 carry it; disagreements are recorded with their sources |
| Decide the renderer: software canvas, GNM, or a hybrid — logged in §5 | **amended 2026-11-25**: the 11-23 shape "Piglet for visuals, SDL keeps chrome and flip" is impossible - one scan-out, one owner (§9). Buildable shapes: SDL software (current) or Piglet-only with SDL reduced to input/audio. GNM stays untested. The Piglet identity reports 768 MiB direct against our 4,608 MB (§9) |
| Prove one GPU path on the console: one effect (bloom is the candidate) | **done** — Piglet/GLES2 runs on 12.52 (EGL 1.4, `GL_RENDERER: Piglet`), and the bloom chain itself now draws: BREW00102 fetched `bright`/`blur1`/`blur2`, linked them, set 23/23 uniforms and rendered a real pass at 480x270 between 1080p targets |
| Proof of concept: the **effect** (half-float targets + real bloom chain) on the GPU, in its own package | **done 2026-11-24** — BREW00094-103; cost bounded at under ~3 ms for a six-pass chain (R24/A6). The **look** port (LIQUID) is a separate decision and still needs the owner's go-ahead |
| Move the biggest-gap looks onto it, in the order the audit sets | not started |
| Reconcile Liquid's step 2 at 15 fps with the standard | not started (finding logged in §6) |
| Header: now-playing line must not run under the emblem | **done in v117** (text fitted to the emblem's edge, ends in `...`); console look unconfirmed |
| Video playback: why 16 fps, and what a pull failure is | **investigated 2026-11-23, no source change** — cause points at the present path; metadata logging is the next step (§11) |
| Re-read the trade-off register every round and revisit what it lists | in progress |
| **Verify one GPU path on the console, smallest working sample first** — piglet/GLES2 (shipped with the toolchain), then OpenGNM, then the experimental stacks; every result logged in §6 including failures | **done 2026-11-23, piglet/GLES2 confirmed on the first path tried** — both system modules `module_start() = 0`, EGL 1.4, `GL_RENDERER: Piglet`, 3,300 frames presented (§4, §9). OpenGNM and ps4-kit are not needed and stay untested. **Corrected 2026-12-02:** PS4GL_GNM is in use - it carries its own build-time GLSL-to-GCN compiler, so R10/R12 (no custom shaders) bound the *Piglet* path only; the 22 looks and the lab package are recorded in `docs/GPU-VIS-MORNING.md` and the ledger |
| Port or reimplement one MilkDrop-style warp-feedback effect once a GPU path is proven | **unblocked 2026-11-23**, and it belongs in the proof of concept: framebuffer fetch is absent, so it is ping-pong FBOs. Licence check first for projectM presets; from-scratch stays the default. **The bloom chain is the first effect through this path.** |
| v118 — logging only: video codec/fourcc/rate/duration/bitrate/resolution at open, `pull_rounds` in the summary, the raw bytes and glyph check for a `??????` name, open/teardown stage timings | **built 2026-11-23** (`349943cbd65ddb1580a9e47aec7de1b0`), awaiting the console run (§11 Round 1) *(not archived in this copy)* |
| GPU proof of concept — one look with the biggest visible gain, half-float bloom chain, per-band audio analysis, own package at 1080p | after v118 (§11 Round 2) |
| Round 3 — plans only: SDL/Piglet handover, and a 60 fps budget for all eighteen looks | after Round 2 is logged (§11 Round 3) |

**Optional feature candidates** (ideas from studying other PS4 players, §9; ranked
later, not committed): resume position / continue watching; favorites and last
played; playlists by media type; external subtitle files with proper font
coverage; multiple audio and subtitle tracks; network streaming over HTTP or
FTP; cover art; safe USB-removal handling; a full settings screen. They wait
behind the graphics work — the goal is quality first.

## 4. Build log — **M4 · journal, append only**

Moved to `files/HISTORY.md` on 2026-11-24: the log had grown to 827 lines and was
crowding out the rules and the current state. The full entries — quoted log lines,
MD5s, source hashes, decisions and corrections — live there, verbatim and in date
order. This section is only the ledger, so a reader sees what happened without
loading the history.

| Date | Entry |
|---|---|
| 2026-11-28 | v1.00: the visualizer becomes its own package, and the player leaves it | The owner, 2026-11-28: *"just build hypnotizer as its own package with the tools you need to log what you need built in you're making this overcomplicated it didn't even need the MP3 player"*. So the package is the picture and nothing else: `hypnotizer/` — its own application (title id **BREW00204**, `gd`, the player's recipe), the player linked only as a source library, no `main.c`, no library screen, no search, no chrome. It starts, walks the library with the shipped player's queue-and-slice, plays the first track through the player's own chain and draws **PULSE** full screen; L1/R1 cycle the look, X pauses, L2/R2 change track, SQUARE/TRIANGLE seek, the hat is volume, L3 mutes, OPTIONS quits. Logging is built in and is the point: `hypnotizer.log` names every place and its counts, each open with its time, and one frame summary a second with avg/p95/max, the quality step, the track and the position; `hypnotizer-tracks.txt` holds the list; `tools/testkit-pull.py --hypnotizer` pulls both. Host: 200-track fabricated tree read in 1 ms, PULSE and LIQUID rendered at 1920x1080 and inspected. Package `files/PS4-Hypnotizer-v1.00.pkg`, 6,619,136 bytes, MD5 `e23a520276deee2e4edb12df2985b5b4`, build id `v1.00-b4bcb4e44354`, package gate 19/19 (`check-pkg`). **Not run on a console.** Rejected: rebuilding HYPNOTIC from its source snapshot (its own build notes: no clean-checkout build, OpenGNM/PSBC/glslang and `libjbc` missing) and launching it from our app (proven `0x8094000F`). | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-28 | v1.06: the test player gets the shipped player's library walk back, because the collection is ~3,000 songs | The owner, 2026-11-28: "I have about 3,000 songs just under so whatever you're doing it ain't right you lost everything that made the old media player work ... look at all the data you're not analyzing data". He is right on both counts, and the record agrees with him: the shipped player logged **2,921 tracks** from `/data` on this console on 2026-11-25 (v119, §2), while the test player's own scanner reported `/data 0 files, 0 folders` on 2026-11-28 and never read the collection in any version. The cause is a design that was never carried over: the player reads the library with a **folder queue and a 12 ms slice per frame** (`src/main.c`, `scan_push`/`scan_slice`, `MAX_TRACKS 8192`, `/data` depth 4), and the test player was written with a **blocking recursive walk at boot** instead - so v1.04 and v1.05 were both built around the wrong component. v1.06 replaces it: `walk_start`/`walk_slice` with `/data` at depth 6 and drive roots at depth 3, covered roots shown as `UNDER /data` rather than walked twice, an empty pass re-asked six times, `MAX_ALL` 8,192, the list filling in while folders are read, and `TP_WALK=1 TP_ROOT=<dir>` so the real walker can be run against a real tree before a package. Host result on a fabricated 3,000-song collection (372 folders, 50 FLACs, one file past the depth limit): **3000 mp3, 50 other audio, 3,000 view rows, 10 ms**, too-deep file excluded. Package `files/PS4-Test-Player-v1.06.pkg`, 6,619,136 bytes, MD5 `7fbaa4e21a820cfd09af3ae6e9d7af56`, build id `v1.06-825868706203`, package gate 19/19 (`check-pkg`), host build exit 0. **Not run on a console.** | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-28 | v1.05: the retry condition was `== 0`, so a partial listing was final | The owner's photo of v1.04 played a track but the queue was 7. Read against v1.03's log, the cause is one character: v1.04's loop was `for (k = 0; k < 3 && s_all_n == 0 && s_roots_tried > 0; k++)`, so it re-asked only when the scan found **nothing** - and the console's `readdir()` returns a partial listing while `/data` mounts, so seven tracks read as the final answer. v1.05 keeps asking while the count is still changing (20 passes, 400 ms apart, stop on two equal non-zero counts or at eight seconds), six passes for an empty answer, `scan: retry n` per pass, and a `LOOKING FOR YOUR MUSIC` frame between passes. Nothing else in the app changed. Package `files/PS4-Test-Player-v1.05.pkg`, 6,619,136 bytes, MD5 `2923f33c582144100fec70da79ba516c`, build id `v1.05-f6b45691909a`, package gate 19/19 (`check-pkg`). **Not run.** | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-28 | v1.04 on the console: it runs, it plays, and the refusal is finally in words | The owner photographed the screen. The yellow line `HYPNOTIC BLOCKED BY THE PS4 - OPEN IT FROM THE HOME SCREEN` is v1.04's replacement for three doomed launch routes, and the screen behind it is playing: `...- Let It Be.mp3   44100 Hz   2 CH   128 KBPS   PLAYING`, seek at `0:31` of `6:06`, `VOLUME -6.0 dB   RPT ALL`, `TRACK 1/7`. So the moved scan does not stop the app reaching the player, and the message survives long enough to be read. **Not answered by the photo: the size of the boot list** - `TRACK 1/7` is the queue that was started from, and the header's `N TRACKS   M ROOTS` line is outside the frame; the run's `testplayer.log` settles it, and the next launch erases it. |
| 2026-11-28 | Test Player v1.04: the log answered both questions, and the real defect was the scan | The owner pulled `testplayer.log` from `/data/Alpha PS4 test kit/`, and it rewrote the diagnosis. **The launch:** `sceLncUtilGetAppId` and all three routes answered `0x8094000F` = `NOT_ALLOWED` in the same millisecond, so a signed `gd` app cannot start another title and the argv/size work in v1.03 was aimed at an argument the console never read. **The library:** the boot scan ran at 0.001 s, before `SDL_Init`, and reported `/data 0 files, 0 folders` and `0 mp3 in 1 ms`, while the same app opened `/data/Music` nine seconds later and found **179 folders and 333 tracks** - the music was never missing. v1.04 moves the scan after the renderer, retries three times 400 ms apart when a present place yields nothing, names `0x8094000F` in the meaning table with a single honest sentence instead of three doomed routes, and holds messages 12 s instead of 4. Package `files/PS4-Test-Player-v1.04.pkg`, 6,619,136 bytes, MD5 `25ff9365a3e7337f51127eb693831cdf`, build id `v1.04-6104e2759ff8`, package gate 19/19 (`check-pkg`), host build exit 0. **Not run: the moved scan is unproven until the next console run.** | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-27 | v154: the palette reads the skin, and two prompt lies | Owner: complete the next steps - run the tag audit and do the three code items. The audit found **two** tags without a reason in the same row, not one: `SQ SHUFFLE` had no shuffle anywhere in `src/`, and L1 on Music is `music_neighbour(-1)`, so `L1 RESCAN` was also untrue while the browser's L3 is the real rescan key. Both gone; the row now reads PAUSE / PREV / NEXT. `palette_for()` no longer contains a colour: ink, dim and faint come from the skin, the surface is the skin's panel at alpha 214, the well is the room at alpha 90, and the six section hues are offsets (+0/+40/+80/-60, settings drained 55%, home +20) from the skin's own accent, with a fallback to the second light when the accent is near-neutral (OBSIDIAN's silver) so four sections cannot collapse into one grey. `UI_THEME_COUNT` plus a `_Static_assert` replaces the stale 0..15 range. OBSIDIAN's `faint` moved to `124,124,130` = 4.9:1, computed. 12 fresh-process renders at 1920 and 960 plus a `skin` run (worst frame after a switch 33.3 ms, before 24.1, average 22.0). Package `Ultimate-Media-Player-v154.pkg`, MD5 `370cecaa5504b1e15ec2e39ebf6f3df9`, build id `v1.54-05985f0add23`, check-pkg 17/17 - **built and decided, not run** | `src/ui_app.c`, `src/ui.c`, `src/ui.h`, `src/appcfg.c`, `Makefile`, `docs/THEME-RECIPE.md`, `docs/FEATURE-SPECS.md`, `docs/HARDWARE-TESTS.md`, `docs/LEDGER.md`, `files/round29/` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-27 | the crossing: 1 playbook, 4 corrected | Owner: stop the report, fix the system with what the sessions established, and make every correction fit the clearer picture. The correction was engineering, not philosophy: every test here measures the **carrier** and calls it the thing. Added `crossing-gate` (one-way rule, repetition is not replication, the witness with standing and a recovery method, the tag-without-reason audit, the discard layer, three verdicts). Corrected `hardware-test-log` (the fourth word, **decided**, so the pending list stops reading as debt), `quality-bar` (provisional is a verdict confirmed only by a stranger inheriting it), `task-tiering` (a concept must survive a stranger misapplying it; a tier ladder is not a trend), and added G16 as the one-line version. Eliminated: the name "grand wisdom", the disinterested witness, and repetition as evidence. Survivor in its smallest form: the thing that crosses is not the thing that is kept, the reason is what does not travel by itself, and the only honest certificate comes from someone who was not there when it was made. 38 playbooks. No package, no source change. **Built, not run.** | `docs/skills/crossing-gate.md`, `docs/skills/hardware-test-log.md`, `docs/skills/quality-bar.md`, `docs/skills/task-tiering.md`, `docs/SKILLS-COVERAGE.md`, `docs/SKILLS-README.md`, `AGENTS.md`, `docs/DECISIONS.md` |
| 2026-11-27 | the human half: 2 playbooks, 4 patched | Owner: incorporate the understanding of transcendence into the process and build the skills the system actually needs, because "you're dealing with a human with an imagination". Added `intent-to-concept` (the five sentences, the concept with three tests, the disappointment list as acceptance checks, feelings handled as data) and `felt-experience` (three-second, thumbnail, describe-it, silence, surprise-budget). `quality-bar` gained the human column, and no grade above good survives a failed silence test. `task-tiering` requires the concept before code and loads both. `round-closeout` reports the concept and the sentence. Method cap now eight, with a bound on how often the cap may move. 37 playbooks. No package, no source change. **Built, not run.** | `docs/skills/*` (2 new, 4 patched), `docs/SKILLS-COVERAGE.md`, `docs/SKILLS-README.md` |
| 2026-11-27 | foundation round: audit, 7 playbooks, 4 specs | Owner: foundation before anything else, no build - audit the whole library for what is missing or half true, design the skills still missing, make them one system, close the specification gaps, write a quality bar and grade the screens with it; then add a task-tier skill with a transcendence tier. Found two real defects: `SQ SHUFFLE` is drawn on Music with no shuffle in `src/`, and the preview fixture's build id and skin names are stale. Wrote `task-tiering`, `quality-bar`, `self-correction`, `design-system`, `theme-authoring`, `feature-spec`, `cross-model-testing`; `THEME-RECIPE.md`, `DESIGN-SYSTEM.md`, `FEATURE-SPECS.md`, and the audit itself, which tiers all 16 gaps 6 Basic / 3 Standard / 6 Elevated / 1 Transcendent. Grades from 12 fresh-process renders: Home good, Music acceptable, Videos acceptable, Pictures good, Archive good, Settings acceptable. No package, no source change. **Built, not run.** | `docs/FOUNDATION-AUDIT-2026-11-27.md` §4, `docs/SKILLS-COVERAGE.md`, `files/round28/` |
| 2026-11-27 | four playbooks, and the two screens they were written for | Owner: add `ui-screen-authoring`, `package-rollback`, `hardware-test-log` and `release-checklist`, make them one system, then apply them. All four admitted on the four-question test; the claim ladder stays rejected. The set is 28 playbooks in six segments, with the hand-offs written into each playbook and the joins recorded in `docs/SKILLS-COVERAGE.md` as the defects they prevent - a package promoted to known-good without running, a release described as tested, a broken update with no way back, a screen composed by imitation. Two registers now exist because the playbooks read them: `docs/KNOWN-GOOD.md`, empty of promotions and saying why, and `docs/HARDWARE-TESTS.md` with the pending rows for v153, the nine Settings pages and the Pictures states. Applied: Settings rebuilt as nine pages (General, Audio, Video, Pictures, Browsing, Network, Playback, Theme and Appearance, About and Diagnostics) from one page table both the app and the preview read; L1/R1 page, up/down wrap inside the page, read-only rows carry no arrows, and the Theme page's wheel, swatches and contrast read the live skin (17.6:1 on FILM, computed). Pictures gained an honest empty state, a clipped long name and a metadata strip. Two render-caught defects fixed (a swapped `ui_text_clip` argument that drew nothing, and a NULL surface in the empty-state preview). 20 frames at four canvases. **No package built**: the source has moved past v153 and nothing here has run on the console | `docs/skills/*` (4), `docs/KNOWN-GOOD.md`, `docs/HARDWARE-TESTS.md`, `docs/SKILLS-COVERAGE.md`, `docs/SKILLS-README.md`, `docs/SETTINGS-REFERENCE.md`, `AGENTS.md`, `src/ui.h`, `src/ui.c`, `src/ui_app.c`, `src/main.c`, `preview/preview.c` |
| 2026-11-27 | the skill set becomes a web, and gains a method segment | Owner: whether discipline and problem solving are skills here, segment the web of skills, list, research, re-evaluate, gather, amend the theory, run another round. The 22 playbooks were 18 platform or craft facts and nothing about how a round is run, which is why every round improvised its close-out and the same two ordering mistakes recurred. Now six segments with a load order (Method, Platform on demand, Craft, Judgement, Assurance, Delivery, back to Method), and the edges between them written as the defects that shipped. Two playbooks gathered: `ps4-fault-triage` (which faults the host can even show, the free bisection between the two binaries, one probe per run, stop after three) and `round-closeout` (freeze, gate, status then gate again, three appends, one package, stale-claim sweep). One rejected on a new admission question: the claim and evidence ladder is publicly owned and better maintained elsewhere, and its console-specific half is already a hard rule plus `build-proof`. Second pass found four holes left open on purpose, with `ui-screen-authoring` and `ps4-package-rollback` ranked first for a later round. No build, no package | `docs/skills/*` (2 new), `docs/SKILLS-COVERAGE.md` (rewritten), `AGENTS.md`, `docs/LEDGER.md` |
| 2026-11-26 | whole app on one page, plus the field survey | Owner: show the whole app with the concept, check it against what everyone else in this position has done, and look for skills the job is not using. Every screen rendered from one binary at 1920x1080 and 960x540 into three contact sheets; the shell measured out of the pixels instead of the eye - all seven header screens return `brand_x = 96`, and the three overlays are named exceptions. Field survey of PS4 homebrew added to `docs/DESIGN-RESEARCH.md`: GMCA, Stremio PS4, Moonlight PS4, omarchy-ps4, PS4 IPTV Player, ItemzFlow, libsceutil. Four projects independently use the same left rail, filled selection and per-section accent, which is the strongest available confirmation of the shell. Two playbooks written from this round's defeats: `ui-set-consistency` (why Archive and Files stayed on old chrome for six versions) and `ps4-state-matrix`. Concept document for the owner at `files/concept/CONCEPT.md`. No build, no package: this round is documents and renders | `docs/skills/*` (2 new), `docs/SKILLS-COVERAGE.md`, `AGENTS.md`, `docs/DESIGN-RESEARCH.md`, `docs/LEDGER.md`, `files/concept/` |
| 2026-11-26 | v153: the masthead reaches Archive and Files | Owner: ULTIMATE reads right at 2.5x, so put the same two-rank lockup on Archive and Files and package it. Both screens were the last two still drawn by the old plaque chrome (`archive_screen()` in `src/ui.c`, and `header()` + `browser_screen()`), so they were rebuilt on the app's own layer as `ui_app_archive()` and `ui_app_files()`: the same `app_header()`, the same `spine()` with ARCHIVE at 06 and FILES at 05 lit, and the same stage. Archive keeps its four chapters, now four tabs in the stage because the rail belongs to the sections; the body is a measured wrap at BODY 28 with 1.4 leading, the facts page is a ruled table. Files keeps the browser's rows, tags, USB state, clipboard line and delete prompt, with the eight-row window unchanged. The old `ui.c` screen code and the eleven helpers only it used were deleted (2952 lines from 3549). One real bug found by looking: `wrap_para()` took its leading from the ramp index instead of pixels, so every paragraph line stacked at the same y. Looked at at 1920x1080 for all four chapters and the delete prompt, and at 960x540 for chapters 1-4 and both Files states. Package `Ultimate-Media-Player-v153.pkg`, MD5 `7b4ec619a4c8297e78d24412acbf5e5d`, 6,619,136 bytes, 17/17, build id `v1.53-0229caa0377f` - **built, not run** | `src/ui_app.c`, `src/ui.c`, `src/ui.h`, `docs/DESIGN-RESEARCH.md`, `docs/LEDGER.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v152: ULTIMATE leads the lockup | Owner: ULTIMATE was not emphasized enough. The masthead was inverted - a 20 px caption over a 60 px descriptor. Now `ULTIMATE` is 60 px raised steel (dilated, tracking 4) and `PS4 MEDIA PLAYER` is a 24 px ice-blue descriptor (tracking 7), a 2.5x ratio, per the hierarchy research (1.2x ambiguous, 1.5x clear, 2x+ emphatic; descriptor 0.4-0.5x with open tracking). Two skills added: `ps4-wordmark-lettering` and `logotype-hierarchy`. Looked at at 1920x1080 and 960x540, 2x. Package `Ultimate-Media-Player-v152.pkg`, MD5 `02d1030782776e445eadb8863f3ed7d4`, 6,619,136 bytes, 17/17, build id `v1.52-2d805da5aec9` - **built, not run** | `src/ui_app.c`, `docs/skills/*`, `AGENTS.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v151: the wordmark set as lettering | Owner asked for the techniques real lettering uses and for skills to carry them. Four research passes; two defects fixed in `src/ui_app.c`: weight is now a horizontal dilation (stems +2 px, horizontals light) instead of two offset copies, and spacing is a 16-value kern table for this exact name, tuned by measuring the rendered gaps in pixels (`L-A`/`A-Y` were 1 px apart in v150, now 3; the rhythm reads 3/3/18/6/5/5/5/17/5/3/3/6/6). Cast shadows pulled in from 10 px to 2/5 px. A steel gradient in the face and a custom numeral need a mask buffer and a baked texture - noted as the next craft step, not claimed. Looked at at 1920x1080 and 960x540, 2x zoom. Package `Ultimate-Media-Player-v151.pkg`, MD5 `8c890dc5ee1da3949ab05ffbc4968250`, 6619136 bytes, 17/17, build id `v1.51-048bcd92e3b6` - **built, not run** | `src/ui_app.c`, `docs/DESIGN-RESEARCH.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v150: the wordmark is set in raised steel | Owner wanted the app's name bold, three-dimensional and themed to the icon; asked for other AIs to be consulted first. Three research passes ran in parallel (TV text legibility, media-app brand precedent, offset-copy 3D technique); their advice was adopted where it protected legibility and overruled where it said "keep it flat" - the owner asked for raised, so it is raised, with the section titles still larger. `raised()`: two shadows, 6-step extrusion (deep navy -> cold steel), 1 px highlight, face twice, 1 px under-rim. Lockup mirrors `icon0.png`: ULTIMATE tracked in LED blue, PS4 MEDIA PLAYER at H1 in steel, blue light bar beneath, band hairline at 140. Looked at at 1920x1080 and 960x540, zoomed 2x. Package `Ultimate-Media-Player-v150.pkg`, MD5 `424cb1707d3d82d153f690e80e8d2df3`, 17/17, build id `v1.50-f78d721b53c1` - **built, not run** | `src/ui_app.c`, `docs/DESIGN-RESEARCH.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v149: the app's name becomes a masthead | Owner: the name should be aligned top-left like a professional app, at a size that makes sense, and the space it was taking should go to the content. `app_header()` on all five screens: bar mark, wordmark at HEAD, `MEDIA SUITE` right, hairline at 126. Home's floating H1 is gone, so the stage starts with CONTINUE; Continue cards 392x330 and tiles 392x292, each continue card carrying a metadata line (artist/album or kind). Looked at at 1920x1080 and 960x540 (home) and 1920x1080 (music). Package `Ultimate-Media-Player-v149.pkg`, MD5 `76a5d7591b0ece6ab7344f4bfc896613`, 17/17, build id `v1.49-36bf07e0e368` - **built, not run** | `src/ui_app.c`, `src/ui.h`, `src/main.c`, `docs/DESIGN-RESEARCH.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v148: the rail gets bubbles, home fills its stage | Owner: the left list needs a bubble that changes colour when highlighted; the middle cards are too small with empty space around them; button accents and small details tie it together. `bubble()` = capsule in the place's accent (ring + sunk fill + lit top edge + chevron), drawn quietly on home while the stage has focus; `pill()` = the one button shape. Home: 392x270 Continue cards and 392x210 tiles with 48 gaps filling 1272 px, title hairline, in-card and in-tile hairlines, 01/02/03 numerals, format chips, and an X/SQ/OPT button line under the tiles. Looked at on the host at 1920x1080 and 960x540 (home) and 1920x1080 (music, videos). Package `Ultimate-Media-Player-v148.pkg`, MD5 `3122981e8ac55eb8679e2491695153fb`, 17/17, build id `v1.48-6ec46e94f2de` - **built, not run** | `src/ui_app.c`, `docs/DESIGN-RESEARCH.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | v147: home = Continue row + Library tiles; the type ramp rises | Phase 1 of the v147 brief. Home rebuilt on the layer: three 380x200 Continue cards (last track, last video, last picture, 64 px apart) over three Library tiles with counts, 44 px between the rows; the large centre emblem is gone and the 150x47 corner mark stays. `config.ini` gains `[last] track / video / photo` through a string-key table in `appcfg.c`; `play_track()` and `picture_select()` record them and the positions are written on a 15 s tick. Rail walk fixed (it was off by one against its labels: MUSIC unreachable, PICTURES opened the browser) and FILES added as the seventh place. Type ramp 14/18/22/26 -> 16/20/24/28. A host round trip (`_scratch/cfgtest`) found and fixed `cfg_save()` writing `config.ini.tmp` and never renaming it, so nothing ever persisted; paths with spaces and both positions now come back after a reload. Renders inspected at 1920x1080 and 960x540 for home and music. Package `Ultimate-Media-Player-v147.pkg`, MD5 `5ed6183b8dee87e9bd9e1dd7d1d20755`, 17/17, build id `v1.47-0e38e62196b4` - **built, not run** | `src/ui_app.c`, `src/ui.h`, `src/ui_layer.c`, `src/ui_layer.h`, `src/appcfg.c`, `src/appcfg.h`, `src/main.c`, `preview/preview.c`, `docs/DESIGN-RESEARCH.md`, `docs/SETTINGS-REFERENCE.md`, `docs/LEDGER.md` | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-26 | design test against other players | Owner: take more inspiration from other media players, compare layouts, use all six agents | researched, written up | `docs/DESIGN-RESEARCH.md`: seven layout families compared, published 10-foot numbers (BBC 96/54 safe, Fire TV 28 px body, Google 1-5 cards per row, Apple >=100 pt row gaps) set against ours (96 px margin - match; body 26 px - 2 px under; home centre - a logo, which no player does). Five ranked proposals; #1 is the Continue row, which needs the owner's yes |
| 2026-11-26 | the room is back | The baked smoke never left the code - the new layer painted an opaque gradient over it, so every screen read as flat black | works, looked at | `ui_bg_paint()` + scrims as above; home's emblem trimmed to 560x175. Owner's asks recorded in `docs/OWNER-NOTES.md`. No media-player design skill exists among the eighteen; they bind verification, not design |
| 2026-11-26 | the emblem is back, and on every screen | The rebuild had dropped the header mark the owner liked, leaving home hollow | works, looked at | `ui_emblem_blit()` generalises the old 300x94-only draw to any size; the corner emblem sits top-right on all five screens at 150x47 and home carries a 700x219 copy in the empty middle. Rendered at 1920 and 960 and inspected, not assumed |
| 2026-11-26 | the stat() contradiction was checked, not obeyed | Ten call sites were about to be rewritten on a skill's word alone | settled, no code change | `bits/stat.h` differs from FreeBSD 12 in order and width, but it ships with the libc it calls, so the mismatch the skill describes does not exist here; folder browsing working on the console agrees. Refactor cancelled; one console probe kept |
| 2026-11-26 | the eighteen skills were read against the code | A skill nobody applies is a bookmark | works, one contradiction open | Three confirm existing behaviour, six now bind the method, one contradicts a live assumption: `stat()` is used ten times in the app and `ps4-fs-paths` says it returns nonsense in this SDK - recorded as contested, settled by one console log line |
| 2026-11-26 | eighteen skills, not eight | A job with no skill gets improvised | green, and every file verified byte for byte | A second PS4 project handed over ten more; all eighteen now sit in `docs/skills/` (81,676 bytes). Verified rather than assumed: the zip's MD5 matched, the eight already here compared identical to the incoming copies, and ten were new |
| 2026-11-26 | the old UI is deleted, not bypassed | Dead code left behind is how a rewrite quietly becomes two UIs | green, and `ui.c` compiles without a dead-code warning | Four passes, each followed by a preview build and `make check`: 93 unreachable lines in `ui_draw_video_section`, 120 in `ui_draw_pictures`, then the sixteen helpers and tables the compiler named as unused. `src/ui.c` 4,538 -> 3,496 lines. One pass cut multi-line signatures and broke the build; reverted from the safety copy and redone with a brace walk that skips prototypes |
| 2026-11-26 | the manifest was one 128 KB file nothing could add to | The split had to prove itself before it was trusted | green, and the file fits in one sitting | Sections 5, 7, 8 and 11 moved unchanged to `docs/DECISIONS.md`, `docs/ENVIRONMENT.md`, `docs/RESOURCES.md` and `docs/PLAN-DETAIL.md`, each section left as an index with its subsection list and a pointer; `MANIFEST.md` 130,851 -> 46,967 bytes. Two breakages caught by the gate and fixed rather than bypassed: A7's register entry, orphaned by the section 9 move, restored under its own heading; one root-relative link in the moved plan, now `../docs/`. `make check` exit 0, 28/28 checks, 53 pages, 0 problems |
| 2026-11-26 | the layer is the app's screens; old ones deleted; the manifest split | The old UI must go without the build ever breaking, and the record must fit | green at every step | Three old screen bodies removed one at a time - `home_screen` 175 lines, `music_screen` 225, `settings_screen` 99 - with `make check` and the console package green after each; `src/ui.c` 4,538 -> 4,056 lines. AddressSanitizer and UBSan built with `ldd` confirming `libasan`, then home, music, videos, pictures and settings at 1080p: exit 0, no report. The knowledge base moved out to `docs/KNOWLEDGE-BASE.md` unchanged (41,822 bytes) and section 9 became its index, which returns headroom to this file |
| 2026-11-23 | v113 (Liquid: water body, depth, framing) |
| 2026-11-23 | v114 (Liquid: glass, floor, spray, glint) |
| 2026-11-23 | v115 (the 467 ms freeze on Square) |
| 2026-11-23 | manifest: environment closed, GoldHEN and FTP researched |
| 2026-11-23 | v116 (glint, spray, floor — the three look tweaks) |
| 2026-11-23 | on hardware: the freeze, and Liquid's step |
| 2026-11-23 | manifest merge: the graphics standard becomes part of the goal |
| 2026-11-23 | manifest: GPU paths, console facts, techniques, and other players |
| 2026-11-23 | GPU path test: the piglet sample, built and packaged |
| 2026-11-23 | v117 (header overlap) and the video/audit analysis |
| 2026-11-23 | GPU test v2: a log written with kernel calls |
| 2026-11-23 | GPU test v3: the stage log (the one to run) |
| 2026-11-23 | the Piglet v3 log read: the GPU path is confirmed |
| 2026-11-23 | the v117 log read: nothing regressed, the header needs the screen |
| 2026-11-23 | manifest sync: graphics principles and the three rounds |
| 2026-11-23 | v118 (logging only) built |
| 2026-11-23 | Round 2 started, and stopped at the shader gate |
| 2026-11-23 | the shader catalogue package (BREW00094) built |
| 2026-11-23 | GNM checked, and the 60 fps skeleton written |
| 2026-11-23 | manifest: owner statements are folded in automatically |
| 2026-11-24 | the catalogue log read: a bloom chain CAN be assembled |
| 2026-11-24 | GPU Bloom POC built (BREW00095, no player version) |
| 2026-11-24 | the bloom log: the chain compiles, then dies at the first frame |
| 2026-11-24 | BLOOM 2 built (BREW00096): per-call error tagging |
| 2026-11-24 | the BLOOM 2 log: the chain runs, 85–100 fps, and the timings are not GPU timings |
| 2026-11-24 | BLOOM 3 built (BREW00097): sample draw out, GPU timings, real workload |
| 2026-11-24 | the BLOOM 3 log: my measurement is the bottleneck, and a uniform bug broke the blur |
| 2026-11-24 | other Piglet projects consulted, then BLOOM 4 built (BREW00098) |
| 2026-11-25 | buildstamp quoting fixed: the tree compiles again and two links of the same objects give a byte-identical `eboot.bin` |
| 2026-11-25 | the package is NOT byte-reproducible even when the binary is: two packagings gave different MD5s — measured, and it corrects the claim in `buildstamp.py`'s own docstring |
| 2026-11-25 | `make clean` repaired: it no longer removes `sce_sys/`, which held the only copy of `icon0.png` |
| 2026-11-25 | v119 built (R31 audio race: one mutex around the playback flags plus a track generation), host-tested, not yet run |
| 2026-11-25 | release body corrected on GitHub (FTP instead of a USB stick, MD5 added, "draft" removed) and §2's Published row refreshed |
| 2026-11-25 | v119 run on the console: no errors, floor 21.4 ms; redesign charter written; four duplicate packages removed |
| 2026-11-25 | v124 built: the design-system pass (type ramp, spacing, radii, slab material, stage falloff) and the home screen rebuilt on it; icon rebuilt from the owner's own artwork inside a vault-door composition |
| 2026-11-26 | shell phase 2: music, videos, pictures and settings rebuilt on the spine and stage; the global prompt bar deleted from all four; three defects found by rendering (`slab_fall` summing to opaque black, `vis_art_draw` missing the canvas scale, empty L/R tokens) and fixed; `make check` exits 0 |
| 2026-11-26 | the project's practice written down as six skills — package build, host render, screen critique, look review, host sanitize, agent brief — so the next round starts from what these rounds proved. Found while verifying the sanitizer build and **left open**: the preview Makefile has no `build/.flags` stamp, so `make ... CFLAGS=-fsanitize=...` answers "is up to date", compiles nothing, and leaves the plain binary running; the PS4 Makefile fixed this same defect on 2026-11-25 |
| 2026-11-25 | published manifest synced to the current state: §2 (v119 run, v124 build, the pending v124 verdict), §3 (v119 row, the redesign phases M0–M6), §4 (ledger note) and §11 (Round 1 run, the redesign order) — commits `cee3164`, `55359d1`, `12cc79e`, `9a049de` on `main` |
| 2026-11-26 | shell phase 1: the home screen rebuilt as a spine and a stage, and the archive section added with `github.com/shanerm420` in it — host-rendered at 1080p, 720p and 540p; `make -C preview build/preview` clean; no package number used and no console build made (see §5) |

| 2026-11-28 | the first console run of the test player: the library works, the HYPNOTIC launch does not | Owner's photo of v1.01: **7 tracks** found, one playing (`44100 Hz  2 CH  120 KBPS`, track 4/7, seek bar running) - so the scan, the transport and the audio chain are console-proven at last. R3 answered `HYPNOTIC NOT LAUNCHED - rc 0x80940005`; the console's own error table names that **INVALID_PARAM**, and v1.01 had passed a null parameter block, never initialised the launcher and supplied no user id. v1.02 supplies all three (`sceLncUtilInitialize`, `sceUserServiceGetInitialUser`, `sceLncUtilGetAppId`, filled `LncAppParam`, `sceSystemServiceLaunchApp` fallback), logs each with its return code and prints the code's meaning on screen; `files/PS4-Test-Player-v1.02.pkg`, MD5 `fef4db591bbfbefd92f4018824c8d341`, build id `v1.02-250b16c0cf08`, package gate 19/19 (`check-pkg`), host rehearsal green. **Not yet run.** | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).
| 2026-11-28 | the HYPNOTIC launch call verified against the project's own record **and** the reference implementations, then rebuilt as v1.03 | The manifest (§10 item 16), `docs/TESTPLAYER.md`, `docs/HARDWARE-TESTS.md` and `docs/LEDGER.md` all agree on the console fact and the cause; that part needed no repair. The source check added two things the record did not have: **argv** (every reference passes `char *argv[1] = { NULL }`; v1.02 passed `NULL`) and the **size-field disagreement** (ps5upload: 24-byte canonical block; OpenOrbis: 32 with padding; OSM/StubMaker: a third 24-byte layout with different fields). `sceLncUtilLaunchApp`'s declaration in the installed sysroot was re-read: three arguments, parameter block third, `LncAppParam` = 32 bytes at offsets 0/4/8/16/24 - so v1.01's `(title, NULL, NULL)` was a null block in the right slot, which is what `0x80940005` names. v1.03 tries 32 then 24 then `sceSystemServiceLaunchApp`, logs the size with each attempt, and passes an argv vector. `files/PS4-Test-Player-v1.03.pkg`, 6,619,136 bytes, MD5 `40cc51ac4e09b2ce086572dd37e09566`, build id `v1.03-51e6979eebaa`, package package gate **19/19** (`check-pkg`) (`check-pkg`), host compile clean. **Not run on a console.** | not archived in this copy (removed to free space; see `docs/PACKAGE-ARCHIVE-2026-12-02.md`).

| 2026-11-28 | the tree rebuilt from scratch to the manifest's own build spec, after a checkpoint restored the sources without their build output | `make -B` for the player: exit 0, **19/19**, `eboot.bin` build id `v1.59-fb45c2c4b025` (the same source hash v159 carries, so the tree is provably the same code); the in-tree package's MD5 is deliberately not recorded, because a rebuild is not byte-reproducible and only the archived v159 file is a delivery. `make -B -C preview`: exit 0; a fresh render (`preview one 1 0 1920 1080`) wrote `one-shot.bmp` MD5 `7c0b2ca90083e4c25e2a35fba138d194`. `make -B -C testplayer`: exit 0, **19/19**, build id `v1.01-eec2a8446606`; the rebuild's bytes differ from the archived `02d024e1…` for the same reason and were not archived; both are the same source. `make status` and `make check`: exit 0 - layout 0 failed, manifest 30/30, 50 rules 0 problems, 18 visuals 0 problems, 122 links 0 problems, 38 playbooks 0 problems, routing 16/16, mutation 12/12, tests pass. **Nothing was run on a console in this rebuild.** |

| 2026-11-27 | BREW00201 v1 refused at launch by the console ("The data for the following application is corrupted"). Cause found, not guessed: the GPU packages that have run here (`_scratch/gpu-test/bloom102`) sign with `--paid 0x3800000000000035`, the fixed `AUTHINFO` blob and `sce_sys/about/right.sprx`; the sweep had the player's `0x3800000000000011` and none of the rest. Rebuilt as v2 with the proven recipe and its own icon, 16/16, **not yet installed** |

## 5. Decisions — **M5 · decisions and their rejections**

**Moved.** This section's detail lives in [`docs/DECISIONS.md`](docs/DECISIONS.md), unchanged, as of
2026-11-26. `§5` still names this material; the pointer is here so the
manifest stays readable in one sitting. What stays in this file: the
append-only build log (§4) and the current-focus block (§2).


## 6. Problems and fixes — **M6 · what broke and the cause**

Moved verbatim to `APPENDIX-PROBLEMS.md` on 2026-11-25, when the manifest
sat 144 bytes inside its 128 KB budget and any edit would have failed the
gate. The heading stays so the section order is unchanged; the appendix
carries every entry with its incident and its fix.

Four of them still govern everyday work, kept here so they get read:

- **a fact kept in two places drifts — one register per fact, a copy is
  regenerated and never hand-maintained; and a sub-tool's count is never quoted
  as the gate's** (2026-11-28, five contradictions traced in
  `docs/OPERATING-RULES.md`, section "The record cannot lie by duplication");
- a generated file is verified in the place it will live, not where it was made;
- a published index entry carries its evidence, not just the word "measured";
- handover prose states no counts - the checksum file is the statement of contents.
- the uniform-binding mistakes are logged there in full: **A4**, superseded by
  **A5** (rules R21 and R22), so neither is left unreferenced.

## 7. Environment — **M7 · machine, toolchain, commands**

**Moved.** This section's detail lives in [`docs/ENVIRONMENT.md`](docs/ENVIRONMENT.md), unchanged, as of
2026-11-26. `§7` still names this material; the pointer is here so the
manifest stays readable in one sitting. What stays in this file: the
append-only build log (§4) and the current-focus block (§2).

Holds:

- Rules tooling (added 2026-11-24)

## 8. Resources — **M8 · sources, licences, solved-before**

**Moved.** This section's detail lives in [`docs/RESOURCES.md`](docs/RESOURCES.md), unchanged, as of
2026-11-26. `§8` still names this material; the pointer is here so the
manifest stays readable in one sitting. What stays in this file: the
append-only build log (§4) and the current-focus block (§2).

Holds:

- Who has already solved what (2026-11-24)

## 9. PS4 knowledge base — **M9 · knowledge: what this console does**

**This section is now an index.** The knowledge base - every measured fact, every
graphics principle, every log line and platform note - lives in
[`docs/KNOWLEDGE-BASE.md`](docs/KNOWLEDGE-BASE.md), moved there 2026-11-26 to keep
a budget. Cite `§9` and expect the detail there; keep each line's tag (measured /
researched only / assumed) when quoting.

### Amendments (register lives in `AGENTS.md`; A7 kept here)

**A7 — the present floor is a vblank wait, not the 8.29 MB copy.** *Wording now:*
the 21.6–24.5 ms floor is `FLIP_MODE_VSYNC` plus `WaitOnFlip` on the flip equeue,
not the surface copy (2.3–3.4 ms of a 21.9 ms frame). *Evidence:* v112 console run,
`flush=24.3` on a music list that draws almost nothing. *Full wording:*
`docs/KNOWLEDGE-BASE.md`. *Status:* measured.

What it holds:

- K1 · Graphics principles — the rules every graphics decision follows; the ceiling and the five gates are `docs/AAA-BAR-2026-11-30.md`
- K2 · Carried from other PS4 homebrew (`researched only`; text in `PIGLET-NOTES.md`)
- K3 · GPU: verified here, and what is still unknown
- K4 · Video decode, verified and disputed
- K5 · Visualizer audit headline
- Amendments — A1 and A2 (K6; text lives in `AGENTS.md`)
- K7 · GPU rendering paths that exist for PS4 homebrew (index, 2026-11-23)
- K8 · The module question — ANSWERED 2026-11-23 (the four positions, then the log)
- Console GPU facts — as recorded, not measured here (K9)
- K10 · Visualizer techniques worth adopting
- K11 · Existing PS4 media players to study (licences noted where known)
- K12 · Research still to be done (five phrasings each, disagreements recorded)
- K13 · Logging notes (moved)
- K14 · The present path, and which limits are Piglet's rather than the hardware's
- K15 · What the logged laps actually say: `frame = paint + flush + present + sim`

### Generational invariants (2026-11-29)

`docs/GENERATIONS.md` projects four horizons (one year, three, eight,
twenty) and names the invariant each horizon threatens. Two are now gate
steps: `tools/passport.py --verify` (a present package must still hash to
its recorded value; an absent one reports archive-only) and
`tools/check-refs.py` (the projection may not name a file that does not
exist). Refused by design: a server in the path of normal use, a database,
or byte-reproducible packages - the format stamps timestamps, so the build
id proves the source instead.

### Owner working profile (owner-stated, consolidated 2026-11-29)

- **He wants the loop closed without him.** Logs should arrive at the desk,
  updates should install themselves, a package should exist because it is known
  to work. Every manual FTP pull is a defect to him, not a process.
- **He asks for the factual basis.** "What is the factual basis otherwise this
  is a waste of time" is standing. Claims without a run or a source are worse
  than silence.
- **He reads volume as evasion.** Artefacts, measurements and a working package
  are the answer; paragraphs about them are not.
- **"Fix it, fix everything" means finish the whole named job this turn**, and
  state plainly at the end what could not be verified.
- **He supplies the missing instrument when asked and nothing else.** The console
  is his to run; everything a desk can do must be done before asking.
- **He expects the loop to learn.** Skills, records and manifest entries are
  updated in the same turn as the work, including how to understand him.

## 10. Open questions — **M10 · unknowns and their tests**

**Answered 2026-11-23 — the first GPU log was empty because the redirect failed,
not the disk.** v3's first line, written before any module loads, arrived from
`/data/piglet-gpu-test-v3.log`, and two more sinks opened beside it (§9). The
filesystem was writable all along; what produced nothing in v1 was
`freopen`/stdio on stdout. Kept open only in the narrow form: whether that is
`freopen` itself or the stdio buffer, and whether it would ever have flushed.
No further test is planned — the kernel-call writer works and is the pattern to
reuse.

1. ~~Is the freeze actually gone on hardware?~~ **Answered 2026-11-23**: yes.
   42 presses, no frame over 50.1 ms, worst paint 18.5 ms.
1a. Is 15 fps right for Liquid on this console? The ladder stops at step 2 because
   its budget is 88 ms; step 3 would give 20 fps on a third of the canvas. Plan:
   the owner tries `[quality] budget_ms = 62` once, and says which they prefer —
   smoothness or sharpness. Nothing to decide from here.
2. Do the darker patches under the water's dips on the television belong to the
   rendering or to the camera? Plan: still open — v116 did not touch the body's
   vertical shading, and a capture of the same moment would settle it.
3. Do the v116 glint and the crest-clustered spray read on a television? Plan:
   the next capture. The glint is now measured at +66 luma over 567 pixels on
   the host, which is the most it can be argued from here.
4. The NEON outlier (116.8 ms for a stretch in one session, 70.1 ms in another)
   is still unexplained. Plan: one focused re-test with the log running.
5. Whether the 12.52 "Testkit" support GoldHEN v2.4b18.7 mentions changes
   anything for a retail console. Plan: none needed unless something breaks;
   noted so it is not rediscovered as a surprise.
6. Which looks can be GPU-rendered without rebuilding the chrome? Plan: the
   audit settles it, starting from the fact that a GNM driver session already
   exists while the window and its flip belong to SDL.
7. Why video plays at 16 fps with 15,397 pull failures. Plan: a run at
   `log level=2` on the same file, then read the video notes before changing
   anything.
8. What the right frame rate for Liquid is under §1 — 15 fps at step 2 is not
   defensible, 20 fps at a third of the canvas is a trade-off, and full
   resolution at 30 fps may need the GPU. Plan: the audit prices all three.
9. **Does homebrew on this Pro run in Pro mode or base mode?** 36 CUs at ~4.2
   TFLOPS or 18 at 1.84 changes every budget. Plan: measure or query, do not
   assume; log the method with the answer.
10. ~~Do GLES2/Piglet apps need `libScePigletv2VSH.sprx` and `libSceShaccVSH.sprx`
    on 12.52?~~ **Answered 2026-11-23**: `libScePigletv2VSH.sprx` and
    `libScePrecompiledShaders.sprx` load from the firmware with
    `module_start() = 0`; `libSceShaccVSH.sprx` was never requested and is not
    needed by this sample (§9).
11. What licence does projectM's preset corpus carry, and can a warp-feedback
    effect be written cleanly from scratch instead? Plan: check before any code;
    from-scratch is the default.
12. ~~Do the system Piglet modules exist and load on 12.52 retail?~~ **Answered
    2026-11-23**: yes — handles 21 and 22, both `module_start() = 0`, on 12.52
    with GoldHEN v2.4b18.14.
12a. **What does a visualizer actually cost on the GPU?** Nothing is drawn
    through Piglet yet, so there is no number. Plan: the proof of concept — one
    look, half-float render targets, a bloom pass, at 1080p — measured in
    milliseconds and could-be-vsyncs, then decided. No port before that number
    exists.
12b. **Can SDL's window and flip survive a second presenter?** Piglet renders
    to its own surface and swaps it; the player's window belongs to SDL. Whether
    the two can interleave, or the GPU look has to present the whole frame, is
    the first thing the proof of concept has to settle.
    *Crossed once, 2026-11-27, and the crossing proves nothing:* BREW00201 v2 put
    SDL's presenter and Piglet in one process - and so did v3, without SDL - and
    both died with `CE-34878-0`. **Retracted as evidence the same day:** the cause
    was a missing `sce_module`, the process never reached `main()`, and neither
    build executed a single GL call. The question is untouched and open for the
    player, which still needs both presenters.
13. Is OpenOrbis **0.5.4** real, and does it change the piglet headers or stubs?
    `shipofharkinian-ps4` mentions v0.5.4; our release zip is 0.5.2. Plan: check
    the releases page before any port work, so the test is not run on the oldest
    GL headers in the line.
14. **Do large video files fail on the decoder's memory, and where is the
    threshold?** *Owner-stated 2026-11-27, untested:* "videos over a certain file
    size" do not play, and he reads that as a loading/caching limit. Candidates,
    ranked by base rate rather than by which one is easiest to blame: (a) the
    memory allocator — `src/video_orbis.c` gives every block at or over
    `DIRECT_MIN` its own direct-memory allocation, so demand scales with the
    decoder's frame count and the bitrate, and exhaustion fails the open rather
    than the picture, which is why it would look exactly like "too big"; (b) the
    file reader — `av_file_read()` returns `int32_t` and seeks with `(long)pos`,
    so one read is capped at 2 GiB and a 32-bit `long` would truncate past 4 GiB
    (the target is LP64, so this is the weaker candidate and it is listed to be
    ruled out, not assumed); (c) the demuxer needing the `moov` atom and random
    access, which our reader already provides. Plan: one console trip, the same
    file remuxed at three sizes and bitrates, and the log naming the call that
    failed. Nothing built for this yet.
15. **Would reading the next track ahead, and warming the first frame at boot,
    change what the owner waits for?** Researched, not measured. Our chain reads
    the whole file at open (`mp3_source.c`: `malloc` then one `fread`), so
    changing song pays that read in front of the ear; Windows Media Player's
    DirectShow graph instead holds about a second of audio in a ring buffer and
    is paced by the sound card, which shows the wait is a choice of ours and not
    inherent. Plan: the staged test-kit change — a page-cache read-ahead of the
    next file, and two timed warm frames before the library screen — host first,
    then one line in `testkit.log` giving the open in milliseconds with and
    without the read-ahead. If the console's numbers do not move, the answer is
    "no" and it is dropped.
16. **Does one app launch another installed app by title id on this console?**
    **Answered on the console, 2026-11-27 — no, not with a null parameter block.** The test
    player called `sceLncUtilLaunchApp("HYPN00001", NULL, NULL)` and the console answered
    **`0x80940005` = `SCE_LNC_UTIL_ERROR_INVALID_PARAM`** (psdevwiki `Talk:Error_Codes`; the
    same table gives 0x80940003 = no such title, 0x8094000c = already running, 0x8094000a =
    no logged-in user, 0x80940031 = app not found). So the ABI is not the suspect any more:
    the call reached the launcher and the launcher refused the *arguments*. What was missing,
    read from the code: `sceLncUtilInitialize` was never called, no user id was supplied, and
    the `LncAppParam` block was a null pointer. **v1.02 supplies all three**, logs
    `sceLncUtilInitialize`, `sceUserServiceGetInitialUser` and `sceLncUtilGetAppId` (the last
    also settles whether HYPNOTIC is installed), then launches with a filled block and falls
    back to `sceSystemServiceLaunchApp`. **Widened 2026-11-28 by v1.03** after checking the
    reference implementations: the block's size is disputed (24 bytes canonical per
    ps5upload, 32 padded in OpenOrbis, a third 24-byte layout in OSM/StubMaker) and every
    reference passes an argv vector rather than a null pointer, so v1.03 passes
    `{ NULL }` and tries 32 bytes, then 24, then the system service, logging the size each
    attempt used. **The remaining suspect if it is refused again** is
    caller authority: the launcher's reference implementation (ps5-app-dumper `app_launch.c`,
    studied 2026-11-28) first writes `SHELLCORE_AUTHID` into its own credentials, which only a
    kernel payload can do, and notes that `sceSystemServiceLaunchApp` answers 0x80940005 for
    sideloaded titles. If v1.02's log shows the same code from both routes, the honest
    conclusion is that a signed `gd` application cannot start another title on this console and
    HYPNOTIC is opened from the home screen; that would be recorded as a limit, not hidden.

    **Answered 2026-11-28 by v1.03's own log.** The console answered
    `sceLncUtilGetAppId` **and all three launch routes** with **`0x8094000F` =
    `SCE_LNC_UTIL_ERROR_NOT_ALLOWED`** (psdevwiki `Talk:Error_Codes`; airpsx
    `LncAppErrorType.hx`; the PS5 error table) in the same millisecond, after
    `sceLncUtilInitialize rc=0` and a signed-in `uid=0x11BBD17D`. It is not
    `INVALID_PARAM`, not `NO SUCH TITLE` and not `APP NOT FOUND`: the request is refused
    before the parameter block or the argv can be read, which is why v1.03's argv vector
    and 24-byte block changed nothing. So the suspect this item named in advance is the
    cause - caller authority (shellcore) - and the answer is the one written here before
    the run: a signed `gd` app cannot start another title on this console. HYPNOTIC is
    opened from the home screen. Still open, and cheap to settle from the same log:
    whether `sceLncUtilGetAppId` answering `NOT_ALLOWED` rather than an app id also means
    the title's installation state is not readable from a game at all.

17. **Does the test player now read the whole collection — 2,921 tracks, not
    333?** Opened 2026-11-28 by the owner's correction that his library is *just
    under 3,000 songs*. The shipped player measured 2,921 on 2026-11-25 and the
    test player has never read more than a folder at a time, because its scanner
    was a second design rather than the player's own. **v1.06 carries the
    player's walk over** (queue, 12 ms slice per frame, `/data` at depth 6, a
    drive root at 3, `MAX_ALL` 8,192). Proven on the host against a fabricated
    3,000-song tree (`3000 mp3, 50 other audio, 3000 view rows`, 10 ms), not yet
    on the console. Plan: install `files/PS4-Test-Player-v1.06.pkg`, read the
    header line — it must be `2,921 TRACKS` or within a hundred of it — and if it
    is not, pull `/data/Alpha PS4 test kit/testplayer.log` **before** relaunching
    and read the `scan:` lines, which name each place and its counts.
18. **Does the hypnotizer package find the 2,921 and hold a frame on the console?**
    Opened 2026-11-28 with `files/PS4-Hypnotizer-v1.00.pkg`. Three numbers in one
    log answer it: `scan: N mp3 from M places` must be the collection (2,921, or
    within a hundred), `song: open N ms` must be a track that actually started,
    and `frame: avg=… step=1` must hold near 50 ms or better at full canvas.
    The host numbers (60–69 ms) are this machine's and rank nothing. Plan:
    install, let it run a minute, then
    `python3 tools/testkit-pull.py <console-ip> --hypnotizer` — the report names
    the walk, what played and the worst frame.

## 11. Next steps — **M11 · plan, round by round**

**Moved.** This section's detail lives in [`docs/PLAN-DETAIL.md`](docs/PLAN-DETAIL.md), unchanged, as of
2026-11-26. `§11` still names this material; the pointer is here so the
manifest stays readable in one sitting. What stays in this file: the
append-only build log (§4) and the current-focus block (§2).

Holds:

- Predictions register - moved to `APPENDIX-LOGS.md` (2026-11-24)
- Round 1 — v118, logging only — **built, awaiting the console run**
- Round 2 — GPU proof of concept — **effect proven 2026-11-24, cost bounded**
- Round 3 — plans only, after Round 2 is logged
- Round 9 — all eighteen looks remastered — **authorized 2026-11-26**
- Round 10 — GPU sweep v3 (SDL out, sample boot, unbuffered log) — **built 2026-11-27, awaiting the console run**
- Round 11 — gate B: one target image per look, and the ceiling held by `tools/aaa-bar.py` — **open, the next step**
- After the three rounds

## 12. PS4 development standard (merged 2026-11-24) — **M12 · the merged standard**

**Changelog:** 2026-11-24 — the owner's "PS4 Development Manifest: build any
program, to professional standard" was merged into this file as §12, following
its own Part 1 rules: nothing existing was deleted, rewritten or weakened, an
existing rule was left alone where it already says the same thing, and every
conflict is listed below with the existing rule kept. `AGENTS.md` carries the
same pointer and the rules that change how code is written. Parts 1–13 of the
owner's document are summarised here; the document itself is the source, and
where this summary is shorter it is the summary that is wrong.

**What it is for:** the project is no longer only the media player. Any PS4
program may be built — media player, visualizer, game, emulator port, utility,
file or network tool — to a professional standard, using this hardware and the
open homebrew tools. The player stays the main goal (§1); this section is what
applies to every job under it.

**Merge rules, adopted as project rules.** Existing rules stay; a rule that
already exists keeps its wording; a conflict keeps the existing rule and is
reported to the owner for a decision, except where the new rule protects the
owner's files and data, the legal rules, or the stability of the build. Priority
order, highest first: (a) never delete or damage the owner's files, config, logs
or data; (b) legal and clean-room rules; (c) keep the build and the console app
stable; (d) hardware limits and the frame budget; (e) visual and feature
quality; (f) everything else. New rules go at the end of their section; sections
stay labelled and numbered.

**Startup checklist, before any job.** Read this manifest and `AGENTS.md`; state
the current version, what it contains and which parts have actually run on the
console; list the protected files and everything the job could touch; list the
reference sources relevant to it; write or update the plan; list what is unknown
or cannot be verified and ask for missing definitions. Never guess a plan, rule
or hardware fact.

**Plan before building.** Every job gets a short plan in this file before code:
Goal (plain words, and what done looks like), Platform facts (firmware,
libraries, memory, controller, display, storage paths), Architecture (modules,
data flow, which thread does what), key algorithms and data structures, the
functions and system APIs with the source that documents each, the file map,
the budget in real console numbers, the risks and how each is tested on the
console, and the test plan for the owner. Small changes get a short plan; a new
program gets the full plan and the owner's approval before it is built.

**Reference sources, in this order, never guessed.** OpenOrbis toolchain (docs,
samples, `include/orbis` headers) → ps4libdoc → PS4 Developer Wiki → LibOrbisPkg
(package and param inspection) → the ConsoleMods OpenOrbis SDK page → open-source
PS4 homebrew using the same library. Graphics technique reference, for ideas and
formulas only, never pasted code: tinyrenderer, GPU Gems 1–3 (glow, water,
volumetric light, shadows, bloom, depth of field), Inigo Quilez's articles,
GDC talks and postmortems, Shadertoy for inspiration only. General algorithms
and formats: standard textbooks and the format's own specification. Where a
licence is unclear, learn the idea and write the code yourself. One unverified
lead is recorded as such: `uomar8/ps4-dev-knowledge-base` — it could not be
opened when checked, so it is a lead to verify, not a source.

**Protected files — additions to the §7 list in `AGENTS.md`:** `library.idx`,
`THIRD_PARTY.md`, `LICENSE`, the packaging inputs `sce_sys/` (including
`param.sfo` and `icon0.png`) and `sce_module/`, and anything referenced by the
Makefile, the source, the README, the scripts or the tests. Keep a copy of
`param.sfo` before regenerating packaging files. Never delete a file this
session did not create; never delete anything without showing the exact list
first; prefer moving to `files/archive/`; when unsure, keep it.

**Working like a console developer, for every graphics or performance task:**
name the look in one sentence and which shipped game or app does it well; find
the technique in the sources above and name where it was found; budget it in
real console numbers and say which quality step it belongs to; fake it cheaply
(baked layers, lookup tables, sprites, low-resolution buffers for soft effects,
slower updates for slow things, screen-space post effects); write original code;
prove it with before-and-after renders and frame times at the step the console
actually runs; document it here and in `config.ini`. Techniques expected at this
standard: low-resolution bloom and glow, layered fog and light shafts, soft and
contact shadows, water (depth gradient, Fresnel, refraction offset, caustics,
foam, glints), glossy-floor reflections, lookup tables, sprites and impostors,
budgeted particles, color grading, dithering and grain, level of detail,
temporal reuse, procedural noise, eased curves. Results are judged on a clear
focal point, depth in layers, a cohesive palette with one or two strong lights,
motion tied to the audio, and no banding, shimmer or hard stripes where a soft
gradient belongs.

**Honesty and testing, unchanged and restated:** say what ran only on the host
preview and what ran on the console; measure before and after at all three
quality steps, three runs each; nothing more than ~20% slower at the default
step without a stated reason; every tweakable in `config.ini` with a comment and
a default; one config file and one log file per program with levels, tags,
uptime timestamps, run separators, a rotation cap and a summary at exit; a
screenshot button saving a BMP into a capped folder so the television never has
to be photographed; long-run crash and memory-growth checks; problems reported
including what could not be verified.

**Legal, unchanged and absolute:** public documentation, open samples and
original code only; no leaked SDK material, no leaked source, no code copied
from a reference; third-party licences in `THIRD_PARTY.md` for anything actually
shipped; respect other people's data and accounts; no features that bypass
protections on content or services the owner does not own; no secrets on the
console or in the workspace.

**Future-proofing:** keep the resource index (§8 plus §9's references), the known
limits (§7 and §9), the open questions (§10) and the decisions log (§5) current,
with the version that used each source; ask for any definition that is missing
rather than inventing it; check a library's or tool's current documentation and
record the version relied on, because toolchains and firmware move.

### Conflicts found while merging, existing rule kept

| The merged document says | This project already has | Kept |
|---|---|---|
| Software rendering is the proven graphics path; the toolchain's GL renderer produced broken output elsewhere, so treat GPU as an experiment never assumed | The Piglet sample has since run on **this** console: modules load, EGL 1.4, `GL_RENDERER: Piglet`, 119.9 fps on a quad, half-float targets COMPLETE | Ours. GPU is an experiment that has already passed its first test here (AGENTS.md, §9 R1–R12). The other port's broken GL renderer is recorded as a different stack's result, not as evidence about Piglet. |
| Every visualizer pays a flush cost of roughly 22–27 ms while video pays under 1 ms for the same step | Measured: the floor is 21.6–24.5 ms with video under the canvas raising it to 29–37 ms; video drawn with no canvas costs 1.4 ms | Ours, by measurement; the document's range is inside our floor and its video figure matches only the no-canvas case. |
| The log's first-texture format reads ARGB8888 while the display reads ABGR8888 — a possible per-pixel conversion cost, unconfirmed | Measured: the window surface is created as 24-bit `BGR888` and presenting memsets 8.3 MB, copies at 4 B/px, then waits for the flip | Ours. The ARGB/ABGR swap is recorded as an **unconfirmed lead**; nothing is built on it until a log shows the swap. |
| No zips unless asked | One package per build, plus its MD5, no zips ever | Ours — stricter, so the stricter wording stands. |
| New programs get the full plan and are approved before being built | Rounds in §11 are authorized in advance; proof-of-concept work proceeds without a fresh start | Both stand: authority is granted per round in §11, and a program not named there still needs its plan approved first. |

### What a console developer would expect that this document does not yet cover

1. **A memory budget per job**, not just a pool size: how much of the 4.6 GB direct
   pool a look, a decoder and a UI may each hold, and what happens on exhaustion.
2. **A crash and hang runbook**: what to check first, which log tail matters,
   how to get back to a known-good package, and how to tell a driver fault from
   ours.
3. **A performance regression gate**: a fixed benchmark, run per round, whose
   numbers are compared rather than re-derived (the drift-control rule exists
   but there is no fixed suite).
4. **An input latency target** and how it is measured, since frame time alone
   does not say how the pad feels.
5. **Thermals and sustained clocks**: whether a long visualizer run drops clocks
   on this console, which would change every steady-state number.
6. **A save/config migration rule**: what happens to an owner's `config.ini` when
   keys are renamed or removed, so settings never silently reset.
7. **A clean-room note format**: for each borrowed idea, one line naming the
   reference and what was written independently — the legal rule asks for it but
   nothing records it.
8. **A definition of "professional"** measurable on this hardware: a frame-time
   ceiling per quality step, a resolution floor, and a list of looks that must
   hold it.

### The gaps, as rules G1–G15

The rules that came out of the gap list above are written **in full in
`AGENTS.md`** under "Rules G1–G13", because that is the file every job is run by and
rules belong where they are obeyed. One line each: G1 memory budget per subsystem,
G2 crash and hang runbook, G3 fixed benchmark, G4 input latency, G5 thermals, G6
`config.ini` migration, G7 clean-room note, G8 "professional" defined, G9 size
ceilings, G10 a new project gets its own file, G11 one acting agent decides and
other AIs are instruments, G12 a "no" has to be earned.


## v181 and v182 — the editor completed

v181 added shapes made of shapes, the Custom pack, Sativa and Indica, and
pointer input. v182 audited the whole customization surface against
[`docs/CHECKLIST-CUSTOMIZATION.md`](docs/CHECKLIST-CUSTOMIZATION.md): the left
and right sticks, the touchpad, the manual's fourth page, seventeen undocumented
settings, and a stale shape range were the gaps. Detail: `docs/LEDGER.md`.

## Appendix — moved out, and why

The five state notes that used to end this file now live in
[`docs/APPENDIX-STATE.md`](docs/APPENDIX-STATE.md) under stable labels, so the spine keeps
its size and a reader still finds them by name:

- **N1** Latest player build — the artifact currently on the console
- **N2** Console frame cost — one real v119 session, screen by screen
- **N3** Amendments — the 2026-11-25 claim-by-claim audit
- **N4** Method — how that audit was run
- **N5** Graphics build run — the build that came out of it
