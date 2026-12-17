# Redesign charter — "the app it should actually be"

Written 2026-11-25 by the app agent, from the owner's instructions of that date,
with evidence from the console run of v119 the same morning. This is a **new,
standalone document**. It supersedes no rule, edits no rule, and sits beside
`MANIFEST.md` and `AGENTS.md` rather than inside them. Where it and an existing
rule disagree, the disagreement is named here and the rule is changed
deliberately, in its own file, by whoever owns that change — never quietly.

Read with: `MANIFEST.md` §2 (state) → `AGENTS.md` (rules) → this file (where the
app is going).

---

## 1. The mission, in the owner's words

> I want the entire app design to be rethought and recreated with everything
> inside of it completely remade with all errors removed and all redundancies
> checked … buttons being at the bottom being relocated to appropriate places
> where their functions on the screen would make sense with what's going on for
> the function of the category of media function that they are. I want to
> essentially remix the app and revamp it with a brand new design scheme based on
> all the details of the original design … so that it looks like a transformed
> version when we're done, to be the app that it should actually be. The
> visualizations need to all be completely remade from scratch with the design
> ideas from the original. I want a section of the app dedicated to a
> preservation of the prior version like an encyclopedia with all the information
> that is available to the build. I want it to have my GitHub address on it so
> people can find me and find my work after discovering this app. I want it to be
> a piece of art and perfection.

**In one line:** not a reskin — a rebuilt app that keeps the accumulated knowledge
and loses the accumulated accidents.

Three words carry the weight, and each has a test:

- **Transformed**, not repainted. If a screenshot of v119 and a screenshot of the
  result could be mistaken for each other with different colors, it failed.
- **Errors removed** — the list in §4, each one closed with evidence, not intent.
- **Redundancy checked** — every duplicated draw, duplicated settings key,
  duplicated log line and dead branch accounted for by name.

---

## 2. What does not change

A redesign is the easiest possible way to lose a project. These survive intact:

1. **Every hard rule in `AGENTS.md`,** including Circle-never-quits, SHARE never
   mapped, labels under emblems, rescan on Square, up/down is volume in the
   fullscreen visualizer, and one package per build with its MD5.
2. **The evidence standard.** No speedup claim without a measurement. Unverified
   is written down as unverified. A round that changes rendering without a
   `files/bench` line is not finished.
3. **The measured facts** in `APPENDIX-ENGINE-FACTS.md` and `MANIFEST.md` §9 —
   the 21.4 ms present floor, the Piglet limits, the ladder behaviour, the
   module load, the log schema.
4. **The delivery loop.** FTP only, port 2121, `/data/pkg/`, Package Installer
   source `Hdd [hdd:/data/pkg/]`. No USB, no `usb:/`, no 9090.
5. **The console's own rules.** The app never quits itself, never fights the
   system UI, never assumes a clock the firmware does not have.

**One deliberate change to a standing rule.** `AGENTS.md` rule 5 says the app
icon and the UI chrome stay as they are unless a request names them. This
charter names them. The chrome — header, progress bar, button prompts — is now
in scope, and rule 5 must be amended in `AGENTS.md` in the same pass that lands
the new chrome, with the date and the reason. Until that amendment exists, the
old wording stands and work on chrome is out of bounds. The pad scheme itself
(what each button does) is **not** freed by this: remapping is §3's business and
needs its own decision.

---

## 3. The design, in rules that can be broken

### 3.1 Buttons live where their meaning lives

The bottom prompt bar is a v110-era compromise: one strip that had to serve a
library, a player, a video file, a picture and eighteen visualizers. It is to be
replaced by **contextual placement**, one rule per screen:

- **Music library** — transport and list actions belong to the list, not to the
  screen edge: play/pause on the row that is playing, page up/down as list
  affordances at the list's own top and bottom, rescan beside the source
  indicator.
- **Now playing / fullscreen visualizer** — the only screen where a bottom strip
  is right, because the thing being controlled fills the screen and the strip is
  the only empty space. Keep a strip here; make it minimal, and let it fade.
- **Video** — transport belongs over the video, near the scrub bar it controls,
  and hides with the rest of the HUD.
- **Pictures** — next/previous on the image's own left and right thirds; info and
  slideshow where the picture is, not in a bar.
- **Settings** — every control is a row; the row holds its own adjust affordance
  and its current value. No global prompt bar at all.
- **The encyclopedia (§5)** — navigation only: sections left, page right.

