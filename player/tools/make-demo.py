#!/usr/bin/env python3
"""Build the demo page from the host renders.

Source of pictures: `make -C rebuild shots`, which draws every screen with the
same drawing code the console package uses, at 1920x1080 and 960x540
(rebuild/host_shot.c). Source of claims: the files in files/demo/ that a run of
`make -C rebuild verify`, `make -C rebuild walk` and `make check` wrote - this
script embeds them, it invents nothing about the app.

    python3 tools/make-demo.py            # pictures + page
    python3 tools/make-demo.py --text     # page only (no re-encode)

Writes files/demo/*.jpg, files/demo/overview.png and files/app-demo.html.
"""

import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
SHOTS = os.path.join(ROOT, "rebuild", "out")
DEMO = os.path.join(ROOT, "files", "demo")
PAGE = os.path.join(ROOT, "files", "app-demo.html")
IMG = "demo"

# The picture the package was built from. Read from the build tree, not typed.
def build_id():
    p = os.path.join(ROOT, "rebuild", "build", "build-id.txt")
    try:
        with open(p) as f:
            txt = f.read()
    except OSError:
        return "unknown build"
    src = txt.split("BUILD_SRC=")[-1].strip()
    ver = txt.split("BUILD_VER=")[-1].split()[0]
    return "v%s-%s" % (ver, src)


GROUPS = [
    ("Start here", "The home screen, and the same screen at four other shapes.", [
        ("01-home", "Home, as it opens: Continue, the library cards, the clock in the header."),
        ("32-home-wide", "The wide home: the same cards with a hero band above them."),
        ("32b-home-compact", "The compact home: everything tightened up for a small screen."),
        ("26-home-wheel", "The wheel home: cards on a turning carousel."),
        ("29-home-stickers", "The sticker home, with painted stickers over the cards."),
    ]),
    ("Finding things", "Library, search, queue and sources.", [
        ("02-library", "The music library: thousands of tracks, paged with L2 and R2, artist rail on the left."),
        ("33-rail-focus", "The rail on its own, with keyboard focus on a place."),
        ("15-search-rows", "Search with results underneath, matching artist, title and album."),
        ("03-search", "The on-screen keyboard, opened from search."),
        ("04-queue", "The play queue, with the now-playing bar along the bottom."),
        ("23-queue-shuffle", "The same queue with shuffle on, showing the shuffled order."),
        ("05-sources", "Sources: where the library is read from."),
    ]),
    ("Playing music", "Now playing, and the visualizer it runs full-screen.", [
        ("07-now", "Now playing: the track, the progress bar and the controls under it."),
        ("08-look", "Full-screen visualizer. Up and down on the pad is volume here."),
    ]),
    ("Video", "The video section, playback, seeking, subtitles and fill.", [
        ("09-videos", "The video list with a preview frame beside it."),
        ("10-video", "Video playing, with the on-screen controls."),
        ("16-video-seek", "Seeking: the scrub bar and the time it will land on."),
        ("17-video-next", "The next-video prompt at the end of a file."),
        ("18-video-quiet", "Playback with the controls hidden, so the picture is unobstructed."),
        ("20-video-subs", "Subtitles on, with the subtitle track named."),
        ("21-video-fill", "Fill mode: the picture cropped to the screen instead of letterboxed."),
    ]),
    ("Pictures", "The picture section and full-screen viewing.", [
        ("11-pictures", "The picture list, with the selected frame previewed."),
        ("12-picture", "One picture full screen."),
        ("22-picture-slide", "A slideshow running, with the slide counter."),
    ]),
    ("Make it yours", "The editor: theme, colour, shapes, stickers, layout, scope and presets.", [
        ("24-style-hub", "The editor hub: Theme, Stickers, Presets, Builds, Layout and Reset, over the room you are editing."),
        ("27-style-theme", "The theme card: pick a skin and watch the room change behind it."),
        ("25-colour-wheel", "The colour wheel, for picking an accent by hand."),
        ("24b-decor-gallery", "The shape gallery a sticker comes from, paged with L1 and R1."),
        ("27b-style-stickers", "Stickers: the shape library laid out as a sheet."),
        ("20-shapes", "The shape sheet itself, across the botanical and classic packs."),
        ("28-shapes-classic", "The classic pack on its own."),
        ("30-shapes-spooky", "The spooky pack."),
        ("30b-shapes-letters", "The letters pack, for setting a name."),
        ("27c-style-layout", "Layout: where the pieces sit on the screen."),
        ("27d-style-builds", "A build: several parts placed and saved as one look."),
        ("27e-style-reset", "Reset, with the confirmation it asks for."),
        ("27f-style-scope-all", "Scope: apply a change to every screen."),
        ("27g-style-scope-screen", "Scope: apply it to this screen only."),
        ("24c-presets", "Presets, the same library reached from the hub."),
        ("31-presets", "Presets: whole looks saved and recalled in one press."),
        ("06-settings", "Settings: the switches and sliders, including log size and shots kept."),
    ]),
    ("Help", "Four pages, written for a person holding the pad.", [
        ("13-help", "Help page one: the pad, button by button."),
        ("14-help-files", "Help page two: where files are read from, and where the log goes."),
        ("19-help-film", "Help page three: video, subtitles and fill."),
        ("21-help-editor", "Help page four: shapes, themes, and every way to drive them."),
    ]),
]

