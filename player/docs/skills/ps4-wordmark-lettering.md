---
name: ps4-wordmark-lettering
description: Set the product name as lettering instead of type in caps - dilated weight, a measured per-pair kern table, a steel extrusion stack, and the tests that keep it readable at 960x540. Use before changing the masthead lockup or drawing any fixed string as a mark.
---

# Lettering a fixed name

A name that never changes is not text: its spacing, weight and depth can be tuned
for that exact string. This is the order to do it in, and the two failures it
exists to prevent - both shipped here.

## Failure 1: faked weight

Drawing a glyph twice at +1 px is not bold. It doubles every edge and smears the
counters - the doubled image every type reference warns about. Real weight is a
**dilation**:

```c
for (d = -bold; d <= bold; d++)     /* BRAND_BOLD = 1 */
    ui_text(r, x + d, y, step, one, c, 0);
```

Horizontal offsets only. Vertical stems gain the weight, horizontals stay light,
which is what a bold cut does. Measure it: stem width should land near 1.5x the
body font's stem at the same cap height, and no counter may close.

## Failure 2: uniform tracking on a fixed string

Uniform tracking is for sentences. A wordmark gets a per-pair table, one value per
character position, added after that character's advance (`brand_word`,
`brand_w`, `k_brand_kern` in `src/ui_app.c`).

Then measure the render instead of trusting the eye:

```python
from PIL import Image
im = Image.open('home.png').convert('L').crop((90, 10, 720, 120))   # the word band
w, h = im.size; px = im.load()
cols = [sum(1 for y in range(h) if px[x, y] > 150) for x in range(w)]
runs, start = [], None
for x, c in enumerate(cols + [0]):
    if c and start is None: start = x
    if not c and start is not None: runs.append((start, x - 1)); start = None
print([runs[i+1][0] - b - 1 for i, (a, b) in enumerate(runs[:-1])])
```

Target rhythm at 60 px cap height: **diagonal/open pairs 3 px** (P-S, S-4, L-A,
A-Y), **straight pairs 5-6 px** (M-E, E-D, P-L, Y-E, E-R), **word spaces 17-18**.
A gap of 1-2 px is letters touching - that was shipped once and only the
measurement caught it.

## The stack, back to front

Two flat cast shadows (2 px at 110 alpha, 5 px at 60 - a 10 px offset reads as a
sticker hovering); `depth` extrusion steps ramped from near-plate navy
`{10,20,36}` to the cold edge `{44,70,108}`, each at `x+i+1` so its right edge
lands under the dilated face; a 1 px rim light at `y-1`, `{216,237,255}` at 180;
the face `{234,241,249}` dilated; a 1 px shade at `y+1`, `{148,170,196}` at 130.
One light from the upper left for rim, extrusion and shadow alike.

## Tests

- 1920x1080 and 960x540, at 1x and 2x, in the real frame - never on a large master.
- Depth in design units, so 6 px becomes 3 px at 540 rather than a hairline that vanishes.
- The face alone must still carry the word with the depth ignored (squint, blur, thumbnail).
- Face contrast against the room must clear 4.5:1, measured against what is directly behind it.

## What this cannot do yet

A multi-stop steel ramp through the face, a clipped inner bevel and a custom-drawn
numeral all need a glyph mask buffer: rasterise once into 8-bit coverage, paint a
vertical ramp through the mask, take `M & ~M_up` for the top bevel, bake the lockup
into one texture. Until that exists, do not claim a metal face - claim an extruded
face with a rim light.

Budget: 12-15 glyph passes per frame. Past that, bake it. Nothing here proves the
console: the 3 m look on the television is the only verdict.

## Where this hands off

- **From:** `design-system` — the type tokens and the accent the lettering will use.
- **To:** `logotype-hierarchy` — the letters exist, then one line is allowed to lead.
- **The join:** the doubled-image fake bold and the 1 px L-A gap this project actually shipped, both from adjusting a render instead of the letterform.
- **Stop:** readable at 960x540 with the kern table measured. Stop when the pair table is complete, not when it looks close.