Non-negotiable inside this: **an emblem is never orphaned from its label**, the
same action never appears twice on one screen, and no screen shows a prompt for a
button that does nothing on that screen. That last one is a redundancy class of
its own — the current bar shows prompts for actions that are context-dependent
and silently inert.

### 3.2 One visual language

- A single spacing scale, a single type scale, a single accent color per section
  derived from the section's own media color (music, video, pictures, system).
- Motion has one vocabulary: enter, leave, focus. Anything that animates for
  longer than 180 ms must be interruptible.
- Every screen must survive 960x540 as well as 1920x1080 without reflowing into
  nonsense. The console renders at 1080p; the canvas ladder may not be the only
  thing that knows about smaller pixels.

### 3.3 The performance contract, restated as a design constraint

From G8, unchanged and not negotiable by aesthetics: **visualizers ≤ 50 ms
(3 vsyncs) at the step the console actually runs, drawn at no less than
1640x560; chrome and menus ≤ 33.4 ms (2 vsyncs)**. A new design that is prettier
and slower is a regression with better colors.

---

## 4. Errors to close — measured on this console, 2026-11-25

Evidence: `app.log`, run `2026-11-25 02:41:26`, `build v119`, compiler
Clang 18.1.8, direct pool 4608 MB, 2921 tracks, 88 config keys
(0 missing, 0 bad, 0 unknown), display 1920x1080.

| # | Defect | Evidence | Target |
|---|---|---|---|
| E1 | **540 ms frame at startup** — the first presented frame | `long frame 540.2 ms (budget 56) … frame=0` | first frame under 100 ms; splash if needed |
| E2 | **133–150 ms stall entering the fullscreen visualizer** | four consecutive `long frame 133.4/133.5/150.1 ms` at frames 263–266 while `music: full-screen visualization on` | no frame over 50 ms on entry |
| E3 | **134 ms stall when a track starts** | `long frame 134.1 ms … frame=20` at 1.8 s, and `116.8 ms` when the first MP3 opens | under 50 ms; decode the first frame off the UI thread |
| E4 | **300–334 ms stall opening the equaliser during video** | `config reloaded before opening the equaliser` immediately followed by `long frame 300.3 ms` and later `333.7 ms`, both `style=10 step=3`, file `South Park … .mp4` | config reload must not be on the draw path |
| E5 | **Config is re-read while the app is running** | same two lines; 88 keys parsed twice in one session | one load at boot, one reload only when the file changes |
| E6 | **Font covers ASCII 32–126 only** | `glyphs=ascii32-126-only` beside `name non-ascii=2 utf8_bad=0 … stored=Lean On (Feat. MØ & DJ Snake)` | the atlas carries Latin-1 at minimum; a name that stores correctly must render correctly |
| E7 | **The present path costs 21.4 ms on every screen** | 40+ consecutive `video: flush=21.39–21.56 ms/frame`, floor unchanged from empty list to full visualizer | the redesign's headline number: this is the ceiling the whole app lives under |
| E8 | **`present` is erratic under load** — 5 ms to 19.4 ms | `present=17.41 … worst present=19.44` | understood and bounded, or the flip wait is removed from the draw loop |
| E9 | **The ladder drops for reasons the user cannot see** | `1 -> 2 (110.8 ms > 56 ms, style 2 RADIAL)`, `2 -> 3 (94.7 ms > 88 ms, style 11 DANCE)` | the drop is surfaced, once, in the UI — and the drop should not be re-derived per look (see the known open problem) |
| E10 | **Live `video: SRC` / `RATE` / `pull_rounds` lines never appeared** | the `video:` tag in this log carries present-timing summaries only | either the video path logs what it promised, or the promise is withdrawn from the manifest |

No `error`-level line and no `audio: dropped a stale finish` line appeared in the
whole 3-minute session — so **the R31 race did not fire on this run**. That is
not proof it is fixed; it is one session with no incident, and the log now says
so explicitly when it does fire.

Two more, free of charge: the `config` block is parsed with 88 keys and the
startup log line already reports `0 missing, 0 bad, 0 unknown`, which means G6's
migration check is working and should be kept exactly as it is; and `canvas_kb`
jumps 433.6 → 3587.5 between step 1 and step 2, which is a memory question worth
one line in the new design (G1).

---

## 5. The encyclopedia — preservation as a feature

A section of the app itself, reachable from the main menu, that keeps the prior
work visible instead of erasing it. **It is not a credits screen.** It is the
project's memory, readable on the television, with no network access.

Sections:

1. **This app, by version** — v110 through v119, one page each: what changed, the
   package MD5, what was measured on hardware and what was not. Generated from
   the same source as `MANIFEST.md`, never hand-typed.
