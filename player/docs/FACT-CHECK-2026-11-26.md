# Fact-check register, round six — 2026-11-26

Round six was run after the project was cut into its backup parts, so it tests two
things at once: the claims that shaped the build, and the archive's own account of
itself. Six briefs (one model, six scopes - see `AGENT-PRACTICE.md`) were set against the load-bearing claims, and four
checks were made locally — build identity, the no-Sony-material rule, the inventory's
arithmetic, and the four-lap frame model recomputed from the console log rather than
from a summary of it.

The same two rules apply: a measurement is not wrong because its explanation is, and
an explanation is not a measurement. Five claims failed and are corrected below; one
of the failures is our own summary statistic, not the model behind it.

## Confirmed

| Claim | Verdict | Evidence |
|---|---|---|
| The shipped build is v144, unchanged | **true** | MD5 `2c7a3a6f070c53d9ce47555ac2670795`, 6,619,136 B; BUILD_ID `v1.44-8c6bccde0f11` read back out of `eboot.bin` |
| No Sony SDK material is in the project | **true** | zero `.prx`/`.sprx`/`.self` files outside `_scratch/`; `sce_module/libc.prx` and `libSceFios2.prx` are byte-identical (sha256) to the toolchain's own shipped copies |
| The stock SDL 2D renderer does not exist on PS4 | **true** | `PS4_CreateRenderer` prints "please use software renderer on ps4!" and returns `NULL` (`src/render/ps4/SDL_render_ps4.c`) |
| Presenting clears, copies 4-byte rows from a 3-byte surface, flips, then waits | **true** | `PS4_UpdateWindowFramebuffer` + `WaitOnFlip` on `sceKernelWaitEqueue` (`src/video/ps4/SDL_ps4video.c`) |
| PacBrew/SDL is EGL-only with no framebuffer path | **true** | that tree registers `PS4_GLES_*` EGL callbacks and has no `PS4_UpdateWindowFramebuffer`; portlibs pins that commit |
| Base/Slim 176 GB/s, Pro 218 GB/s | **true** | Sony's launch announcement and tech specs; Digital Foundry's Pro analysis |
| In base mode the Pro runs its CPU at 1.6 GHz and leaves the extra GPU inactive | **true** | Digital Foundry, Boost Mode analysis |
| The archive inventory is arithmetically sound | **true** | 167 package rows summing to 1.02 GiB; 214 capture rows summing to 1.64 GiB, both recounted from the table itself |

## Corrected