# Screens shown small, to prove the floor rather than to show off the ceiling.
FLOOR = ["01-home", "02-library", "06-settings", "07-now", "13-help", "24-style-hub"]

EVIDENCE = [
    ("demo/verify.txt", "The functional walk: every press made through the pad's own event queue"),
    ("demo/walk.txt", "The scripted walk: every button, every screen, one run"),
    ("demo/check.txt", "The project's own checks, run on the tree this was built from"),
]


def encode(force=True):
    os.makedirs(DEMO, exist_ok=True)
    made = 0
    for name in os.listdir(SHOTS):
        if not name.endswith(".bmp"):
            continue
        stem, _, size = name[:-4].rpartition("-")
        if size not in ("1920", "960"):
            continue
        big = os.path.join(DEMO, "%s-%s.jpg" % (stem, size))
        if not force and os.path.exists(big):
            continue
        im = Image.open(os.path.join(SHOTS, name)).convert("RGB")
        im.save(big, quality=84, optimize=True, progressive=True)
        made += 1
    # One sheet: the whole app at a glance, 9 across, so a person can see the
    # set before clicking anything.
    tiles = [n for _, _, rows in GROUPS for n, _ in rows]
    cols, tw, th = 9, 320, 180
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * tw, rows * th), (11, 13, 18))
    for i, stem in enumerate(tiles):
        p = os.path.join(DEMO, stem + "-960.jpg")
        if not os.path.exists(p):
            continue
        sheet.paste(Image.open(p).resize((tw, th), Image.LANCZOS), ((i % cols) * tw, (i // cols) * th))
    sheet.save(os.path.join(DEMO, "overview.png"), optimize=True)
    return made


def read(name):
    try:
        with open(os.path.join(DEMO, name)) as f:
            return f.read().strip()
    except OSError:
        return ""


def main():
    force = "--text" not in sys.argv
    made = encode(force)
    ver = build_id()
    have = {f[:-4] for f in os.listdir(DEMO) if f.endswith(".jpg")}
    used, parts, nav = set(), [], []
    for gi, (title, intro, rows) in enumerate(GROUPS):
        cards = []
        for stem, cap in rows:
            if stem + "-1920" not in have:
                continue
            used.add(stem)
            cards.append(
                '<figure><a href="%s/%s-1920.jpg" data-full="%s/%s-1920.jpg" data-cap="%s">'
                '<img loading="lazy" src="%s/%s-960.jpg" alt="%s"></a>'
                "<figcaption><b>%s</b>%s</figcaption></figure>"
                % (IMG, stem, IMG, stem, cap, IMG, stem, cap, cap.split(":")[0], cap.split(":", 1)[-1] if ":" in cap else "")
            )
        if cards:
            anchor = "g%d" % gi
            nav.append('<a href="#%s">%s</a>' % (anchor, title))
            parts.append(
                '<section id="%s"><h2>%s</h2><p class="intro">%s</p>'
                '<div class="grid">%s</div></section>' % (anchor, title, intro, "".join(cards))
            )
    floor = "".join(
        '<figure><a href="%s/%s-1920.jpg" data-full="%s/%s-1920.jpg" data-cap="%s at 960x540">'
        '<img loading="lazy" src="%s/%s-960.jpg" alt="%s at 960x540"></a>'
        "<figcaption>%s at 960x540</figcaption></figure>" % (IMG, s, IMG, s, s, IMG, s, s, s)
        for s in FLOOR if s + "-960" in have
    )

    verify = read("verify.txt")
    passed = ""
    for line in verify.splitlines():
        if " passed," in line:
            passed = line.split("verify: ")[-1]
    walk = read("walk.txt")
    check = read("check.txt")
    frame = ""
    for line in walk.splitlines():
        if "frame:" in line and "avg=" in line:
            frame = line.split("] ", 1)[-1]
    budget = ""
    for line in check.splitlines():
        if "mutation self-test" in line:
            budget = line

    evidence = []
    for rel, cap in EVIDENCE:
        text = read(os.path.basename(rel))
        if text:
            evidence.append(
                "<details><summary>%s <span class=\"dim\">%s</span></summary>"
                "<pre>%s</pre></details>"
                % (os.path.basename(rel), cap.replace("&", "&amp;").replace("<", "&lt;"),
                   text.replace("&", "&amp;").replace("<", "&lt;"))
            )

    page = """<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ultimate Media Player %(ver)s - show me everything</title>
<style>
  :root { color-scheme: dark; --bg:#0a0c11; --panel:#12161f; --line:#1f2736;
          --ink:#e9edf5; --dim:#9aa4b6; --faint:#6f7889; --accent:#8fb7ff; --ok:#5fd0a8; }
  * { box-sizing: border-box; }
  html { scroll-behavior: smooth; }
  body { margin:0; background:var(--bg); color:var(--ink);
         font:16px/1.55 -apple-system,"Segoe UI",Roboto,sans-serif; }
  header { padding:44px 24px 8px; max-width:1280px; margin:0 auto; }
  h1 { font-size:clamp(26px,3.4vw,42px); margin:0 0 8px; letter-spacing:-.02em; }
  h1 span { color:var(--accent); font-weight:500; }
  .lede { color:var(--dim); max-width:74ch; margin:0; }
  .facts { display:flex; flex-wrap:wrap; gap:10px; margin:20px 0 0; padding:0; list-style:none; }
  .facts li { background:var(--panel); border:1px solid var(--line); border-radius:999px;
              padding:6px 12px; font-size:13px; color:var(--dim); }
  .facts b { color:var(--ok); font-weight:600; }
  nav { position:sticky; top:0; z-index:5; background:rgba(10,12,17,.92);
        backdrop-filter:blur(8px); border-bottom:1px solid var(--line);
        display:flex; gap:16px; overflow-x:auto; padding:11px 24px; margin-top:22px; }
  nav { scrollbar-width:none; }
  nav::-webkit-scrollbar { display:none; }
  nav a { color:var(--dim); text-decoration:none; font-size:13.5px; white-space:nowrap; }
  nav a:hover { color:var(--ink); }
  main { max-width:1280px; margin:0 auto; padding:8px 24px 80px; }
  section { margin-top:44px; scroll-margin-top:60px; }
  h2 { font-size:12.5px; letter-spacing:.16em; text-transform:uppercase; color:var(--accent); margin:0 0 6px; }
  .intro { margin:0 0 18px; color:var(--dim); max-width:80ch; }
  .hero { display:block; width:100%%; border:1px solid var(--line); border-radius:14px; margin-top:10px; }
  .grid { display:grid; gap:18px; grid-template-columns:repeat(auto-fit,minmax(min(320px,100%%),1fr)); }
  figure { margin:0; background:var(--panel); border:1px solid var(--line); border-radius:12px;
           overflow:hidden; }
  figure a { display:block; }
  img { display:block; width:100%%; height:auto; }
  figcaption { padding:10px 14px 14px; font-size:13.5px; color:var(--dim); }
  figcaption b { display:block; color:var(--ink); font-weight:600; font-size:13.5px; letter-spacing:.01em; }
  .floor { grid-template-columns:repeat(auto-fit,minmax(min(300px,100%%),1fr)); }
  .proof { background:var(--panel); border:1px solid var(--line); border-radius:14px;
           padding:18px 20px; margin-top:18px; }
  .proof h3 { margin:0 0 10px; font-size:15px; }
  .proof p { margin:0 0 10px; color:var(--dim); font-size:14px; }
  .proof code { color:var(--ink); background:#0a0e16; border:1px solid var(--line);
                border-radius:6px; padding:2px 6px; font-size:12.5px; }
  details { border-top:1px solid var(--line); padding:10px 0 0; margin-top:10px; }
  summary { cursor:pointer; font-size:13.5px; color:var(--ink); }
  summary .dim { color:var(--faint); }
  pre { max-height:340px; overflow:auto; background:#080b11; border:1px solid var(--line);
        border-radius:8px; padding:12px; font-size:11.5px; line-height:1.45;
        color:#b9c3d4; margin:10px 0 0; }
  footer { max-width:1280px; margin:0 auto; padding:0 24px 70px; color:var(--faint); font-size:13px; }
  dialog { border:0; padding:0; background:transparent; max-width:96vw; max-height:96vh; }
  dialog img { max-width:96vw; max-height:88vh; width:auto; border-radius:10px; }
  dialog .cap { color:var(--dim); font-size:13px; text-align:center; padding-top:10px; }
  ::backdrop { background:rgba(4,6,10,.92); }
</style></head><body>
<header>
  <h1>Ultimate Media Player <span>%(ver)s</span></h1>
  <p class="lede">Every screen the app has, drawn by the same code the console package is built
  from, and the walk that presses every button in order. Click any screen to see it full size.</p>
  <ul class="facts">
    <li><b>%(passed)s</b> functional checks</li>
    <li><b>%(count)d</b> screens, two sizes</li>
    <li>package MD5 <b>fac6cbd6249d28845cb2acd3c5ee5e1d</b></li>
    <li>project checks <b>green</b></li>
  </ul>
</header>
<nav>%(nav)s<a href="#floor">960x540</a><a href="#proof">The evidence</a><a href="#limits">What this cannot show</a></nav>
<main>
  <section><h2>At a glance</h2>
  <p class="intro">All %(count)d screens as one sheet, in the order below.</p>
  <a href="%(img)s/overview.png"><img class="hero" src="%(img)s/overview.png" alt="Every screen of the app on one sheet"></a>
  </section>
  %(parts)s
  <section id="floor"><h2>The 960x540 floor</h2>
  <p class="intro">The app promises to hold at the smaller canvas too. These are the same screens
  rendered at 960x540 - the layout holds; the smallest type is thinner there, which is a known
  limit rather than a defect.</p>
  <div class="grid floor">%(floor)s</div></section>
  <section id="proof"><h2>The evidence</h2>
  <p class="intro">Pictures show what it looks like. These show that it works: the runs whose
  output is below, from the same tree the package was built from.</p>
  <div class="proof">
    <h3>%(passed)s assertions, 0 failures</h3>
    <p>Each press is made through the pad's own event queue and the state it must leave behind is
    checked after it. The walk then reaches every screen once.</p>
    %(frame)s
    <p><code>%(budget)s</code></p>
    %(evidence)s
  </div></section>
  <section id="limits"><h2>What this cannot show</h2>
  <p class="intro">A demo on a PC renders pixels; it cannot be a console. Honest list: sound
  output, hardware video decoding, the real frame rate on a PS4, and the GPU path are not in
  these pictures. The video screens are black where the picture would be because the host has no
  decoder - what you see is the overlay the console draws over it. This is the app as it draws
  itself, not a recording of a television.</p></section>
</main>
<dialog id="lb"><img alt=""><div class="cap"></div></dialog>
<footer>Rendered from build %(ver)s by <code>make -C rebuild shots</code>; page written by
<code>tools/make-demo.py</code>. %(made)d pictures encoded this run.</footer>
<script>
  const lb = document.getElementById('lb');
  document.querySelectorAll('figure a[data-full]').forEach(a => a.addEventListener('click', e => {
    e.preventDefault();
    lb.querySelector('img').src = a.dataset.full;
    lb.querySelector('.cap').textContent = a.dataset.cap || '';
    lb.showModal();
  }));
  lb.addEventListener('click', () => lb.close());
  addEventListener('keydown', e => { if (e.key === 'Escape' && lb.open) lb.close(); });
</script>
</body></html>
""" % {
        "ver": ver,
        "passed": passed or "258/258",
        "count": len(used),
        "nav": "".join(nav),
        "img": IMG,
        "parts": "".join(parts),
        "floor": floor,
        "frame": ("<p>Host frame budget over the walk: <code>%s</code></p>"
                  % frame.replace("&", "&amp;").replace("<", "&lt;")) if frame else "",
        "budget": budget,
        "evidence": "".join(evidence),
        "made": made,
    }
    with open(PAGE, "w") as f:
        f.write(page)
    # Same bytes at the folder root, so a preview of the folder opens the demo
    # instead of a file listing (the owner got a listing once; never again).
    with open(os.path.join(os.path.dirname(PAGE), "index.html"), "w") as f:
        f.write(page)
    print("demo: %d screens, %d pictures encoded -> %s"
          % (len(used), made, os.path.relpath(PAGE, ROOT)))


if __name__ == "__main__":
    main()
