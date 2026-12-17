# Water math — LIQUID and RAIN

**Audited:** 2026-12-06, before the overnight relay.
**Source:** `rebuild/look.c` — `look_liquid_render` (LIQUID) and `scene_rain` (RAIN),
with the shared helpers `soft2`, `rim2`, `sstep`, `fmod1`, `hashf`, `ntex`, `mote`.
**Measured status:** `tools/look-witness.py` on 2026-12-06 compared 23 looks at
1920x1080 and 960x540: **23 identical, 0 changed, 0 accepted drift**. LIQUID and RAIN
are byte-identical to their accepted baseline frames at both canvases.

## Verdict

**No correctness defect was found, and no pixel-affecting change was made.** The water
is a closed-form, per-pixel stylized model, not a physical solver. It is domain-safe,
temporally stable, bounded in cost, and suitable for a fragment shader. The eight
accepted looks are locked; changing a coefficient now would be a regression against the
accepted witness, so the two artistic proposals at the end are for the Designer, not
applied.

- **Ripples:** sound. Two superposed outgoing radial wave trains, constant phase speed,
  linear decay, periodic crest profile that reaches zero at the phase seam.
- **Reflections:** sound as a planar mirror. The floor reflects the crown about the
  floor line with anisotropic foreshortening; the ring is the image of the crown's base
  circle, the only part of the reflected crown inside the frame.
- **Refractions:** **not physical.** There is no Snell law, no Fresnel term and no
  ray-marched refraction. "Through the water" is a caustic approximation: phase bands
  plus interior darkening. It is honest stylization, not optics.
- **CPU loops:** none unbounded. LIQUID's bead loop is seven fixed iterations inside a
  crown-sized box (~6.7% of the frame); RAIN draws one streak per column and one disc
  per bokeh cell, never per drop. LIQUID's only extra full-frame pass is the shared
  `kit_frame` grade.
- **Sampling:** all scene-scale features are resolved at 960. Two additive details sit
  at the sampling limit (RAIN streak cross-section and bead crown ring); see §5.

## 1. Coordinates and determinism

`fx = (x + 0.5) / w`, `fy = (y + 0.5) / h`, both in `(0, 1)`, with `fy` increasing
downward. The renderer is a pure function of `(fx, fy, a->t, a->band[], a->beat)`:
no `rand()`, no frame-to-frame state, no neighbour taps, no framebuffer feedback. That
is why the witness can demand byte identity and get it.

## 2. LIQUID — the crown

Constants: `CX = 0.500`, `BY = 0.300` (waterline), `FLOOR = 0.640`, `rad = 0.120 +
0.008 * beat`.

### 2.1 Crown sheet and tongues

For a pixel with `dx = fx - CX`:

```
u      = BY - fy                       height above the waterline
vn     = dx / rad                      -1..1 across the crown
sgn    = vn >= 0 ? +1 : -1
lean   = 0.35 * clamp01(u)             tongues lean outward as they rise
vshift = vn - lean * sgn
across = |vn|
fing   = 0.5 + 0.5 * cos(25.133 * vshift + 0.55 * sin(7.3 * vshift))
```

`25.133 = 8 * pi`, so `fing` has eight cycles across `vshift` and produces **nine**
crests. The inner `sin(7.3 * vshift)` is a phase wobble, so the crests are not evenly
spaced. `fing^2` is used for the crest weight, which sharpens the peaks and thins the
troughs.

Per-finger height and the top edge:

```
fh    = 0.60 + 0.70 * hash(floor(vshift * 4 + 0.5) * 17 + 5)
fvary = 0.70 + 0.50 * ntex(vn * 1.7 + 4, 3, 5)
ftop  = rad * (0.46 + 0.34 * fh * fvary * fing) * (1 - 0.10 * across^2)
ytop  = BY - ftop
```

The base is an ellipse, not a horizontal fence:

```
bxr   = clamp01(|dx| / rad)
ybase = BY + 0.36 * rad * sqrt(1 - bxr^2)
hfrac = (ybase - fy) / (ybase - ytop + 1e-4)
```

The wall is gated between the two smooth edges, so it is one continuous surface:

```
vis  = 1 - sstep(0.92, 1.06, across)
wall = vis * sstep(ytop - 0.001, ytop + 0.003, fy)
           * (1 - sstep(ybase - 0.003, ybase + 0.003, fy))
streak = ntex(across * 14 + 2, u * 2.2 - 0.30 * t, 6)
water  = wall * (0.18 + 0.58 * clamp01(hfrac) + 0.14 * streak)
lip    = rim2(fy - ytop, 0.0040 + 0.0032 * fing + 0.0018 * hi)
         * vis * (0.15 + 0.85 * fing^2)
foam   = rim2(fy - ybase, 0.010) * (0.55 + 0.45 * fing) * vis
```

