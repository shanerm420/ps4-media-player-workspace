# Project map — Tier 0

The category layer. It sits **above** `MANIFEST.md`, defines the labels the other
documents use to refer to themselves, and says which tier owns which kind of statement.
Nothing here is a fact about the PS4; it is the map of where the facts live.

## The tiers

| Tier | Document | Owns | May be wrong about |
|---|---|---|---|
| **0** | this page | the hierarchy and the labels | nothing else |
| **1** | [`MANIFEST.md`](../MANIFEST.md) | goal, state, route, decisions, knowledge, plan | anything not measured |
| **2** | [`AGENTS.md`](../AGENTS.md) | rules G1-G16, amendments A1-A16, build and measurement rules | procedure |
| **3** | `docs/*.md` | evidence: one subject per page, cited | its own subject |
| **4** | `HISTORY.md`, [`docs/LEDGER.md`](LEDGER.md) | what happened, in order, and how each attempt turned out | the past only |

## The labels

A label is a permanent address. It never gets reused for something else.

| Prefix | Meaning | Lives in |
|---|---|---|
| **M1-M12** | the manifest's twelve sections | `MANIFEST.md` |
| **N1-N5** | the manifest's appendix notes | [`APPENDIX-STATE.md`](APPENDIX-STATE.md) |
| **P1** | open problems, with their original item numbers | [`PLAN-AND-OPEN-PROBLEMS.md`](PLAN-AND-OPEN-PROBLEMS.md) |
| **M9 = K1-K14** | M9 is an index; each K topic is one subject, and a figure is cited by its K number | `MANIFEST.md` |
| **P1** | the open-problems list, moved out of the rules file | [`PLAN-AND-OPEN-PROBLEMS.md`](PLAN-AND-OPEN-PROBLEMS.md) |
| **history** | 2026-11-24 in [`../APPENDIX-HISTORY-2026-11-24.md`](../APPENDIX-HISTORY-2026-11-24.md) (beside the manifest), 2026-11-23 and earlier in `../APPENDIX-HISTORY-2026-11-23.md` (beside `HISTORY.md`) | tier 4 |
| **G1-G16** | operating rules; G16 is the one-line crossing doctrine | `AGENTS.md` |
| **A1-A16** | amendments: a rule that later evidence changed | `AGENTS.md`; rounds 1-5 in [`FACT-CHECK-2026-11-25.md`](FACT-CHECK-2026-11-25.md) |
| **K1-K14** | the knowledge topics inside M9 | `MANIFEST.md` |
| **R1-R32** | graphics principles | `MANIFEST.md` M9, K1 |
| **C1-C20, P1-P7** | open capability questions and probes | [`TOOLCHAIN-CAPABILITY-MAP.md`](TOOLCHAIN-CAPABILITY-MAP.md) |

An example of the map working: "the vblank floor is 21.6 ms" is an **M9** fact whose
evidence is **A7** and **R20**, and whose source document is this tier's
`CONSOLE-TRIP-2026-11-25.md`. A reader who wants to disagree with it knows exactly
which three places to check.

## Every page, and what it is for