2. **The rules and why they exist** — the hard rules and G1–G10, each with the
   incident that produced it, in plain language.
3. **The measurements** — the flush floor, the ladder, the GPU figures, the
   Piglet limits, each carrying measured / researched-only / assumed.
4. **The roads not taken** — the rejected ideas with their reasons: 32-bit float
   targets, float blending, framebuffer fetch, sRGB, the software canvas as the
   final answer, per-pass `glFinish`. This is the most valuable page in the app
   and the one nobody writes.
5. **How it was built** — OpenOrbis, the Piglet sample, the FTP loop, the log
   schema, so a stranger can reproduce a build.
6. **Find me** — the owner's GitHub, on its own page, large and quiet:
   **`github.com/shanerm420`**, repository
   **`github.com/shanerm420/ps4-media-player`**. One line of invitation to look
   at the work. Nothing to type, nothing to scan, no link that can rot — the
   address is text, and the console has no browser anyway.

Rules for this section: it must be **readable at 10 feet**, paginated, driven by
the pad alone, and it must build into the package with no extra download. Its
text lives in the source as data (one table, one file), so updating it is a data
change, not a code change.

---

## 6. The visualizers, remade

All eighteen are rebuilt from scratch, keeping the *ideas* and discarding the
*implementation*:

- the audio analysis stays (log-spaced bands, per-band beats with a ~150 ms
  refractory, geometric decay, interpolation between packets, automatic gain),
  because it is measured and it works;
- the drawing is new: one effect framework, one particle budget, one palette
  system, per-look parameters instead of per-look code paths;
- **every look must state its own step behaviour** — what it draws at 1640x560,
  what it drops at step 2 and 3, and why that trade is the right one for that
  look. The v112 finding stands: an element gated behind a quality step is an
  element the console never shows;
- the GPU path (Piglet ES2, confirmed working) is the target for anything that
  cannot hold G8 in software — decided per effect by measurement, not by
  preference;
- a new look is finished when it has a `files/bench` line, a console frame time
  in milliseconds **and** vsyncs, and a screenshot at both steps.

The original eighteen are preserved in the encyclopedia (§5.1) even as the code
replaces them. Nothing is deleted from the record.

---

## 7. Phases

Each phase lands on `main` only when it passes its own gate. No phase may
silently change a look or a layout that a later phase owns.

| Phase | Content | Gate |
|---|---|---|
| **M0** | this charter; the log read of v119 recorded; §2 corrected | `make check` green, records agree |
| **M1** | the present-path attack: E7 and E8. Nothing else. | a measured frame budget, console-verified, before any visual design |
| **M2** | contextual controls (3.1) + type and spacing scales (3.2), on the existing screens | every screen re-shot at 1080p and 960x540; no prompt for an inert action |
| **M3** | E1–E6 closed (startup, entry stalls, config reload, font coverage) | the four long-frame classes gone from a console log |
| **M4** | the encyclopedia (§5), section by section | readable at 10 feet; pad-only; text as data |
| **M5** | visualizers rebuilt (§6), four at a time | per-look bench line + console numbers + screenshots |
| **M6** | the transformed shell: new chrome, icon, motion | rule 5 amended; before/after screenshots that could not be confused |

M1 before M2 is deliberate: a new layout measured against a 21.4 ms floor
teaches nothing except that the floor is still there.

---

## 8. Acceptance, in one page

The redesign is done when all of these are true at once, on the console:

1. Every E-number in §4 is closed with a log line or a measurement, not an
   intention.
2. No screen shows a prompt for an action that does nothing there.
3. The present path is measured, and the number is in `MANIFEST.md` §9 with its
   date.
4. Visualizers hold G8 at the step the console runs, at 1640x560.
5. The encyclopedia opens from the menu, reads the prior versions, and shows
   `github.com/shanerm420`.
6. The log still answers: build line with version and fixed stamp, per-second
   stats, quality steps, long frames, and a named line when a stale finish is
   dropped.
7. A stranger with the package and `README.md` can build it and get the same
   `eboot.bin`.
8. Nothing on the rejected-ideas list has been quietly reintroduced.

---

## 9. How this document changes

This file is the owner's, not the agent's. It is amended by adding a dated entry
in §10 — never by rewriting §1. If a phase proves a goal wrong, the goal is
corrected here in the same pass that lands the code, with the measurement that
changed it.

## 10. Amendments

- **2026-11-25** — written. Source: the owner's instructions of 2026-11-25 and
  the console log of run `02:41:26` (v119).
