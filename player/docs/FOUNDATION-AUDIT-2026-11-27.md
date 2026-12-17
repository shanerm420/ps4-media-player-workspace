# Foundation audit — ranked, 2026-11-27

The round before this one added four playbooks and rebuilt two screens. This is
the audit that asks the harder question: what is underneath all of it, what is
only half true, and what would force a finished screen to be reworked later.

Ranked by **what it would cost to leave**, not by effort. Every item is either
closed this round (documentation/specification) or stated as waiting for a go
(code). Nothing here is a wish list; each item names the artefact that shows it.

Legend: **closed** = fixed in a document this round · **specified** = designed
with acceptance checks, no code · **open** = needs code or the owner.

## The ranking

| # | gap | the evidence | cost of leaving it | state |
|---|---|---|---|---|
| 1 | **The Music screen promises a feature that does not exist** — `SQ SHUFFLE` is drawn, `src/` contains no shuffle | `src/ui_app.c` action bar; `grep -rn shuffle src/` returns nothing; frame `files/round28/s1-1920.png` | a lie on the most-used screen, and the exact defect `ps4-screen-critique` says already shipped once | **closed 2026-11-27** - the prompt row is `X PLAY / L1 PREV / R1 NEXT / L2-R2 PAGE` and `grep -rni shuffle src/` returns one hit, a comment saying the lie was removed (`ui_app.c:627`); the feature sheet is still the right home for a real shuffle |
| 2 | **The palette does not read the skin** — `palette_for()` returns constants, so a screen can be theme-ready while the app is not | `src/ui_app.c:56-73`; `ui_theme_*` accessors exist unused by the palette | every screen re-touched when themes become real; "custom themes" is false today | **closed 2026-11-27** - `palette_for()` now takes ink/dim/faint from `ui_theme_*()` and its surface from `ui_theme_panel()` (`ui_app.c:113-125`); the range is `UI_THEME_COUNT - 1` (`appcfg.c:121`) with a `static_assert` against `k_themes[]`; contrast is enforced by `tools/check-contrast.py` |
| 3 | **No quality bar** — "looks right" was the verdict; nothing separated good from exceptional | both previous round reports; no grade anywhere in the repo | work is judged by feeling, so "impressive" is unmeasurable and unprotectable | **closed** (`quality-bar`, grades in §4 below) |
| 4 | **Six skins, sixteen theme values, one failing role** — `theme` accepts 0..15 and 6..15 silently becomes SMOKE; OBSIDIAN's `faint` measures 4.4:1 | `appcfg.c:114`; `src/ui.c` `k_themes[]`; computed 2026-11-27 | a config value that lies, and a skin whose notes fail AA | **closed 2026-11-27** - NEON's faint was **4.47:1** on its panel; it is now `{140,124,178}` and every faint/dim pair clears **4.5:1** on room and panel in all six skins. Computed and gated by `tools/check-contrast.py`, which fails `make check`, so a seventh skin cannot arrive unreadable |
| 5 | **Every number is a Pro number** — no base-PS4 row, no comparison rule | `HARDWARE-TESTS.md` pending/done; `MISSING-PIECES.md` §B | the goal says every model; a release note cannot say which console ran it | **closed as procedure** (`cross-model-testing`), open as evidence (needs the owner's base console) |
| 6 | **The design system lived in four places** | `ui_layer.h` ramp, `ui_shell()`, `ui-screen-authoring` §3, `DESIGN-PROCESS.md` deliverable 4 | a token change fixes one screen and breaks another; two screens drift per round | **closed** (`docs/DESIGN-SYSTEM.md` + `design-system`) |
| 7 | **Four features have no contract** | conversation record; `SQ SHUFFLE` above | each round re-scopes from memory, and finished screens get reworked twice | specified (`FEATURE-SPECS.md`): shuffle/repeat, resume; questions named for network and browser |
| 8 | **No brake when the work drifts** | the swapped `ui_text_clip` arguments drew nothing and were fixed by reading the signature, not by rule | three guesses become one unexplainable diff; a console trip is wasted | **closed** (`self-correction`) |
| 9 | **Preview fixtures carry values that do not exist** — `build_id "v1.44-8c6bccde0f11"`, skin names `ORIGINAL` and `EMERALD` | `preview/preview.c:453`, `:461` | the Archive frame's footer shows a build that is not this one, and a render can be quoted as proof of a name that was removed | **closed 2026-11-27** (`build_id` is NULL per `ui.h`'s own contract, skins by `ui_theme_name(0)` / `(2)`) |
| 10 | **`AGENTS.md` at 639/640 lines blocked registering any new skill** | G9; the 28-row table | the rules file cannot grow, so the library stops growing with it | **closed** (table moved to `SKILLS-README`; AGENTS keeps the law and a pointer) |
| 11 | **The Settings floor** — tab labels render at 8 device px at 960x540; the page note is orphaned at both sizes; the RELOAD CONFIG row has no arrows but is actionable | frames `s22-1920.png`, `s22-960.png` | the smallest text in the app is a navigation control, and one action reads as disabled | open (screen work, graded in §4) |
| 12 | **The Videos screen is the weakest** — one item, a plate that is not composed in the stage, no metadata, all actions in the prompt bar | `s2-1920.png` | the screen a first-time user opens second is the one that looks unfinished | open (graded `acceptable`) |
| 13 | **Contradictions between documents** — `SETTINGS-REFERENCE` said 0..15 for six skins; `release-checklist` said 0..5 while the code says 0..15; `SKILLS-README` said 28; the per-page reset claim was corrected last round | the three files | a reader cannot tell which is true, so none is trusted | **closed** except the range itself (code) |
| 14 | **Motion is a table, not code** — no `M_FOCUS`, no `M_PAGE`; only the sliced bake exists | `docs/DESIGN-SYSTEM.md` §5 | the set feels assembled, not designed; every screen invents an instant | specified |
| 15 | **No photosensitivity policy in the project library** — onset-driven look flashes are ungoverned here | account skill `photosensitive-safe` exists; `docs/skills/` has nothing | a strobe could ship inside the thresholds and nobody would know | **closed by citation** (DESIGN-SYSTEM §5, `photosensitive-safe`) |
| 16 | **The claim ladder was still a habit, not a row** — no place to put a test until last round | `HARDWARE-TESTS.md` exists; zero rows | "built" reported as working | closed last round, enforced now by `quality-bar` + `cross-model-testing` |
| 17 | **Nothing in the library measures the person** — every skill measures the artefact, so an owner's feeling ("this no longer looks like the same project") had no procedure to land in | this audit's own list; the v149 report; the six `good` screens that still felt wrong | emotional reports get answered with layout, and a build can pass everything and be unwanted | **closed** (`intent-to-concept`, `felt-experience`, and the human column in `quality-bar`) — *found by the owner after this list was written, which is itself the finding* |

