# Skills trial, 2026-11-29 (v171 -> v173)

Run because the owner asked for it directly: *"test as many skills as you can to
see what if anything can push this even further ... and update everything ...
including any skills learned along the way."* This is the record of what was
loaded, what fired, and what changed because of it - the discipline the
`adapting-skills` skill requires, written the same turn the skills were used.

## What was exercised, and what it changed

| skill | fired? | the change it produced |
|---|---|---|
| `theme-authoring` (tree) | **yes** | widened the palette contract: `acc2`/`acc3`/`lip` roles, no literal colour in a screen, and the light room built as a material rather than an inversion |
| `ps4-screen-render` (tree) | **yes, on a failure** | a stale `build/host_shot` rendered an old screen while `make shots-host` was failing silently; the skill now carries the exit-status and string-in-the-shot rules |
| `critique-loop` (account) | **yes** | the gate was widened from "text on the room" to "text on room and both cards", which failed three real cases immediately |
| `definition-of-done` (account) | **yes** | the round closes on `make three-green` x3 with identical digests, not on a rendering |
| `build-proof` (account) | **yes** | build id read back from `eboot.bin` before a package was copied; the same discipline applied to pixels caught the stale render |
| `crossing-gate` (account) | **yes (v172)** | `docs/REMOTE.md` states per-claim status instead of asserting the network works |
| `ps4-net-http-ssl` (tree) | **yes (v172)** | stack bring-up order and the "bad pool id looks like everything is broken" trap |
| `ps4-app-install-tiles` (tree) | **yes (v172)** | self-install path built on the real `SceAppInstUtil` signatures, with the PS5 recipe explicitly not copied |
| `notes-system` (account) | **no change** | the notes already end in decisions; nothing new to add |
| `ps4-screen-critique` (tree) | **confirmed** | the 960 floor check is already routine; it caught nothing this round |

Nothing was retired: every skill that fired produced a named change, and none
produced nothing twice.

## New knowledge that came out of it

- A palette that passes on the background can fail on a card surface; measure
  against every surface a role is drawn on, not the one it was designed against.
- A light theme needs a lip/material role, not inverted alphas. That is now part
  of `theme-authoring` rather than a paragraph in a design document.
- A render is evidence only when the link that produced it exited 0 and the shot
  contains a string from the new source. Written into `ps4-screen-render`.

## About the owner (folded into MANIFEST.md section 9)

- He wants the loop to close without him: logs should arrive, updates should
  install, and a package should exist because it is known to work.
- He asks for the factual basis, not reassurance. "What is the factual basis
  otherwise this is a waste of time" is a standing requirement.
- He reads volume as evasion. Work shown as artefacts and measurements, not
  paragraphs.
- "Fix it, fix everything" means finish the whole named job in the turn, with
  what could not be verified stated plainly at the end.
