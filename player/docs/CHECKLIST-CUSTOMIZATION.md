# Customization checklist

Every promise the theme editor makes, what proves it, and where the proof lives.
This is the list to read before calling the customization finished, and the list
`tools/check-customization.py` enforces on every `make check`.

Status: checked against v183 sources on 2026-11-29 (unchanged since v182 apart from the build stamp).

## Shapes

| What | Promise | Proof |
|---|---|---|
| Shape count | 232 built-in shapes | sum of `k_variants` in `decor.c`; host test prints it |
| Families | 29 families, each with 2..42 variants | `decor.h` enum, `decor_make`/`decor_split` |
| Packs | 10 browsable packs incl. Botanical and Custom | `decor_pack_name`, gallery tabs |
| Naming | every shape has a unique name; "Sativa 7 broad" is one shape | host test `no two shapes share a name` |
| Rebuild | every id splits and rebuilds to itself | host test |
| Color | every shape takes the sticker's hue or the room accent, alpha and spin | `decor_draw` takes `rgb`, `alpha`, `spin` |
| Scale | implicit function, no atlas: sharp at 960 and 1920 | rendered sheets at both sizes |

## Shapes made of shapes

| What | Promise | Proof |
|---|---|---|
| Freeze | the live stack becomes one shape | `lay_freeze()`, host test `the stage freezes into a shape` |
| Parts | up to six parts, each with place, size and turn | `DecorPart`, test checks part count |
| Shelf | twelve saved shapes | `DECOR_CUSTOM_MAX` 12 |
| Section | a Custom pack that behaves like any other | test: pack name, membership, item count |
| Drawing | a saved shape draws its parts, scales, spins, recolors | test counts lit pixels; render sheet |
| Persistence | survives a restart with its name and parts | `style.txt` `custom`/`custompart`, test reload |
| Nesting | a custom cannot contain a custom | `decor_custom_add` refuses |
| Guard | a shape needs at least one part | test: refusal |

## Editor

| What | Promise | Proof |
|---|---|---|
| Stickers | six, placed anywhere, cleared individually or all at once | `LY_MAX` 6, host tests |
| Motion | still, drift, bob, spin per sticker | `Layer.motion`, editor left/right |
| Presets | 29 ready looks, applied in one press, undoable | `k_presets`, `style_preset_apply` |
| Builds | four slots; save, load, empty | `LY_SLOTS` 4, host tests |
| Scope | one build everywhere, or one per screen (5 groups) | `lay_scope_*`, `LY_SCREENS` 5, tests |
| Undo | takes back theme, color, drift, scope, all stacks, layout, buttons | undo ring + walk |
| Reset | one row with Square, one page with Triangle, everything with the Reset page | `style_reset_row/page/everything` |
| Layout | three home layouts | `layout_set`, host test |
| Buttons | four actions on any of eight pad buttons, no duplicates | `button_set`, uniqueness test |
| Messages | every change says what it did | `editor_msg` on every branch |

## Input

| What | Promise | Proof |
|---|---|---|
| D-pad | rows and values | hat path, walk |
| Left stick | the d-pad, with a real deadzone | `stick_hat()`, `[ui] stick_deadzone` |
| Right stick | turns the focused value; steps library selections; repeats at 170 ms | right-stick block, log line `pad: right stick` |
| Touchpad | fresh shape on a sticker, fresh pick in a library, screenshot elsewhere | `case 13`, log `style: touchpad shape` |
| Keyboard | arrows = d-pad, Enter/Backspace/Space/Tab = face buttons, Z/C = triggers | key map |
| Shortcuts | F1 help, F2 editor, M mute, all three bindable by keycode | `[ui] key_help/key_style/key_mute` |
| Mouse | motion, left = X, right = O, wheel = up/down | SDL mouse events |
| Cursor | four styles, 8..64 px, app-drawn, never the system pointer | `app_draw_cursor`, `[ui] cursor` |
| Photo-safety | color drift keeps its documented rates, flash guard unchanged | `check-contrast.py`, `[ui] flash_guard` |

## Documentation and settings

| What | Promise | Proof |
|---|---|---|
| Manual | four pages; page four explains the editor, sticks, touchpad, keyboard, mouse | `screen_help`, `Page %d of 4` |
| Settings | every `[ui]` key is in `docs/SETTINGS-REFERENCE.md` | `check-customization.py` |
| Defaults | every tweakable has a default and a range in `config.ini` | `KI(...)` table |
| Persistence | the build is saved as it is used; nothing needs a restart | `lay_save`, `cfg_save` |

## Housekeeping (a finished package, not a growing one)

| What | Promise | Proof |
|---|---|---|
| Log size | `app.log` rotates at `[log] max_kb` (default 1 MB) into `app.old.log`; two files exist at most | `s_cap`, `rotate()` in `applog.c` |
| Shots | the newest `[log] shot_keep` (default 12) frames stay; older ones are deleted after every save; 0 writes none; unrelated files are never touched | `house_prune()` with 12 checks in `make house-test` |
| No stray files | no `.tmp`, no per-run files, nothing outside the data folder | `cfg_save` rename, one log writer |
| Frame stutter | no screen's paint time is 2.5x the median, no frame 4x the median max | `tools/check-stutter.py`, `make stutter` |

## Not verified here

- The pad, its sticks and the touchpad on the console: no console is reachable.
  The code paths are present and gated, the mapping is the one the pad already
  reports (axes 0/1 left, 2/3 right, button 13 touchpad), and the console log
  lines to read are named above.
- Frame stutter is measured on the host only, and the gate deliberately judges
  the app's own paint time: a console frame also carries a vblank wait, so the
  console log's `paint`/`pres` split is what settles it there.
- Mouse and keyboard on a PS4: SDL receives them the same way on the host, but
  the console's own drivers are the unproven part.
