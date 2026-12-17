# Themes: seven rooms, one shell

Written 2026-11-29 with v171, extended with v173. The shipped rebuild had exactly one look - the
Settings row that said "Theme Midnight" was a label with nothing behind it until
v168 replaced it with real state. This is the build that makes the label a
control.

## The seven

A theme here is **a room**, not a hue shift: the background gradient changes,
and the surfaces, text levels and accent all move together so the screen reads as
a place. The palette roles are `bg_top`, `bg_bot`, `surf`, `surf2`, `raise`,
`txt`, `sub`, `mute`, `acc`, `acc_d`, in `rebuild/theme.c`.

| theme | the room | text | sub | micro | accent |
|---|---|---|---|---|---|
| Midnight | cold teal-black, the build every earlier version shipped | 14.8 | 6.7 | 4.8 | 10.1 |
| Ember | warm brown, low and lamplit | 13.7 | 7.0 | 5.7 | 7.8 |
| Forest | deep green, moss and dark wood | 13.2 | 7.2 | 5.9 | 8.4 |
| Coast | navy night water, cool blue accent | 14.1 | 7.1 | 6.0 | 7.0 |
| Rose | plum and dusty rose | 14.1 | 7.2 | 4.8 | 7.0 |
| Mono | neutral grey, white accent - no hue at all | 17.2 | 9.9 | 6.4 | 17.2 |
| Daylight | paper and ink, deep-green accent - the light room | 15.0 | 6.7 | 5.9 | 5.4 |


Those numbers are the *worst* case across the room and both card surfaces,
because v173 widened the gate to check all three. Before that widening, Ember's
micro read 5.1 on the room and only 4.38 on a card - a real failure the old
gate could not see.

The four numeric columns are WCAG 2.1 contrast against that theme's `bg_bot`,
computed from `rebuild/theme.c` by `tools/check-contrast.py`, which fails
`make check` below 4.5:1. AA for body text is 4.5; every theme clears it with
margin, and Mono is the high-contrast choice.

## How it is chosen, and where it is kept

- **Settings -> X** cycles to the next theme; the row shows its name, the log
  says `ui: theme=Ember (2/6)`.
- The choice is written to `config.ini` as `[ui] theme` (0-6) and read at boot,
  logged as `theme: Midnight (1 of 6)`. It survives a restart.
- Every screen redraws on a theme change because the theme index is part of the
  still-frame hash; without that, a paused player would keep the old room until
  something else moved.

## The light room, and why it needed a role

v171 shipped six dark rooms and named "no daylight theme" as the gap, because
the shell's hairlines and highlights were white at low alpha and would vanish on
paper. v173 closed the gap properly instead of labeling it: the lip is now a
role (`lip`), white on a dark room and ink on a light one, so the same drawing
code works in both. Daylight also uses a deep green accent rather than a bright
one - a saturated accent on white loses contrast, which is the mistake a naive
inversion makes.

Still deliberately not built: per-element overrides and a live theme validator.
`docs/THEME-RECIPE.md` describes those for the old player; they are not in the
rebuild and are not claimed.

**Per-element overrides and a live theme validator.** `docs/THEME-RECIPE.md`
describes those for the old player; they are not in the rebuild and are not
claimed.

## The old player's skins are a different set

`src/ui.c` still carries six skins (SMOKE, AURORA, FILM, NEON, OBSIDIAN, COAST)
with a bake step and a concept id per skin. Those belong to the pre-rebuild app
and are checked separately by `tools/check-contrast.py`. The rebuild's six are a
palette table read by `screens.c`; they share the names' spirit, not the code.
Where the two disagree, the shipped app is what a person sees, and
`docs/THEME-RECIPE.md` is the older design record.

## Adding an eighth

1. Add one row to `k_themes[]` in `rebuild/theme.c` - thirteen hex values, name
   first: background top and bottom, two card surfaces, raise, text, sub, micro,
   accent, dark accent, second accent, third accent, lip. Keep the row's shape; the contrast tool parses it.
2. Run `python3 tools/check-contrast.py`; text, sub, micro and all three accents
   are checked against the room and both cards, and a lip invisible on both
   fails. Bump the expected theme count in the tool when you add one.
3. `make -C rebuild shots-host` and render it:
   `SHOT_THEME=6 ./build/host_shot 960 540 out/t6` - look at Home, Library and
   Settings before believing it.
4. The Settings row, the config range and the log line pick the new row up with
   no further wiring; `theme_count()` is the range.

## The colour wheel (v176)

Seven rooms was the wrong ceiling, and the owner said so: *"just make it so you
can change it with a color changing wheel so you can pick every color instead of
just seven."* The seven stay as starting points; the wheel is the control.

Cross on Settings opens it. **Angle is hue, distance from the centre is strength.**
The pick is live - the Settings screen behind the panel is already wearing it -
and Cross keeps it, Circle puts back whatever was there.

What the wheel does to the palette: it rotates every accent by the same angle
from the room's own accent and scales its saturation, so the three accents keep
their relationships instead of collapsing into one colour. Hue and strength are
free; **brightness is not.** Each accent is walked in value until it clears
4.55:1 against both card surfaces, and when value is spent (a saturated blue on
a dark card tops out near 2:1) it gives up saturation rather than readability.
The swatches beside the wheel show the result, not the request.

`tools/check-contrast.py` proves that rule over the whole surface: 7 rooms x 120
hues x 5 strengths x 3 accents = 12,600 picks, every one at or above 4.5:1. The
gate fails if the C and Python versions of the rule ever disagree.

Stored as `[ui] hue` (-1 = the room's own accents) and `[ui] sat`, so a custom
colour survives a restart. `docs/THEMES.md` §"Adding a room" is unchanged: a new
room still only needs its ten roles, and the wheel works on it automatically.

## Style: rooms, drift and decorations (v177)

Colour had its own page after v176; the owner asked for the whole look to have
one: *"the colored scheme themes should have their own option with subsettings
... a customized app screen where you can customize the theme by adding
different elements."*

Cross on Settings now opens **Style**, six rows, no deeper menu:

| Row | What it does |
|---|---|
| Room | the eight rooms, left/right |
| Colour | the wheel, left/right nudges hue 6 degrees, Cross opens the full wheel |
| Colour drift | Off / Slow (24 s a turn) / Faster (8 s) - the RGB setting |
| Decoration | 18 stickers; Cross opens the gallery |
| Motion | Still / Drift / Bob |
| Start fresh | back to Midnight, no wheel, no sticker, drift off |

**Decorations** are silhouettes from `rebuild/decor.c`, not images: heart, cat,
flower, balloon, googly eyes, music note, sparkle, party hat, ghost, bat,
pumpkin, skull, snowflake, tree, gift, egg, lightning, ring. Five packs - Cute,
Funny, Scary, Holidays, Shapes - because "anything" is not a menu. They are drawn
behind the cards at a low alpha, so no label can ever be covered, and they drift
or bob slowly. Scary things arrive only if someone picks Scary.

**The drift** moves the hue only, through the same pick as the wheel, so the
4.5:1 rule holds while it turns. At ten steps a second and 24 seconds a turn it
is a slow wash, not a flash - no area of the screen changes brightness more than
three times a second, which is the photosensitive threshold the project holds.

**Plain** is the eighth room: neutral surfaces and grey accents, so the wheel or
the drift is the only thing that puts a colour in it. A plain theme that cannot
be blue is not plain, it is stuck.
