# Does anything about the PS5 help the PS4 build?

Asked by the owner on 2026-11-25. Short answer: **no change to how the app is
built, three changes to what we should say, and one risk worth knowing about.**
This file is the reasoning and the sources, so it is not re-researched.

## What was looked up (2026-11-25)

| Source | What it establishes |
|---|---|
| `psdevwiki.com/ps5/Homebrew_Enabler` | The PS5 has a **hypervisor** as well as a kernel; without a hypervisor exploit a homebrew enabler is weaker, and executable-memory tricks cost efficiency. PS4 and PS5 jailbreaks are not interchangeable. |
| `github.com/boykopovar/AnyPS5/discussions/3094` (2026-10-10) | **Corrected 2026-11-25:** AnyPS5 is a PC reimplementation, not a PS5 - that report is a Windows machine with no PS4 hardware, so it says nothing about backward compatibility. It establishes only that a CPU-drawn PS4 eboot can run against a PS5-shaped library set that lacks `libSceGnmDriver`, plus one real hazard: `sceVideoOutGetFlipStatus` has the same NID on both consoles with a 0x40 vs 0x80 byte struct. |
| `github.com/teclilla18/sonic-riders-recomp/.../ps4-ps5-research.md` | States plainly: "A PS4 fpkg would also run on a PS5 in backward compatibility, but a native PS5 build is now the better PS5 route." |
| `playstation.com/en-gb/support/games/ps5-backward-compatibility-games` (2026-10-02) | In the official backward-compatibility limits: **the SHARE menu cannot be displayed during PS4 gameplay on a PS5**; screenshots and clips move to the Create button. |

## What actually coincides

1. **Our binary is the class that runs.** The app is a PS4 fpkg that draws on the
   CPU — the same class as the OpenOrbis sample that ran. Nothing in the renderer
   needs the GPU driver. That is a fact we already had for other reasons; the PS5
   evidence confirms it matters.
2. **The video path is where it would break - on a PC reimplementation.** `libSceGnmDriver`
   is loaded at boot because the H.264 decoder behind AvPlayer imports it. Note the
   2026-11-25 correction: on a real PS5 in backward compatibility the GPU runs in a
   legacy GCN mode and the PS5 module table carries `libSceGnmDriver` (id
   0x80000052), so this is a hazard for emulation, not for BC. The app
   already logs `boot: gnm driver rc=0x…`, so this is visible in one line rather
   than a mystery. **No code change now**: a CPU-only video path is a different
   research question, and guessing at one is exactly what G12 forbids.
3. **SHARE is already correct.** In PS4 gameplay on a PS5 the SHARE menu does not
   exist. Rule 6 keeps SHARE unmapped, and the code check found that the SHARE
   glyph is declared and drawn but **used by no prompt row** — so no screen promises
   a button the console will not deliver.
4. **Background audio is the same story.** The console suspends an application's
   audio when it is backgrounded; nothing in the PS5 material changes that, and the
   PS4 app has no background-audio path to port (see
   `docs/SYSTEM-INTEGRATION.md`).

## What does not transfer, and must not be imported

- **PS5 APIs are out of reach from a PS4 binary**: the AGC graphics driver, the
  Tempest audio engine, ray tracing, the SSD's decompression blocks. A PS4 eboot
  cannot call them, and a "PS5 build" is a different project with its own file
  under G10 — not a branch of this one.
- **PS5 clocks say nothing about our budgets.** The app measures the machine it is
  on and the ladder acts on that; a faster console is discovered by running, which
  is the design already in place. Hard-coding a "PS5 tier" would be a guess dressed
  as a fact.

## The changes this justifies

| Change | Status |
|---|---|
| Record the PS5 material, its sources, and what does and does not transfer | **done** — this file, linked from `MANIFEST.md` §9 |
| A ledger row with the verdict, so the next session does not re-ask | **done** — `docs/LEDGER.md` |
| Keep SHARE unmapped and unused in prompts | **verified, nothing to change** — `src/ui.c` declares the glyph, no hint row references it |
| Log the machine class rather than the model name: a `tier 2 (PS4 Pro)` line would be false on a PS5 running this package | **queued, not built** — a one-line wording change in `src/main.c`; it waits for the next build rather than adding a third unrun package to the archive |
| A run on a PS5 in backward compatibility | **not possible today** — different jailbreak, hypervisor in the way; stays `unknown` |

## What such a run would have to say

If this package ever starts on a PS5, the first lines of `app.log` answer almost
everything: `boot: gnm driver rc=…` (video alive or dead), the CPU clock line (what
the probe sees through the compatibility layer), `tier N (…)` (which budgets were
chosen), and then whether a `quality step` line ever fires. Until that file exists,
this document says `unknown` for every PS5-specific number, and it is not to be
quoted as if it said otherwise.