## 2. What is now solid

- **Every job has an owner.** 34 playbooks in six segments, one load order, and
  every join written as the defect it prevents (`SKILLS-COVERAGE.md`).
  *(Corrected 2026-11-27: the set is 38 playbooks in seven segments — `V · Look`
  was missing entirely, and the eight look skills it needs live in the account
  tier, not in this tree. `SKILLS-COVERAGE.md` §"seven segments" and
  `ACCOUNT-SKILLS.md`; the audit line above is kept as written because it is
  what the round believed.)*
- **The bar is written and was used.** Five kinds of work, three checkable
  levels, one-idea rule, and a grade for all six screens (§4).
- **The colour system has a contract.** Roles, values, measured contrast for six
  skins, the palette mapping, the override design, and the recipe for a seventh.
- **The design system has a single home** with a status column that separates
  what is built from what is specified.
- **Four features have a contract or a named question**, and three of them were
  specified far enough to see their screen impact before coding.
- **Two machines are a rule**, not an assumption, and the base row has a
  procedure even while the evidence is missing.

## 3. What is still weak, in order

1. **The app does not follow the skin.** Until `THEME-RECIPE.md` §3 is built, a
   theme is a room behind a fixed palette.
2. **The Music screen draws an inert action.** Cheapest honest fix: remove the
   prompt this round; the sheet waits for the go.
3. **No console evidence at all for the current source.** Everything in this
   document is host-side.
4. **The Settings floor** (item 11) and **Videos** (item 12) are the two screens
   below `good`.
5. **OBSIDIAN's `faint`** and the theme key's 16 values are small, real, and
   unfixed in code.
6. **Motion is specified but absent**, so the set cannot yet feel designed in
   movement.

## 4. Grades of the six screens, 2026-11-27

Walked against `quality-bar` §3 from frames rendered this round:
1920x1080 and 960x540, fresh process each, `files/round28/`. The bar was
`good` for every screen (the owner sees all six).

| screen | grade | evidence for the grade | what would make it good |
|---|---|---|---|
| Home | **good** | six cards, per-card action pill that changes with state (`RESUME`/`OPEN`), honest counts, focus wash and seam consistent with the set, 960 holds | — (exceptional is not claimed: no single idea is nameable yet beyond the Continue model, which is the strongest candidate) |
| Music | **acceptable** | layout, ramp, artist column, focus seam and playing state all hold at both sizes; **but `SQ SHUFFLE` is inert** — a prompt for a key that does nothing, a blocker by definition | remove the prompt or ship the mode sheet (`FEATURE-SPECS.md` §3); then it is good |
| Videos | **acceptable** | one item, an uncomposed plate (large empty stage left of it), no metadata strip under the title, every action only in the prompt bar | metadata strip, plate composed in the stage, action on the thing it acts on |
| Pictures | **good** | honest empty state (verified last round), metadata strip (FIT/ZOOM/ROTATION/COLOR ORDER), focus seam, letterboxed plate, 960 holds | the mixed-case title is the one named exception to the caps rule; keep it the only one |
| Archive | **good** | four chapters as tabs, measured paragraph leading, body at the reading size, 960 holds | — |
| Settings | **acceptable** | nine pages, correct page keys, honest read-only rows; **tab labels at 8 device px at 960**, the page note orphans at both sizes, and RELOAD CONFIG is actionable but drawn without arrows | fix the three findings; the page-note idea is already the exceptional candidate |