| Page | What it holds |
|---|---|
| [`TRADE.md`](TRADE.md) | **the teaching artefact**: spine, five lessons, failure museum M1-M10, five exercises, the four-proof exam, and the rebuild schedule |
| [`REBUILD.md`](REBUILD.md) | from nothing to a gated package: the five things a rebuild pins, the commands, the four facts it is checked against, and why bit-identical output is impossible here |
| [`SDK-BASELINE.md`](SDK-BASELINE.md) | **the conformance standard**: what a licensed package is publicly known to meet, the 17 rows tested against our artifacts, the FORMAT gap, and the four things that can never be equal |
| [`SELF-AUDIT-2026-11-28.md`](SELF-AUDIT-2026-11-28.md) | **the agent audited**: ten defects it authored in one session, the instrument that caught each, the error rate as a count, and the boundary of what it cannot check about itself |
| [`COMPLETE-AS-OF-2026-11-29.md`](COMPLETE-AS-OF-2026-11-29.md) | **the dated line**: the artefact, what is proven and where, what is not, what is knowingly absent, the gate to reproduce it, and when it reopens |
| [`COMPATIBILITY.md`](COMPATIBILITY.md) | the compatibility matrix: firmware, model generation, jailbreak and south bridge, which the app can see, and what a row may claim |
| [`THEMES.md`](THEMES.md) | the six rooms in the shipped app, their measured contrast, how a theme is chosen and kept, and the named gap |
| [`REMOTE.md`](REMOTE.md) | the log push and self-update: protocol, config, receiver, and the status of every claim |
| [`SKILLS-TRIAL-2026-11-29.md`](SKILLS-TRIAL-2026-11-29.md) | which skills fired this round, what each changed, and what was learned about the owner |
| [`GENERATIONS.md`](GENERATIONS.md) | four horizons of this project, the invariants each one threatens, and what enforces them |
| [`AGENT-AUTHORITY.md`](AGENT-AUTHORITY.md) | which agent decides, and what the others are for |
| [`AGENT-PRACTICE.md`](AGENT-PRACTICE.md) | how the fact-check rounds are briefed and judged |
| [`AMENDMENTS-ARCHIVE.md`](AMENDMENTS-ARCHIVE.md) | superseded amendment wording, kept so nothing is lost |
| [`APPENDIX-STATE.md`](APPENDIX-STATE.md) | N1-N5: the state notes that used to end the manifest |
| [`AAA-BAR-2026-11-30.md`](AAA-BAR-2026-11-30.md) | the raised bar: what AAA production is, the 30 fps ceiling and its arithmetic, the five gates, and the ratchet that holds it |
| [`ASSET-PIPELINE.md`](ASSET-PIPELINE.md) | how icons, atlases and generated art are produced |
| [`BUILD-CHECKLIST.md`](BUILD-CHECKLIST.md) | the per-job checklist and its gates |
| [`BUILD-METHOD-2026-11-25.md`](BUILD-METHOD-2026-11-25.md) | how the build was run that day |
| [`BUILD-SELF-AUDIT-2026-11-25.md`](BUILD-SELF-AUDIT-2026-11-25.md) | the build auditing itself |
| [`COMPATIBILITY-LAYERS.md`](COMPATIBILITY-LAYERS.md) | what works on which firmware, and why it is a firmware question |
| [`CONSOLE-TRIP-2026-11-25.md`](CONSOLE-TRIP-2026-11-25.md) | one console session, recorded |
| [`DECISIONS.md`](DECISIONS.md) | decisions with what was rejected and why |
| [`DESIGN-PROCESS.md`](DESIGN-PROCESS.md) | how a look or a screen gets designed |
| [`DESIGN-RESEARCH.md`](DESIGN-RESEARCH.md) | the reference work behind the visual direction |
| [`DESIGN-SYSTEM.md`](DESIGN-SYSTEM.md) | the token set: colour, type, space, motion, each marked built or specified |
| [`ENVIRONMENT.md`](ENVIRONMENT.md) | this machine, the toolchain and the host dependencies |
| [`FEATURE-SPECS.md`](FEATURE-SPECS.md) | one spec per feature, with an acceptance table carrying a claim level per row |
| [`FOUNDATION-AUDIT-2026-11-27.md`](FOUNDATION-AUDIT-2026-11-27.md) | the ranked audit that set the foundation round's order |
| [`HARDWARE-TESTS.md`](HARDWARE-TESTS.md) | the console register: pending, blocked, done, and what ages a row |
| [`KNOWN-GOOD.md`](KNOWN-GOOD.md) | the rollback register; empty on purpose |
| [`OWNER-NOTES.md`](OWNER-NOTES.md) | what the owner said, dated, with what it bears on |
| [`ACCOUNT-SKILLS.md`](ACCOUNT-SKILLS.md) | the account tier: all 39 skills, 19 mirrored as playbooks, 20 existing only there |
| [`LOOK-BRIEF.md`](LOOK-BRIEF.md) | the hand-off for a look-building agent: inputs, nine skills, budget, commands, stop rule |
| [`SKILLS-COVERAGE.md`](SKILLS-COVERAGE.md) | the skill web: seven segments, load order, hand-off edges, admission test |
| [`SKILLS-README.md`](SKILLS-README.md) | the one-line index, and which three playbooks matter first |
| [`THEME-RECIPE.md`](THEME-RECIPE.md) | the six skins, their roles, thresholds and acceptance status |
| [`FACT-CHECK-2026-11-25.md`](FACT-CHECK-2026-11-25.md) | the claim register, rounds 1-5, with A8-A16 |
| [`FACT-CHECK-2026-11-26.md`](FACT-CHECK-2026-11-26.md) | the lie audit of 2026-11-26, with A11-A16 |
| [`KNOWLEDGE-BASE.md`](KNOWLEDGE-BASE.md) | the long-form platform knowledge, by subject |
| [`PLAN-DETAIL.md`](PLAN-DETAIL.md) | the round plan in full, with the reasons |
| [`RESOURCES.md`](RESOURCES.md) | the addresses and sources this project reads |
| [`HANDOVER-2026-11-25.md`](HANDOVER-2026-11-25.md) | what the next session needs to know |
| [`LEDGER.md`](LEDGER.md) | every attempt, what it proved, what it did not |
| [`MISSING-PIECES.md`](MISSING-PIECES.md) | what only the owner can fetch, ranked by leverage |
| [`OPERATING-RULES.md`](OPERATING-RULES.md) | the long form of G12 and G13 |
| [`PS4-PLATFORM-NOTES.md`](PS4-PLATFORM-NOTES.md) | console behaviour worth keeping |
| [`PS5-AND-FORWARD.md`](PS5-AND-FORWARD.md) | what changes on PS5 and what carries over |
| [`REFERENCE-MANIFEST.md`](REFERENCE-MANIFEST.md) | the reference material and its licences |
| [`REMASTER-18-2026-11-26.md`](REMASTER-18-2026-11-26.md) | the eighteen visualizers, remastered one at a time, with what each one taught |
| [`SETTINGS-REFERENCE.md`](SETTINGS-REFERENCE.md) | every config key: range, default, effect, and the page it appears on |
| [`RETAIL-PKG-ANATOMY-2026-11-26.md`](RETAIL-PKG-ANATOMY-2026-11-26.md) | the package format, measured on our own packages |
| [`SYSTEM-INTEGRATION.md`](SYSTEM-INTEGRATION.md) | how the parts of the app fit together |
| [`TOOLCHAIN-CAPABILITY-MAP.md`](TOOLCHAIN-CAPABILITY-MAP.md) | what the toolchain can and cannot do, four quadrants |
| [`TOOLCHAIN-E2E-2026-11-25.md`](TOOLCHAIN-E2E-2026-11-25.md) | one end-to-end toolchain run |
| [`VISUALIZERS.md`](VISUALIZERS.md) | the eighteen looks and their techniques |

