---
name: logotype-hierarchy
description: Decide which line of a product lockup leads, and prove it with a size ratio instead of taste - scale, weight, case, colour and tracking, the tracking inversion, and the descriptor rules. Use when a name reads as a caption under its own descriptor, or when two lines compete.
---

# Making one line lead

This exists because the app's own name shipped as a 20 px tracked caption above a
60 px descriptor, and the owner's verdict was "ULTIMATE is not emphasized enough".
The fix is a number, not an opinion.

## The ratio

- **1.0-1.2x** - two lines fighting. Neither leads; the eye reads co-brands.
- **~1.5x** - clear hierarchy.
- **2x or more** - emphatic; the large line is the mark.

Set the intended lead line first, then derive the other from the ratio. Do not
"balance" two lines to similar sizes and hope weight fixes it.

## The levers, in order of efficiency

1. **Size** - cheapest and strongest.
2. **Weight** - reinforces size without going much bigger.
3. **Tracking** - big type tight, small caps open. Inverting this is the usual
   way a lockup goes soft: a widely tracked word reads diffuse, a cramped caption
   reads cheap.
4. **Colour** - support only, never the sole cue.

Use size plus one reinforcing lever. Turning every lever up at once shouts.

## The descriptor

A supporting line below a larger name takes roughly **0.4-0.5x the lead size**,
open tracking (about +0.06 em, i.e. 6-7 design px at 24 px), and a quieter colour
than the lead - still above 4.5:1. It names the category; it does not compete.
The lead line is the name, the descriptor is the sentence "what it is".

## The app's numbers, as built (v152)

- `ULTIMATE` raised steel, **60 px**, tracking +4, kerned dilation.
- `PS4 MEDIA PLAYER` **24 px**, tracking +7, ice blue `{128,170,214}`.
- Ratio **2.5x**. LED bar 3 px at y=116 under the descriptor, band hairline y=140.
- Header band 140 px; the lead starts at y=14 so the block is optically centered.

## Check before handing it over

- Squint at 1080 and 540: the lead line must be the first thing the eye lands on
  after the content, and at 540 the descriptor must still read as words.
- Cover the descriptor: the lead alone should still say whose app this is.
- Cover the lead: if the descriptor alone still looks like a logo, the hierarchy
  is not doing its job.
- Name the ratio in the report. "Bigger" is not a measurement.

## Where this hands off

- **From:** `ps4-wordmark-lettering` — the letters exist before their ranking does.
- **To:** `ui-screen-authoring` — the lockup is placed and sized by the screen, not by the lettering pass.
- **The join:** a name shipped as a caption under its own descriptor (v151) because every element was set at one weight and nothing was allowed to lead.
- **Stop:** two sizes checked at 960x540: the lead line must still win at the floor. A third size means the lockup is doing two jobs.