**Set grade: good.** The rail, header, foot and emblem are identical across all
six; the section accent is the only colour that changes. The exceptions named in
`ui-set-consistency` (equalizer, fullscreen viewer, delete prompt) are still the
only overlays.

Not graded, because there is no artefact to grade: **playback behaviour** and
**releases** have no hardware row for this source, and **documentation** was
graded acceptable at the start of this round and is graded good at the end —
counts, ranges and pointers now agree with the code, with one known exception
(the theme key range, which is a code fix).

## 5. The audit, tiered

Tiered with `docs/skills/task-tiering.md` §1, strictly. Counts: **6 Basic, 3
Standard, 7 Elevated, 1 Transcendent (provisional)** — one in seventeen, and it is
the instrument every other grade is taken with, not a screen.

| # | item | tier | why that tier, in its own criteria |
|---|---|---|---|
| 1 | the inert `SQ SHUFFLE` prompt | **Standard** | a new behaviour with a known pattern; the removal alone is Basic, the sheet is a feature with states and a config key |
| 2 | palette reads the skin | **Elevated** | touches all six screens, sets the pattern every later screen inherits, and a wrong choice reworks finished work |
| 3 | the quality bar | **Transcendent (provisional)** | T1 sets the pattern everything else is judged by, T3 expensive to redo, T4 craft + judgement + engineering, T5 good vs great is nameable and matters; T2 fails — it is not the first thing a stranger sees. Inheritor named: the tier table in `task-tiering` §4 and every grade taken after 2026-11-27 |
| 4 | theme key range, OBSIDIAN `faint` | **Basic** | one range expression and one colour triple; one command verifies |
| 5 | the base-PS4 path | **Elevated** | a hardware limit that cannot be measured from this desk, and it sets the comparison rule for every later performance sentence |
| 6 | one design system | **Elevated** | sets a pattern others copy, involves taste, and a wrong token reworks every screen |
| 7 | feature specs | **Standard** | a document with a known template; the ceremony is the point, not the judgement |
| 8 | self-correction | **Elevated** | judgement about when to stop and what "known-good" means; no rule can decide it case by case |
| 9 | stale preview fixture build id | **Basic** | two string literals in one fixture file |
| 10 | the `AGENTS.md` ceiling | **Basic** | move a table, keep the law; one line of count wording |
| 11 | the Settings floor (three findings) | **Standard** | one screen, known patterns, one render per finding |
| 12 | the Videos screen | **Elevated** | must feel designed, involves taste and composition, and a wrong layout reworks a finished screen |
| 13 | document contradictions | **Basic** | four counts and ranges, each checkable against the code |
| 14 | the motion token set | **Elevated** | cross-screen, taste-led, and it changes how the whole set feels with no measurement that can settle it |
| 15 | the flash policy | **Basic** | cite the account skill and one line in the design system |
| 16 | the claim ladder's home | **Basic** | already closed; the row was a pointer |
| 17 | the human half | **Elevated** | T1 sets the pattern for every future report, T3 and T4 pass, T5 passes; it is **not** Transcendent because it would be a second standard in the same round, which `task-tiering` §6 forbids — and because the top tier is already held by the instrument it feeds |

**What this says about the round.** Most of the foundation was Basic or
Standard, and treating all seventeen as one weight is exactly the mistake the skill
exists to stop: six of them cost minutes, and the seven above Standard are where
the ceremony belongs. Only one item earned the top tier, and it earned it as an
instrument rather than as a screen.

## 6. Where this hands off

- `docs/skills/quality-bar.md` — the table the grades came from.
- `docs/THEME-RECIPE.md`, `docs/DESIGN-SYSTEM.md`, `docs/FEATURE-SPECS.md` — the
  three specifications this audit produced.
- `docs/SKILLS-COVERAGE.md` — the web, the load order and the admission record.
- `docs/LEDGER.md` — the row for this round.
- The next round's first three moves are named in `MANIFEST.md` §2.
| 18 | **The picture settings panel does not exist, only its values do** - `pic_settings_open` / `pic_settings_row` are set by `main.c:4035` and changed by `main.c:2907-2965`, but `src/ui.c` never reads `pic_settings_open`, so modes 6 and 15 render byte-identical frames (`c548b03a`) | `src/ui.c:3200`, `src/main.c:4035` | the PICTURES screen shows FIT / ZOOM / ROTATION / COLOR ORDER as a value strip and has no panel to open, so opening "settings" changes nothing on screen | open, found 2026-11-27 by rendering every page |
