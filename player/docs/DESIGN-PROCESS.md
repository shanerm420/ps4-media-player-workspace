# Design process and standing direction

The owner's briefs, recorded so they carry into every session. Where this file
and a later instinct disagree, this file wins until the owner changes it.

## Standing rule: remaster, never redesign

Same thing. Every detail kept. Nothing simplified, nothing replaced with a new
concept or metaphor, nothing "cleaned up" by removal. Quality is raised only:
materials, lighting, depth, precision. The references are the Kingdom Hearts
remasters, Diablo II Resurrected, Destroy All Humans — same product, rebuilt to a
modern standard. If the urge to reinvent appears, stop and remaster instead.

## The feel

Cyberpunk meets hippie-futuristic: trippy, stoner-cool, sleek, hard clean lines,
ultra clear. Many themes blended in ways not seen before. Groundbreaking depth.
It should be awe-inspiring, not safe and not minimal. This applies to the whole
build — home screen, menus, lighting, motion, materials — not only the icon.

## The icon

- The icon is the owner's artwork. Start from the v100 vault box: chrome frame,
  blue neon, ULTIMATE above, the PS4 emblem centred, MEDIA PLAYER below.
- **Never redraw the PS4 emblem.** Keep the layout, keep every detail, keep
  contrast and legibility, and keep the vault reading as a door.
- The upgrade is quality only. Deliver at 512 px and 160 px beside the original
  v100 reference so the owner can compare original against remaster directly.
- Rejected and not to be re-proposed: the earlier icons, D1 A/B/C (the Door,
  Ajar, Aperture) and the hybrid.

## The application

Six destinations, one home: **Pictures, Music, Videos, Files, Settings,
Dedication**. Dedication is a first-class screen (credits, resources, thanks,
Shane's GitHub) with the same polish as the rest.

Controller-first, non-negotiable: d-pad and left stick move, Cross selects,
Circle back, Triangle options, Square secondary, shoulders page, triggers fast
scroll/seek, Options menu. One focus at all times, spatial navigation that never
traps, focus remembered on return, PlayStation glyph hints on screen, and no
input that ever needs a keyboard or mouse. Text entry uses an on-screen keyboard.

Television rules: 1920x1080 grid, safe-area margins for overscan, large type and
targets, high contrast, readable at ten feet, one spacing system, one motion
timing set, eased motion. Long names, huge folders and missing artwork are
designed for, not survived.

## Working method

1. Study proven solutions first (PS4 system UI and Media Player, PS3 XMB, Kodi,
   Plex, Jellyfin, Netflix, Spotify, Apple TV, Windows Media Center, Steam Big
   Picture): note what works, what fails on a television, what to borrow.
2. Adopt what is already solved; skip steps that do not move the build forward.
3. Decide fast, record the reason in one line, move on.
4. Merge into one coherent design rather than stacking features.
5. **Design only until the owner says build.** No packages before that.
6. Review my own work before presenting it, and log every lesson here.

## Deliverables, in order

1. One-page reference comparison: what to borrow, what to avoid.
2. The merged layout decision: home plus each of the six sections, one reason each.
3. A screen map with the controller path between every screen.
4. The shared component and design-system list (tile, row, card, button, list,
   grid, dialog, toast, progress bar) plus motion rules.
5. The states table per screen: empty, loading, populated, error, no permission,
   no storage found, very large library, long-running operation.
6. Only then: 1080p mockups of home and one screen per section for review.

## What the owner reported, and what it means

- **Buttons are ugly and were never redesigned; there is no uniformity.** The
  picture screen's placement is right; every other screen is wrong. Fix by
  deriving one button treatment from the picture screen and using it everywhere.
- **Navigation is broken**: the user cannot get past Videos when moving over
  Pictures. Blocking, fixed before anything cosmetic.
- **The icon was changed without permission.** The owner's mark is the only mark.
- **Visualizers drifted**: keep the new looks, restore the old ones beside them,
  give every look a distinct name, add the variants that make sense (several
  SCOPES, one old-style and one new-style WAVEFORM), and **bind every look to
  the music** — a look that ignores the bands is not a visualizer.
- **The project no longer looks like the same project.** The remedy is the
  remaster rule above, applied to every screen, not a new direction.

## Performance

Native 1080p, stable 60 fps, 16.6 ms budget, measured on target. Quality comes
from technique, not resolution: PBR materials, linear lighting with a filmic tone
curve, HDR internally where the runtime allows, bloom, depth, particles, and
baking where an effect cannot fit. Anything that breaks 60 fps is scaled back,
made cheaper, or baked — and the trade-off is logged.

## The look has its own name: **Vault** (owner correction, 2026-11-25)

Not cyberpunk. It borrows nothing from that franchise — no Night City, no
corporate dystopia, no borrowed props — and the word is not to be used as the
name of the style again, in notes or in image prompts.

**Vault** is this project's own identity, and it is described by materials and
light rather than by a genre label:

- **Materials:** brushed chrome and anodised aluminium, wet lacquer, frosted
  glass, machined seams that read as a door rather than a decoration.
- **Light:** one cold blue key from upper left, one warm amber fill, deep clean
  blacks that stay black, bloom that only ever comes off a light source.
- **Structure:** hard clean lines, precision chamfers, generous negative space;
  ornament earned by function, never sprayed on.
- **Warmth:** the hippie-futurist half — soft caustics, organic glow, hand-made
  imperfection in the textures — keeps it from turning cold and corporate.
- **Rule:** if a frame could be mistaken for a still from someone else's game,
  it is wrong. It should look like this product and nothing else.

Image prompts therefore describe chrome, glass, light and subject, and never name
a franchise or a genre.

## Dancers are people (owner, 2026-11-25)

The performers in DANCE, DANCE 2, DANCE 3 and RAVE DJ must read as **actual
people dancing**, lit like a real body in a real room — shoulders, hips, weight,
cloth, skin, hair, rim light. Stick figures, wireframes, mannequins, robots and
silhouette cut-outs are not acceptable and are not a placeholder for later.

How that is built with the generation method:

1. A generated **pose sheet**: one photoreal performer cropped head-to-toe,
   repeated across nine cells in nine different dance poses, shot in a dark
   studio on black with a strong blue rim and a warm fill, so every cell keys out
   cleanly against the world plate.
2. The same rig on a second sheet for a second body (different build, different
   wardrobe) so DANCE and DANCE 2 are not the same person.
3. Code takes a cell, keys it by its own luminance (additive over black leaves
   the background transparent), and animates by cross-fading between adjacent
   poses on the beat. The music drives which cell is shown and how fast.
4. Rim light is re-applied in code from the current beat so the body always looks
   lit by the world it stands in, not pasted on top of it.

The pose sheet is the AI's job. The pose *sequencing* is code's job, driven by the
audio. Neither substitutes for the other.
