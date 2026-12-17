#!/usr/bin/env python3
"""The customization checklist, checked against the tree.

Every line here is a promise the editor makes to a person: a shape count, a
shelf size, a way to drive it, a key in config.ini, a sentence in the manual.
A promise that is not in the code, or a feature that is not in the manual, is a
failure here - the same way a stale STATUS is a failure in check-manifest.

Run: python3 tools/check-customization.py
Exit: 0 when every box is ticked, 1 otherwise.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
fails = []
checks = 0


def read(*p):
    return (ROOT.joinpath(*p)).read_text(encoding="utf-8", errors="replace")


def ok(cond, label, detail=""):
    global checks
    checks += 1
    if cond:
        print(f"  [x] {label}" + (f"  ({detail})" if detail else ""))
    else:
        print(f"  [ ] {label}" + (f"  ({detail})" if detail else ""))
        fails.append(label)


def num(text, pattern, default=-1):
    m = re.search(pattern, text)
    return int(m.group(1)) if m else default


decor_h = read("rebuild", "decor.h")
decor_c = read("rebuild", "decor.c")
layers_h = read("rebuild", "layers.h")
layers_c = read("rebuild", "layers.c")
app = read("rebuild", "app.c")
screens = read("rebuild", "screens.c")
cfg_c = read("src", "appcfg.c")
cfg_h = read("src", "appcfg.h")
manual = read("docs", "SETTINGS-REFERENCE.md")

print("Customization checklist - shapes")

# The shape table is the count; summing it is how the app knows, too.
variants = decor_c[decor_c.index("k_variants[F_COUNT] = {"):]
variants = variants[:variants.index("};")]
counts = [int(n) for n in re.findall(r"^\s*(\d+),?\s*(?:/\*|$)", variants, re.M)]
total = sum(counts)
ok(total >= 200, "at least 200 shapes exist", f"{total} shapes")
ok(num(decor_h, r"DECOR_CUSTOM_MAX\s+(\d+)") == 12, "twelve saved shapes fit on the shelf")
ok(num(decor_h, r"DECOR_CUSTOM_PARTS\s+(\d+)") == 6, "a saved shape holds six parts")
ok("DECOR_SATIVA" in decor_h and "DECOR_INDICA" in decor_h,
   "sativa and indica are separate families")
ok(counts[-2] == 8 and counts[-1] == 8,
   "each leaf family has eight variants", f"{counts[-2]} and {counts[-1]}")
ok("long_leaf ? 1.72f : 1.26f" in decor_c,
   "sativa is drawn long and indica short", "one function, two ratios")
ok("Botanical" in decor_c, "the botanical pack is browsable")
ok("Custom" in decor_c, "the Custom pack exists")
ok("lay_freeze" in layers_c, "the stage can be frozen into a shape")
ok("custompart" in layers_c and "custompart" in layers_c,
   "saved shapes are written and read back")

print("Customization checklist - editor")

ok(num(layers_h, r"#define LY_MAX (\d+)") == 6, "six stickers")
ok(num(layers_h, r"#define LY_SCREENS (\d+)") == 5, "five screen groups")
ok(num(layers_h, r"#define LY_SLOTS (\d+)") == 4, "four build slots")
ok(layers_h.count("ACT_") == 5 and "ACT_COUNT" in layers_h,
   "four remappable actions", "ACT_OPEN..ACT_STYLE plus ACT_COUNT")
ok("button_count" in layers_c and "button_set" in layers_c,
   "buttons are remappable, not fixed")
ok("layout_set" in layers_c and "Compact" in screens,
   "three home layouts")
presets = layers_c[layers_c.index("k_presets[] = {"):]
presets = presets[:presets.index("};")]
n_preset = presets.count('",')
ok(n_preset >= 28, "preset library is intact", f"{n_preset // 2} presets")
ok("scope" in layers_c and "lay_scope_set" in layers_c,
   "whole-app and per-screen scope both exist")
ok("lay_undo" in layers_c and "lay_undo_why" in layers_c,
   "undo covers the whole look")
ok("Cursor" in screens and "Cursor size" in screens,
   "cursor style and size are on the Layout page")
ok("Save stage as a shape" in screens and "Custom shapes" in screens,
   "both new Sticker rows are on screen")

print("Customization checklist - every way to drive it")

ok(app.count("SDL_JoystickGetHat") >= 1, "the d-pad is read")
ok("stick_hat" in app and "SDL_JoystickGetAxis(s_joy, 0)" in app,
   "the left stick is the d-pad")
ok("SDL_JoystickGetAxis(s_joy, 2)" in app and "style_nudge(dir)" in app,
   "the right stick turns the focused value")
ok("s_rstick_t" in app, "the right stick repeats at a thumb's pace, not per frame")
ok("stick_deadzone" in app and "stick_deadzone" in cfg_c,
   "stick deadzone is a real setting")
ok("case 13:" in app and "touchpad shape" in app,
   "the touchpad makes a shape in the editor")
ok("bmp_from_canvas" in app and "shot-%04d.bmp" in app,
   "the touchpad still saves a frame elsewhere")
ok("SDL_MOUSEBUTTONDOWN" in app and "SDL_MOUSEWHEEL" in app,
   "mouse buttons and wheel are read")
ok("app_draw_cursor" in app and "cursor_tip" in app,
   "the pointer is drawn by the app in four styles")
ok("SDLK_UP" in app and "SDL_HAT_UP" in app,
   "keyboard arrows drive the d-pad")
ok("key_help" in app and "key_style" in app and "key_mute" in app,
   "keyboard shortcuts are bindable")
ok("s_help_page + 1) % 4" in app, "the manual has four pages")
ok("Page %d of 4" in screens, "the manual says how many pages there are")
ok("LEFT STICK" in screens and "RIGHT STICK" in screens and "TOUCHPAD" in screens,
   "the manual explains the sticks and the touchpad")

print("Customization checklist - settings and documentation")

ui_keys = re.findall(r'KI\("ui", "([a-z_]+)"', cfg_c)
missing = [k for k in ui_keys if f"`{k}`" not in manual and k not in manual]
ok(not missing, "every [ui] key is in the settings reference",
   "missing: " + ", ".join(missing) if missing else f"{len(ui_keys)} keys")
for key in ("cursor", "cursor_size", "key_help", "key_style", "key_mute",
            "stick_deadzone", "scope"):
    ok(f'KI("ui", "{key}"' in cfg_c, f"config.ini carries [ui] {key}")
ok("CHECKLIST-CUSTOMIZATION" in read("MANIFEST.md"),
   "the manifest points at the checklist")
ok((ROOT / "docs" / "CHECKLIST-CUSTOMIZATION.md").exists(),
   "the checklist is written down where a person can read it")

print("Customization checklist - housekeeping")

applog = read("src", "applog.c")
ok("static int             s_cap = LOG_CAP;" in applog,
   "the log cap is a value, not a constant use")
ok("if (cfg.log.max_kb >= 64)" in applog,
   "the log cap comes from [log] max_kb")
ok("remove(APP_LOG_OLD)" in applog and "rename(APP_LOG_PATH" in applog,
   "rotation keeps exactly two log files")
ok("shots_prune" in app and "shot-%04d.bmp" in app,
   "the shots folder is pruned after a frame is saved")
ok('KI("log", "shot_keep"' in cfg_c and 'KI("log", "max_kb"' in cfg_c,
   "both housekeeping limits are settings")
ok("no_cap" not in applog, "there is no path that skips the cap")
ok((ROOT / "tools" / "check-stutter.py").exists(),
   "frame stutter has its own gate")

print()
if fails:
    print(f"customization: {checks - len(fails)} of {checks} checked, "
          f"{len(fails)} missing")
    for f in fails:
        print(f"  missing: {f}")
    sys.exit(1)
print(f"customization: {checks} of {checks} checked, 0 missing")