| Claim as it stood | Verdict | What is actually true | Amended |
|---|---|---|---|
| "Boost Mode gives a Pro its full GPU" | **false** | Digital Foundry measured a **14%** graphics uplift and concluded Boost Mode takes the extra **frequency**, not the 18 additional compute units. What survives: CPU 1.6 → 2.1 GHz, about **1.3x**, and "a Pro is a Slim without Boost Mode" still holds | this register |
| "A single core copies at ~3.25-3.5 GB/s" | **inferred, not measured** | No public on-console single-thread `memcpy` benchmark exists; the figure comes from a desktop part of the same family, and DF's ~20 GB/s CPU-access estimate is not a copy measurement. Arithmetic check: 8.3 MB at 3.5 GB/s is **2.4 ms**, so the 3.4 ms end of "the carry is 2.3-3.4 ms" needs the 2.44 GB/s end. The range is a range of assumptions | `docs/RETAIL-PKG-ANATOMY-2026-11-26.md` 4b |
| "The flip rate is 60/30/20, a divisor of vblank" | **imprecise** | `60HZ`/`30HZ`/`20HZ` are a **separate flip-rate enum**, distinct from the `VSYNC`/`HSYNC` **flip types**; the emulators map the rates to 60/30/20. No source says the hardware derives them by dividing vblank | this register |
| "Flip queue depth is ~16, costing up to 16 frames of latency and tearing" | **emulator-sourced, unverified** | The ~16 is **shadPS4's** pending-flip limit, not a console measurement; mesa-ps4 shows presentation can outrun the display and that it adds its own slot wait, but nothing establishes a queue depth or a 16-frame latency on hardware | this register |
| "No project uses `FLIP_HSYNC`" | **not supportable** | OpenOrbis defines it (`=2`) with no documented meaning and emulators ignore the value — but XCloud4's own release notes say the project **uses** the constant. Semantics remain unknown; "nobody uses it" was overreach | `docs/TOOLCHAIN-CAPABILITY-MAP.md` |
| "GoldHEN v2.4b18.14 supports 12.52" | **partly** | 12.52 support is documented for **2.4b18.7** (SiSTR0's announcement) and **2.4b18.9** (psdevwiki). The **.14** notes add **14.02** and do not list 12.52. The console runs .14 on 12.52 and works: observed, not documented | this register |
| The four-lap model's "mean residual 0.26 ms" | **did not reproduce** | Recomputed from `app.log` this round: **median 0.30 ms**, **173 of 190** windows inside 1 ms, worst **31.4 ms** (a freeze window). The mean is 0.91 ms, pulled up by that one window. The model — `frame = paint + flush + present + sim` — holds; the summary statistic did not | `AGENTS.md` |
| "AvPlayer rejects MKV and TS" | **still folklore, better evidenced** | No project reports a container **rejection by AvPlayer**. Stremio's PS4 port rejects MKV with its own EBML sniff in a file-replacement callback before AvPlayer is called, which is app-side blocking. TS remains plausible through HLS, untested locally | this register (A13 stands) |

## New facts worth having

- **`check-pkg.py` takes a project directory, not a package**: `python3 tools/check-pkg.py .`
  Passing a `.pkg` prints `FAIL no Makefile` and tells you nothing. The gate calls it with `.`.
- **The toolchain cache is absent on this machine right now.** `~/.cache/ps4-toolchain` is
  gone; `openorbis/` and `hostdeps/` survive and `~/bootstrap-toolchain.sh` (5,091 B) is
  present, so a rebuild on a fresh machine starts with the bootstrap, then `make`.
- **GoldHEN now ships past its GitHub page.** `v2.4b18.14` is distributed through Ko-fi and
  claims support to **14.02**; the GitHub releases page still stops at `2.4b18` / `11.00`.
  The project's line — that the release page is wrong for this machine — remains true.
- **Stremio's PS4 port is a working AvPlayer integration** worth reading before any video
  work: MP4/H.264 through AvPlayer, MKV blocked deliberately, FFmpeg offered as an option.

## What this does not settle

Per-thread memory bandwidth measured on a PS4; what `FLIP_HSYNC` does; the real flip queue
depth; whether AvPlayer accepts MPEG-TS; and DRAM bandwidth measured inside our own app.
Each is named rather than assumed, and each needs the console.

## Documents amended this round

`AGENTS.md` (the residual statistic), `docs/TOOLCHAIN-CAPABILITY-MAP.md` (the `FLIP_HSYNC`
row), `docs/RETAIL-PKG-ANATOMY-2026-11-26.md` (the 3.25-3.5 GB/s figure labelled as
inferred), `MANIFEST.md` §9 (14 rule rows marked `log not archived`), `docs/LEDGER.md` (one row),
and this register.

## Round six, second pass: evidence that is cited but not in the archive

Re-running the gate after the first pass exposed something the briefs had not asked
about. Fourteen measured rules — R1-R4, R11-R17, R20, R21 and R24 — cite probe logs
from BREW00093 to BREW00102, and **none of those logs is on this machine**. The
packages are here; the console files are not.

The tool's own rule is that a rule whose log was read and not kept must say so, so
each of those rows now carries `log not archived` and `files/RULES.index` prints the
group openly — 17 rules in total once R6, R8 and R10 are counted, whose evidence is
host measurements that were also not kept.

This is a label, not a repair. The measurements are not in doubt: the console runs
happened, and their numbers are recorded in this register and in `docs/LEDGER.md`.
But a reader of this archive cannot re-derive them without pulling the logs from the
console again. The v144 run's `app.log` is the exception, and it is archived in
Part 2 of the backup.

**To close it:** pull `/data/Alpha PS4 test kit/*.log` and the probe logs from the
console, add them as `probe-logs/`, and delete the admissions. Until then they stand.
