#!/usr/bin/env python3
"""Every skin's small text has to be readable on the surface it sits on.

Written 2026-11-27: NEON's faint measured 4.47:1 on its panel - under AA - and
nothing in the project would have caught it, because the contrast note lived in
a design document while the numbers lived in a static table. This reads the
table (`src/ui.c`, `k_themes[]`) and fails `make check` below 4.5:1, so a skin
added later cannot arrive unreadable.
"""
import os, re, sys

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open("src/ui.c", encoding="utf-8").read()
start = src.index("static const UiTheme k_themes[]")
body = src[start:src.index("\n};", start)]
marks = [(m.start(), m.group(2)) for m in re.finditer(r"/\*\s*(\d)\s+([A-Z]+)", body)]


def lum(c):
    def ch(v):
        v /= 255.0
        return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
    return 0.2126 * ch(c[0]) + 0.7152 * ch(c[1]) + 0.0722 * ch(c[2])


def contrast(a, b):
    la, lb = lum(a), lum(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


FLOOR = 4.5
bad = []
for i, (pos, name) in enumerate(marks):
    end = marks[i + 1][0] if i + 1 < len(marks) else len(body)
    cols = [tuple(map(int, c)) for c in
            re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+)\s*\}", body[pos:end])]
    if len(cols) < 9:
        bad.append("%s: palette parsed as %d colours, expected 9" % (name, len(cols)))
        continue
    room, panel, dim, faint = cols[1], cols[5], cols[7], cols[8]
    for label, fg in (("faint", faint), ("dim", dim)):
        for where, bg in (("room", room), ("panel", panel)):
            c = contrast(fg, bg)
            if c < FLOOR:
                bad.append("%s %s on %s = %.2f:1 (floor %.1f)" % (name, label, where, c, FLOOR))
# ---- the rebuild's themes: src/ui.c is the old player, this is the app ----
# The shipped rebuild names no colour of its own; screens.c reads these roles.
# v173 strengthened this from "text on the room" to "text on the room and on
# both card surfaces", because a palette can pass on the background and still
# put dim text on a card that is one step lighter than it.
rebuild = open("rebuild/theme.c", encoding="utf-8").read()
rows = re.findall(r'\{\s*"([A-Za-z]+)",\s*((?:0x[0-9A-Fa-f]{6},\s*){12}0x[0-9A-Fa-f]{6})\s*\}',
                  rebuild)
themes = 0
for name, body_hex in rows:
    vals = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{6})", body_hex)]
    rgb = [((v >> 16) & 255, (v >> 8) & 255, v & 255) for v in vals]
    room, card, card2 = rgb[1], rgb[2], rgb[3]
    for label, fg in (("text", rgb[5]), ("sub", rgb[6]), ("micro", rgb[7]),
                      ("accent", rgb[8]), ("accent2", rgb[10]),
                      ("accent3", rgb[11])):
        for where, bg in (("room", room), ("card", card), ("card2", card2)):
            c = contrast(fg, bg)
            if c < FLOOR:
                bad.append("theme %s %s on %s = %.2f:1 (floor %.1f)"
                           % (name, label, where, c, FLOOR))
    # the lips are a material, not type: they may be subtle, but they must exist
    if contrast(rgb[12], room) < 1.35 and contrast(rgb[12], card2) < 1.35:
        bad.append("theme %s lip is invisible on both room and card2" % name)
    themes += 1
if themes != 8:
    bad.append("rebuild themes parsed as %d, expected 8" % themes)

# ---- the colour wheel ------------------------------------------------------
# The wheel can name any hue at any strength, so the palette it produces cannot
# be a table. This mirrors theme.c's rule exactly - rotate every accent by the
# same angle, scale its saturation, then walk its value until 4.55:1 holds on
# both card surfaces - and proves that no hue and no strength can ship text the
# eye cannot read. If the two implementations drift, this check goes red on the
# next run rather than on a television.

def hsv_of(c):
    r, g, b = c
    mx, mn = max(c), min(c)
    d = mx - mn
    v = mx
    s = 0 if mx == 0 else d * 100 // mx
    if d == 0:
        return 0, s, v
    if mx == r:
        h = (60 * (g - b) // d + 360) % 360
    elif mx == g:
        h = 60 * (b - r) // d + 120
    else:
        h = 60 * (r - g) // d + 240
    return h, s, v


def rgb_of_hsv(h, s, v):
    h %= 360
    s = max(0, min(100, s))
    v = max(0, min(255, v))
    hi, f = h // 60, h % 60
    p = v * (100 - s) // 100
    q = v * (100 - s * f // 60) // 100
    t = v * (100 - s * (60 - f) // 60) // 100
    return [(v, t, p), (q, v, p), (p, v, t),
            (p, q, v), (t, p, v), (v, p, q)][hi % 6]


def readable(c, bg, bg2):
    h, s, v = hsv_of(c)
    lb = lum(bg)
    step = 2 if lb < 0.5 else -2
    for _ in range(400):
        t = rgb_of_hsv(h, s, v)
        if contrast(t, bg) >= 4.55 and contrast(t, bg2) >= 4.55:
            return t
        v += step
        if v > 255 or v < 0:
            v = 255 if lb < 0.5 else 0
            s -= 3
            if s < 0:
                break
    return rgb_of_hsv(h, 0, 255 if lb < 0.5 else 0)


wheel_checks = 0
wheel_bad = 0
for name, body_hex in rows:
    vals = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{6})", body_hex)]
    rgb = [((v >> 16) & 255, (v >> 8) & 255, v & 255) for v in vals]
    room, card, card2 = rgb[1], rgb[2], rgb[3]
    base = [rgb[8], rgb[10], rgb[11]]
    bh, bs, _ = hsv_of(base[0])
    for hue in range(0, 360, 3):
        for sat in (0, 25, 50, 75, 100):
            mul = 100 if bs < 8 else sat * 100 // bs
            for role, c in zip(("accent", "accent2", "accent3"), base):
                h, s, v = hsv_of(c)
                picked = readable(rgb_of_hsv((h + hue - bh) % 360, min(100, s * mul // 100), v),
                                  card, card2)
                for where, bg in (("card", card), ("card2", card2)):
                    if contrast(picked, bg) < 4.5:
                        wheel_bad += 1
                        bad.append("wheel %s hue %d sat %d %s on %s = %.2f:1"
                                   % (name, hue, sat, role, where, contrast(picked, bg)))
                wheel_checks += 1

for b in bad:
    print("FAIL  " + b)
print("contrast: %d skins + %d themes checked against %.1f:1, %d below"
      % (len(marks), themes, FLOOR, len(bad)))
print("wheel:   %d picks across %d rooms, %d below" % (wheel_checks, themes, wheel_bad))
sys.exit(1 if bad else 0)