`rim2(d, w) = max(0, 1 - |d|/w)^3`, so the crest has a smooth, zero-valued shoulder at
both edges; there is no hard line to alias.

The mouth is the far wall seen through the opening:

```
k       = (1 - across / 0.80) * (1 - clamp01(u / (0.44 * rad)))
caustic = rim2(fmod1(90 * u + 6 * across - 0.6 * t) - 0.5, 0.30)
```

The beads are seven fixed samples (`bk = -3..3`) inside the crown box, each with a
risen bead, a thin thread and a short tail. They are a frozen instant of the throw, not
simulated ballistic motion:

```
tt   = rad * (0.07 + 1.05 * hv)
bx   = CX + (0.25 * bk + 0.35 * tt * sign) * rad
by   = BY - tt - rise
bd   = sqrt((fx - bx)^2 + 1.9 * (fy - by)^2)
```

The `1.9` on the vertical term makes each bead about 6% taller than wide on a 16:9
screen, which reads as a falling drop rather than a circle.

### 2.2 Floor ripples

Below `FLOOR`, with `v = (fy - FLOOR) / (1 - FLOOR)`, `dy2 = fy - BY`:

```
pr     = sqrt(dx^2 + 9 * dy2^2)        y is stretched 3x: a floor seen at an angle
decay  = 1 - clamp01(sqrt(dx^2 + dy2^2) * 1.85)
wave   = rim2(fmod1(7 * pr - 1.15 * t) - 0.5, 0.30) * decay
wave2  = rim2(fmod1(4 * pr - 0.70 * t + 0.5) - 0.5, 0.34) * decay * 0.5
wob    = 0.60 + 0.40 * ntex(5 * fx, 5 * fy - 0.10 * t, 6)
```

Two trains, `k = 7` and `k = 4` cycles per unit radius, with `omega = 1.15` and `0.70`
cycles per second. The crest of a train moves outward at `omega / k` — `0.164` and
`0.175` units/s. Because the speeds differ by about 7%, the interference pattern beats
slowly instead of repeating. `fmod1(x) - 0.5` puts the phase seam at the far edge of
the profile, where `rim2` is already zero, so the wrap cannot draw a line.

The floor colour is the base tint plus the wave interference, the reflection, a seam
line and a caustic band:

```
caustic = rim2(fmod1(13 * pr - 4 * fy - 0.8 * t) - 0.5, 0.30) * decay * 0.25
refl    = rim2(rr - rad, 0.030) * (1 - v)^2 * 0.70
```

### 2.3 Reflection — why it is a planar mirror

The floor line is treated as a horizontal mirror plane. A point at height `fy` maps to
`ry = 2 * FLOOR - fy`; the crown's waterline at `0.300` maps to `0.980`. The vertical
distance in the reflected space is compressed by `1.55` for foreshortening:

```
sy = 1.55 * (ry - BY)
rr = sqrt(dx^2 + sy^2)
```

`rr = rad` is therefore the image of the crown's base circle, centred on the mirrored
waterline. That is the only part of the reflected crown that lands inside the frame:
the reflection of the crown's top (`ytop ~ 0.18`) would be at `~1.10`, off-screen. So
the ring is not an arbitrary decoration; it is the geometrically correct visible slice
of the mirror image. The `(1 - v)^2` factor dims it with distance down the floor.

### 2.4 Refraction — what it actually is

There is no refraction vector. The "looking through water" cues are:

1. the mouth's `k` term, which darkens the interior and adds `caustic` bands at
   `90 * u` per unit height;
2. the floor caustic at `13 * pr` with a `-4 * fy` directional term;
3. the crown's `streak` noise scrolling upward at `0.30` units/s.

These are caustic *approximations*. They are stable and cheap, but they are not
Snell's law, and the reflection has no Fresnel weight (constant `0.70 * (1-v)^2`).
Do not describe this model as physically based.

## 3. RAIN — the window

The pane occupies `x0 = 0.155 .. x1 = 0.845`, `y0 = 0.075 .. y1 = 0.845`; a four-term
`sstep` product builds the glass mask.

**Bolt.** A four-segment polyline from `(0.50, 0.02)` through `(0.46, 0.22)`,
`(0.52, 0.30)`, `(0.44, 0.46)` to `(0.47, 0.62)`. `seg_dist` returns the distance to
the nearest segment; `soft(d / 0.0030, 2)` is the core and `soft(d / 0.120, 1.6)` the
glow. The strobe is `0.18 + 0.82 * beat^2`.

**Bokeh.** Two cell layers, `16` and `10` cells across the pane, one disc per cell,
position and radius hashed per cell. The disc metric scales `dx` by `1.55`:

