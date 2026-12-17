# Owner notes, taken down as asked (2026-11-26)

Written the moment they were said, so they are not lost in a long thread. These
are the owner's words compressed, not my interpretation.

## 1. The Smokey background comes back
"The Smokey background" is the baked room in `src/ui.c`: fractal-noise smoke,
two volumetric shafts, a vignette, drifting a few pixels a second. It was never
deleted. The rebuild's new layer painted an opaque gradient over the top of it
on every screen, so it was covered, not gone.
**Done:** `ui_bg_paint()` in `ui.c` paints the room at any canvas size, called
from `begin()` in `ui_app.c` on all five screens. A blended veil keeps the type
readable and a soft band darkens the spine.

## 2. Breathtaking and all-inspiring
The room must be the thing you notice first, not wallpaper. The smoke is now a
full-screen subject again: it moves (drift + slow shafts), it has depth (vignette),
and the veil means it never fights the words. Measured against the charter: the
room is still one baked blit plus two blended fills per frame, so it costs a
fraction of the 33.4 ms chrome budget.

## 3. Everything proportionate
Complaint: "now everything looks off". Two concrete causes, both fixed or listed:
- The emblem was 700x219, larger than any other object on home. Now 560x175 at
  (890, 424), sitting under the counts and clear of the card below.
- The nav sat on the brightest part of the cloud, with the active pill's plate
  reading as a black hole. The spine band gives it a field of its own.
Still open, and needing a decision: the title block (H1 + counts) is 40 px from
the stage's top while the card below sits 176 px off the bottom - the two
margins are not related to each other. Say if that is what reads as "off".

## 4. Is there a skill for building media players?
No. The eighteen installed skills are PS4 *platform* skills - package build,
decoder, pad input, paths, dialogs, browser, GPU, console loop, plus method
skills (render, critique, look review, sanitizer, brief). None of them knows
what a media player should look like. They bind **how to check** a screen, not
how to design one. The design authority is the charter plus the ledger.

## 5. Standing asks still not started
- The CONTINUE strip on home (needs a yes: it makes the app remember what was
  played, writing three `config.ini` keys).
- The PlayStation mark is Sony's trademark, shipped at the owner's direction.