## The one rule this page exists to enforce

**A statement belongs to the tier that can be wrong about it.** A number the console
produced belongs to M9 with its evidence page named; a number a paper claimed belongs to
M8 with `researched only` beside it; a decision belongs to M5 even when its evidence lives
in M9. Nothing is stored twice - the second place holds a label and a link, and that is
also why the same fact cannot quietly disagree with itself in two files.

### The three rules this scheme was missing

A reviewer outside the project named three failure modes that a tier scheme like this
usually has, and this one had all three. They are now part of the map:

1. **Two ratings, never one.** *Who produced a statement* and *how sure we are of it* are
   independent questions. "The console produced it" is provenance, not confidence - a
   measured number can be answering the wrong question. So every figure carries both: M9
   or M8 for provenance, and `measured` / `researched only` / `assumed` / `contested` for
   confidence. Never one word doing both jobs.
2. **The scope travels with the number.** A figure is not just a value; it is a value plus
   the instrument, the version, the resolution and the run it came from. Most real defects
   are not wrong numbers but correct numbers answering a different question - 4608 MiB is a
   base PS4, 768 MiB is a mini-app, 2.3 ms is one port's copy on one surface. When two
   places disagree, **compare scopes first**: the scope usually explains the disagreement.
3. **A correction must be able to reach what depended on it.** "A decision stays M5 even
   when its evidence lives in M9" is a one-way edge, and its failure is a decision resting
   quietly on evidence that later got corrected. So the edge is two-way: when an M9 or N
   entry is amended, the same turn names every M5 decision and M8 claim that cited it and
   says whether they still stand. Pointers resolve to a label, never restate the value -
   a restated number is a second place to be wrong.
