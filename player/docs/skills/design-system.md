---
name: design-system
description: Build a screen from the project's one token set - type ramp, spacing scale, radii, materials, colour roles, motion and components - and add a token rather than a literal when something is missing. Use before composing any screen, and whenever a screen needs a value that is not in docs/DESIGN-SYSTEM.md.
---

# One token set, no literals

The shell, the ramp and the spacing scale existed before this playbook, in three
places, and a fourth copy lived as a wish list. The result: a 26 px radius on one
page and 14 on the next, a heading at 30 that is on no step, and a screen that
looked right at 1080 and put its content 40 px up-left at 960. This is the
procedure for using the token set and for changing it without breaking the set.

The tokens live in `docs/DESIGN-SYSTEM.md`. This file says how to work with
them. Where the two disagree, the token file wins and this file is corrected.

## The failure it prevents

- **A screen built from literals.** A hand-rolled rectangle, a `30` where the
  ramp has 28 and 34, a colour typed as `{18,40,46,214}` in a screen — each one
  is a fork of the system, and the set drifts one screen at a time.
- **The same component drawn twice.** Two action-bar treatments, two pill
  buttons, two focus seams, because each screen solved it locally.
- **A token change that fixes one screen and breaks another.** No owner function
  means no single place to change, so the change is made in the screen that
  complained.
- **A design system that is a document, not code.** A token that no function
  implements is a suggestion; the status column exists so nobody cites one.

## 1. Before composing anything

1. Read `docs/DESIGN-SYSTEM.md` §6 (components) and §1 (type). The screen is an
   arrangement of existing components, not a new set.
2. Call `ui_shell()` and take the anchors from it. Never re-measure a render to
   find the stage.
3. List the components the screen needs. If one is missing, it is added to §6
   with an owner function **before** the screen uses it.
4. Declare the bar (`quality-bar`): a new screen is at least `good`.

## 2. The rules while drawing

- **Type:** every size is a `UI_T_*`. Leading from pixel size, not the index.
- **Space:** gaps from 4, 8, 12, 16, 24, 32, 48, 64, 96. The margin, gutter,
  stage and foot come from the shell.
- **Shape:** 26 for a card, 14 for a row. A 1 px box is a finding.
- **Colour:** eight palette roles. A literal hex, or a `(UiPaint){…}` in a
  screen, is a finding even when it matches the palette by accident.
- **Accent:** one per screen, used for the focused thing and the one number that
  matters.
- **Motion:** a token from §5, or none. An invented duration is a finding.
- **Text:** one H1. Caps for titles, with the filename exception named once.
- **Access:** 8 device px is the floor; body text is never `UI_T_MICRO`.

## 3. Adding a token

A token is added when two screens need the same value and neither owns it.

1. Name it for its job (`M_PAGE`, `surface`, `UI_T_CAPTION`), not for its number.
2. Add the row to `docs/DESIGN-SYSTEM.md` with value, use and status.
3. Implement it in one owner function — the palette, the ramp, `ui_shell()` or
   the motion helper. Never in a screen.
4. Re-render every screen at 1920x1080 and 960x540, not only the one that asked.
5. If a screen breaks at 960, the token is wrong.

A token added for one screen is a literal with paperwork. Refuse it.

## 4. Changing a token

The blast radius is the whole set, so the change is one deliberate act:

1. Name the failure it fixes, with the frame that shows it, in `docs/LEDGER.md`.
2. Change the token file, then the owner function, in one edit.
3. Re-render every screen at both sizes and compare `one-shot.bmp` MD5s: the
   screens that change must be the ones the token touches, and no others.
4. If a screen changes that should not have, the token was used where it did not
   belong — that is a finding in the screen, not a reason to keep two tokens.

## 5. What is debt, and how it is paid

`docs/DESIGN-SYSTEM.md` marks three debts by name. They are not permission to
copy them:

- **`surface` and the section accents are constants in `palette_for()`**, not
  the skin. Paying it is `docs/THEME-RECIPE.md` §3, with five acceptance checks.
- **The action bar can promise a key that is inert.** The Music screen draws
  `SQ SHUFFLE`; `src/` contains no shuffle. Paying it is
  `docs/FEATURE-SPECS.md` §3, and until then the prompt is a blocker.
- **Motion is a table, not code.** Paying it is implementing `M_FOCUS` and
  `M_PAGE` first, because those two are on every screen.

## 6. Where this hands off

- **From:** `docs/DESIGN-PROCESS.md` (the direction: Vault, one object, remaster),
  `docs/DESIGN-SYSTEM.md` (the tokens), `feature-spec` (what the screen is for).
- **To:** `ui-screen-authoring` (the composition), `theme-authoring` (colour
  from a skin, never outside these roles), `ps4-screen-render` (the frames),
  `ps4-screen-critique` (a literal is a reported finding), `quality-bar` (the
  grade the set must reach).
- **Not owned here:** the visual direction (that is the owner's), the defect
  list (critique), or the gate.

## Evidence boundary

Using the tokens proves the screen is built from the system; it proves nothing
about taste, hierarchy or the television. A set that passes every token rule can
still be dull — which is exactly what the `exceptional` column of `quality-bar`
is for, and why passing this playbook is `good`, not `exceptional`.