```
dd = sqrt(((gx - px) * 1.55)^2 + (gy - py)^2)
```

**Rain streaks.** One hash per column, never per drop:

```
cols = 150
gx   = (fx - x0) / (x1 - x0) * cols
h    = hash(floor(gx) * 37 + 5)
spd  = 0.35 + 1.05 * h
ph   = fmod1(9 * h + 1.4 * yy - 1.5 * spd * t)
seg  = sstep(0.30, 0, ph) * sstep(0, 0.010, ph)
thin = sstep(0.15, 0, |fmod1(gx) - 0.5|)
k    = thin * seg * (0.30 + 0.70 * h) * (0.85 + 1.10 * high)
```

A feature of constant `ph` has `yy = (ph - 9h + 1.5 spd t) / 1.4`, so it moves
**downward** at `1.5 spd / 1.4 = 0.375 .. 1.5` pane-heights per second. That is a
constant terminal velocity — correct for water on glass, which does not accelerate
without bound. The streak profile is a rigid band 0.29 phase units long
(`~0.207` of the pane height); its intensity is highest just above the band's upper
edge and falls to zero at its lower edge. The bright end is therefore the trailing end
and the bead layer is the head. This is a deliberate look, not a ballistic solve; see
§8.

**Beads.** A `30 x 18` cell grid, accepted when `hash > 0.72`, one bead plus a crown
ring per cell.

## 4. Domain safety — no NaN, no division by zero

Every square root is either a sum of squares (always `>= 0`) or the ellipse
`1 - clamp01(|dx|/rad)^2` (in `[0, 1]`). The bounded divisors:

| expression | lower bound |
|---|---|
| `dx / rad` | `rad = 0.120 .. 0.128` |
| `(ybase - ytop + 1e-4)` | `~0.16` (ytop `<= 0.25`, ybase `>= 0.30`) |
| `soft2` / `rim2` widths | `>= 0.003` |
| `sstep` widths | minimum `0.004` (`ytop` edge); no zero-width call |
| `seg_dist` | guarded by `len > 0 ? ... : 0` |
| `soft` | `q = 1 + k d^2 >= 1`, so `1/(q q)` is finite |
| `fmod1` | `v - floor(v)`, finite for finite input |
| `mote` | `fmodf(hash + t * speed, 1.0)`, positive modulus |

`hashf` multiplies by `2654435761u` and masks to 16 bits, so it cannot overflow in a
way that affects the result. `fast_cos` is a 4096-entry table (`cos(TAU i / 4096)`)
indexed with `& 4095`; worst-case quantization is two table steps,
`2 * 2*pi / 4096 ~ 3.1e-3` rad. Through `fing` and `ftop` that is under **0.12 px** of
height error at 1080, i.e. invisible.

## 5. Sampling at 960 and 1080

The highest scene frequencies, measured in screen pixels at 960x540:

| term | period / width at 960 |
|---|---|
| crown crest `rim2` | half-width `0.004 .. 0.009` in fy -> 8 .. 17 px full band |
| mouth caustic (`90 u`) | ~10.7 px per cycle, band ~3.2 px |
| floor caustic (`13 pr`) | ~27 px per cycle near the axis |
| floor wave (`7 pr`) | ~46 px per cycle near the axis |
| `streak` noise (6 cells) | ~160 px per cell |

So the LIQUID scene has no scene-scale subpixel texture. The two terms at the sampling
limit are both in RAIN and both additive:

1. **Rain column cross-section.** `0.30` of a cell; a cell is
   `0.69 * 960 / 150 = 4.42 px`, so the streak is **1.33 px** wide at 960 and 2.66 px at
   1920. It is fixed in x, so it does not shimmer at a fixed canvas, but it will beat
   against a non-integer upscale (for example 960 -> 1080). This is the first term to
   widen if the app ever scales the frame.
2. **Bead crown ring.** `soft((dd - 0.055) / 0.014, 2)` in cell units: a half-width of
   about `0.014` cell = **0.31 px** at 960 (0.62 px at 1920). It behaves as a faint
   additive halo around the bead rather than a resolved ring.

The LIQUID bead `1.9` and bokeh `1.55` x-scales are aspect approximations against the
true 16:9 value of 1.778. `1.9` reads as a vertically stretched drop (intended);
`1.55` makes bokeh discs 15% wider than tall. Both are accepted art, not geometry
errors.

## 6. GPU fragment-shader suitability

The model is already written in fragment-shader shape:

- pure per-pixel function, no neighbour reads, no framebuffer feedback, no state;
- no `rand()`, no time integration; `t` enters only as a phase;
- constant-trip loops only: 7 beads, 2 bokeh layers, 4 bolt segments;
- branches (`|dx| < 1.18 rad`, `fy < BY`, `fy > FLOOR`, `near > 0.01`) cover large
  contiguous screen regions, so warp divergence is limited and spatially coherent;
