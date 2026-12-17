# Asset pipeline — generated pieces, composited exactly

The owner's instruction, 2026-11-25: use other image models to make the build
better, the way a studio buys art. It is now part of the project's method.

## The principle

**Never render a whole screen with an image model. Build the screen from
pieces.** A generated screen loses its typography, its spacing and its button
geometry — the drawn reference above shows exactly that: beautiful room,
gibberish labels, seven buttons where four belong.

So:

1. **Art comes from the image model** — one piece per door, one per section
   header, one per placeholder, always with no text in it, always the same
   lighting direction and the same palette so the pieces read as one product.
2. **Layout, type, spacing, focus, buttons come from code** — the token set in
   `docs/DESIGN-PROCESS.md` and the component list, composited in exactly.
3. **The pieces are stored as files** under `assets/`, named for their slot, and
   every mockup and every screen draws from that set so nothing is invented twice.

The test for any screen: it must say **ULTIMATE PS4 MEDIA PLAYER** where the
original design said it, keep the emblem and its placement, keep the button
layout, and look seamless — no seam between generated art and drawn chrome.

## Standing quality bar (owner's words)

Breathtakingly, beautifully put together and seamless. It has to look like one
object, not a collage. If a piece looks pasted on, it is wrong, whatever it cost.

## Checklist for the remaster round

### Assets (generated, no text, consistent light)
- [ ] door-pictures — rain-lit photo collage
- [ ] door-music — vinyl and live waveform
- [ ] door-videos — film disc, lens flare
- [ ] door-files — drive stack, running progress
- [ ] door-settings — machined gear, soft light
- [ ] door-dedication — credits sigil
- [ ] room-floor — wet reflective floor with circuitry
- [ ] room-haze — smoke plate for the background
- [ ] icon-remaster — v100 vault box, every detail kept, every quality raised

### Composition (code, exact)
- [ ] home: six doors, wordmark, caption, button strip, emblem placement
- [ ] pictures: thumbnail grid, focus ring, footer buttons
- [ ] music: tabs, rows, art column
- [ ] videos: resume strip, file rows
- [ ] files: two panes, progress strip, action strip
- [ ] settings: labelled rows, inline values
- [ ] dedication: credit columns, GitHub slab
- [ ] icon at 512 px and 160 px beside the v100 original

### Gates before anything ships
- [ ] every screen legible at ten feet
- [ ] one button component, used everywhere
- [ ] `ULTIMATE PS4 MEDIA PLAYER` present and placed as the original had it
- [ ] emblem untouched, icon from the owner's own file
- [ ] visualizers bound to the bands, originals restored beside the remakes
- [ ] `make check` green, package built only after the owner says build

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

## Icon: approved (owner, 2026-11-25)

`design/icon-v7-1024.png` (with 512 and 160) is the icon the owner approved. It
was reached by chaining image-to-image passes, each changing one thing:

1. v3 — photoreal pass: the object rendered as a photographed thing.
2. v4 — density pass: bolted corners, layered hex panels, raised chrome type.
3. v5 — light pass: interior flooded blue, spill into recesses and bolt heads.
4. v6 — plasma pass: leaking arcs off the neon, thick side walls on the type.
5. v7 — balance pass: plasma even around the emblem, crackle replaced by clean
   falloff.

The method is the reusable part: **keep the previous render as the input and ask
for one change at a time**, naming the detail that must not change. Shipped
`sce_sys/icon0.png` is still the old one until the next build.

## Still to make with the same method (the rest of the set)

- [x] contact-sheet plates, cropped into tiles — DONE: `sheet-photos.jpg`
  feeds the Pictures grid (15 tiles), `sheet-albums.jpg` feeds the Music row
  wells and the Videos thumbnails and continue cards. One 1024 px sheet per
  kind, nine frames, cut by `_cell()` and pasted with `album_cell()`; a frame is
  never reused inside one screen.
- haze plate for the air above the floor
- visualizer key art for the Visualizer entry point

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
