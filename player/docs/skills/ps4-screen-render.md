---
name: ps4-screen-render
description: Render any screen of the PS4 media player on the host, in a fresh process, at 1920x1080 and 960x540, and inspect the pixels. Use before claiming a UI change looks right, or when a layout breaks at a smaller canvas.
---

# Rendering a screen without a console

The frame here is the only evidence available without a PS4. "It builds" is not
"it looks right", and a screenshot is not "it looks right" either until it has
been looked at.

## 0. Which tree draws the app that ships

This is the first question, and getting it wrong produced the worst report of the
project (2026-11-29, `docs/LEDGER.md`): a viewer of every screen, all of it from
the interface that had been retired.

| Tree | Draws | Status |
|---|---|---|
| `rebuild/` + `rebuild/host_shot.c` | the app that ships (v160 onward, currently v175) | **the app** |
| `preview/` + `src/ui.c` | the pre-rebuild player | retired; kept only for the old player |

`make -C preview run` renders a beautiful interface that is **not in the
package**. If a screenshot is meant to stand for "the app", it comes from
`rebuild/`.

## 1. Build it

```sh
make -C rebuild shots-host          # exit status is read, never discarded
```

It links `draw.c`, `look.c`, `screens.c`, `theme.c` and `host_shot.c` into
`rebuild/build/host_shot` - no SDL, no display, no toolchain.

## 2. Run it

```sh
mkdir -p /tmp/shots
./rebuild/build/host_shot 1920 1080 /tmp/shots     # 23 frames
./rebuild/build/host_shot 960 540  /tmp/shots-960  # the floor, same 23
```

`host_shot` writes every screen in one process: home, library, search, queue,
sources, settings, now, look, videos, video, pictures, picture, three help pages,
and the state variants (search rows, video seek / up next / quiet / subtitles /
fill, picture slideshow, shuffled queue). It needs no `LD_LIBRARY_PATH` and no
`SDL_VIDEODRIVER`.

`SHOT_THEME=<name>` renders the same set in another skin, so a theme change is
compared frame with frame.

## 3. From frames to something to look at

`python3` here has Pillow; the BMPs are 24-bit:

```sh
python3 -c "
from PIL import Image; import glob, os
for p in glob.glob('/tmp/shots/*.bmp'):
    Image.open(p).convert('RGB').save(
        '/tmp/shots/' + os.path.basename(p)[:-4] + '.png', optimize=True)"
```

## 4. Both sizes, every time

A frame that is correct at 1920 can be wrong at 960: the layout is authored in
design units and scaled, so any drawing call handed raw coordinates drifts. That
is how the visualizer came to sit up and left of its own plate at 960 wide.

## 5. Read the pixels, not only the picture

A panel that was meant to be translucent came out as an opaque plate, and the
eye read it as "dark theme". Sampling settled it in one line:

```sh
python3 -c "
from PIL import Image
im = Image.open('/tmp/shots/06-settings.png').convert('RGB')
for y in (170, 300, 600, 890): print(y, im.getpixel((300, y)))"
```

A value that stops changing over the height of a panel is a saturated blend, not
a gradient. Same trick for "is the accent the section's colour" and "did the
progress bar actually move". `tools/check-contrast.py` measures the theme table
the same way, and `tools/check-visuals.py` gates the frames.

## 6. What this cannot tell you

- Anything about the console: frame time, the present path, thermals, how it
  looks on a television.
- Whether a key does anything. `host_shot` draws a `Model`; it does not press
  buttons. `make -C rebuild walk` presses every one through the app's own
  handlers - that is the control check, this is the picture check.
- Legibility of micro labels at 960x540. The layout survives; report the small
  type rather than claiming the floor is clean.

## 7. Where this hands off

- **From:** `ui-screen-authoring` or `theme-authoring` — the change being rendered.
- **To:** `ps4-screen-critique` and `ui-set-consistency` — a frame nobody looks at is not a render, it is a file.
- **The join:** a UI change described as looking right without a frame, which is the host-side twin of claiming a console run that never happened.
- **Stop:** the minimum render set (the changed screen at both canvases, plus one neighbour screen). More frames than that is a film, not a check.

## Two failures that look like design regressions (2026-11-29)

**A stale binary.** The Settings screen was changed, the screenshot still showed
the old bar, and the first read was "the edit did not take". It had taken:
`make shots-host` was exiting 2 on an undefined symbol (`remote_status`), its
output went to /dev/null, and the old `build/host_shot` rendered the old screen.

**The wrong tree.** A full viewer of the app was built from `preview/`, which
draws `src/ui.c` - the interface retired at v160. The owner's reply was that it
was not the thing he had been working toward, and he was right; every frame was
a design the package does not contain.

Rules that came out of them:

- The render command names the tree that ships. `preview/` is never evidence
  about the app.
- `make shots-host` exit status is read, never discarded. A render is only
  evidence when the link that produced it succeeded.
- Confirm the binary is the one just built: the frame must contain a string you
  just added (a new prompt label, a new row) before any visual verdict.
- A render that looks unchanged after a real source change is a build question
  first, a design question second. This is `build-proof` applied to pixels.