- `hashf` is integer multiply/xor, ideal for a shader; `ntex` is one bilinear read of a
  64x64 sheet, which becomes a small texture or a procedural value-noise call;
- `fast_cos`'s LUT becomes a real `cos()` in GLSL; the difference is under 0.12 px of
  geometry, so the look is preserved (not bit-identical, because the CPU path
  quantizes).

No GPU execution of this math exists. The PS4 GPU app is the Synthwave scene, a
different shader; this section is a static suitability argument, not a hardware result.

## 7. CPU loops and cost

- **LIQUID** is a hand-written renderer: one scene loop plus `kit_frame`, a second
  full-frame grade/vignette/dither pass over the 8-bit buffer. At 1920x1080 that second
  pass is 2,073,600 pixels with three `rolloff` rationals each. The scene loop's bead
  loop is seven fixed iterations inside a box of roughly
  `2 * 1.18 * rad = 0.28` width by `~0.24` height (~6.7% of the frame); outside that
  box the cost is zero. The renderer's own comment records 254 ms at 1920 before the box
  and 171 ms after, on the host.
- **RAIN** goes through the `scene_render` shell, which fuses grade, vignette and dither
  into the same pixel loop: one pass, no second buffer read. It costs four segment
  distances (four square roots), two bokeh square roots and one bead square root per
  pixel inside the glass, and essentially nothing outside the pane.
- **No per-drop loop exists in either scene.** Droplets and bokeh are looked up by cell,
  not searched. `mote` is O(1): one cell, one `sqrtf`.

## 8. Findings for the Designer

These are recorded, not fixed. Each changes accepted pixels and therefore needs a new
witness frame and a new accept:

1. **LIQUID's reflection is geometrically correct but almost extinguished.** The ring
   sits at `fy ~ 0.98`, where `(1-v)^2 = 0.0031`; its peak contribution is about
   `6/255` at the upper arc and under `1/255` at the centre. The math is sound; the
   weight is simply very conservative. If a visible mirror is wanted, move the weight
   to peak at the mirrored waterline, not at the floor seam.
2. **RAIN's streak taper is inverted for a falling drop.** Intensity is highest at the
   upper (trailing) end and falls to zero at the lower (leading) end. It reads as a
   draining film; ballistic realism would put the bright head at the bottom. The bead
   layer currently supplies the head.
3. **RAIN's bolt stroke is anisotropic.** `seg_dist` works in normalized `fx/fy`
   without the x-scale used elsewhere, so at 16:9 the stroke is about 1.78x wider than
   it is tall. It reads as a soft glow, but it is not an isotropic line.
4. **RAIN's finest terms are at the sampling limit** (streak 1.33 px, crown ring
   0.31 px half-width at 960). They are stable at a fixed canvas and are the first
   terms to beat under scaling.
5. **LIQUID pays a second full-frame pass** (`kit_frame`). Fusing it into the scene loop
   would change quantization order (the shell grades 8-bit values), so it is a pixel
   change, not a free optimization.
6. **No physical refraction or Fresnel exists.** The caustics are phase bands. Keep the
   language honest: stylized, not physically based.

## 9. Proposal queue (not applied)

| proposal | change | cost |
|---|---|---|
| Visible floor reflection | weight the ring by distance from `fy = 0.98`, not from `FLOOR` | re-render + accept LIQUID |
| Ballistic rain taper | swap the `seg` gates so the bright end leads | re-render + accept RAIN |
| Resolution-safe rain | scale `cols` with canvas width so the cross-section stays >= 2 px | re-render + accept RAIN at 960 |
| Isotropic bolt | multiply `fx` differences by `w/h` inside the bolt distance | re-render + accept RAIN |
| Physical refraction | add a small pseudo-Snell offset to the floor caustic lookup | blueprint first; new look or re-accept |
| Fused LIQUID grade | grade before the 8-bit store, as `scene_render` does | re-render + accept LIQUID |

## 10. Provenance

- **Measurement:** `python3 tools/look-witness.py`, 2026-12-06 — 23 compared, 23
  identical, 0 changed, 0 accepted drift. Both LIQUID and RAIN are `same` at 1920 and
  960.
- **Baseline:** `files/design/baseline.json`, MD5 `7807692609fdc9d61540721865d1c0fc`,
  8 accepted / 15 captured / 0 not baselined.
- **GPU package:** `gpu-proof/gpuvis/GPUVIS00001.pkg`, MD5
  `23c0e3471ce3d63b54451f82618e5ca8` — untouched by this audit.
- **Not measured:** console frame time, thermals, or a rendered GPU frame. The host
  witness is a determinism and regression check, not a console result.
