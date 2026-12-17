# Two manifests, and which one wins

Written 2026-11-25 at the owner's instruction. This file exists because the two
documents below were being used as if they were the same thing. They are not.

## 1. The reference manifest — the standard

**`shanerm420/ps4-media-player`, `docs/manifest/`** (12 parts, plus
`docs/manifest/README.md` as the index):

<https://github.com/shanerm420/ps4-media-player/tree/main/docs/manifest>

This is the document the owner spent 30 hours on. It is the reference for every
step: the goal, the graphics standard, the roadmap, the decisions and their
rejected alternatives, the problems and fixes, the environment, the resources,
the PS4 knowledge base, the open questions, the next steps and the development
standard.

**It outranks taste, convenience and anything in this working tree.** When a
local note and the reference disagree about what the project *should* be or how
a step must be done, the reference is right and the local note is brought up to
it — not the other way round.

## 2. The current media player manifest — the live state

**`MANIFEST.md`** in this tree (plus `AGENTS.md` for the engineering half and
`STATUS.html` for the generated board).

This owns the present: which package is latest, what ran on the console, what is
built and unrun, which defect is open. It is the working copy, and it is
generated/updated round by round.

It is **not** the standard. It has drifted from the reference before — on
2026-11-25 its §2 carried v124 while the published reference still carried v118,
since synced — so a state fact read here is a local reading, not an authority on
design or method.

## 3. What this means in practice

1. Before a design or graphics step, read the reference — at minimum §1 (goal
   and graphics standard), §2 (focus), §3 (roadmap), §5 (decisions) and §9
   (graphics principles). Not the local copy of the same thinking.
2. The reference's graphics standard is not advice. §1 says every visualizer
   must reach modern real-time quality on this hardware — bloom, glow, depth,
   particles, lighting, shaders — and that a software-rendered result is **not
   acceptable** where a better method exists. §3 records that all eighteen
   looks were audited against it and all eighteen fail.
3. So "remake a visualizer" means the GPU path (Piglet ES2), not more drawing
   inside the software canvas. Software art can be tidier; it cannot reach the
   target.
4. Where the reference names a gate — for example that the LIQUID look port is
   its own decision and needs the owner's go-ahead — the gate stands. Ask.
5. When a round ends, the state goes into `MANIFEST.md`; the standard does not
   move.
