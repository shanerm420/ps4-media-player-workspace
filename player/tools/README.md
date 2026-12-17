# tools/ index

What each script is for, so a reader does not have to open eleven files to find
out which ones the gate runs and which ones are kept as the record of a job.

## In the gate (`make check`)

`preflight.py`, `check-layout.py`, `check-manifest.py`, `check-contrast.py`,
`check-links.py`, `check-skills.py`, `check-refs.py`, `passport.py`,
`rule-index.py`, `check-visuals.py`, `skill-use.py`, `skills-for.py`,
`exam.py`, `check-warnings.py`, `mutate-selftest.py`, `status.py` (through `make status`),
`buildstamp.py` (pins the compiler clock), `check-pkg.py` (runs inside the
console build).

## One-shot generators, kept because they made a shipped asset

These are not run by the gate. They are the provenance of artwork and headers
already in the tree, kept so a future change can be regenerated instead of
re-drawn from memory. Workspace rule: `tools/` is protected, so none is deleted.

- `icon-from-art.py` - badge artwork into `sce_sys/icon0.png` at 512x512.
- `make-icon.py` - the current icon route; the one to use for a new icon.
- `icon-remaster.py`, `icon-remaster2.py` - two icon directions composited from
  the vault frame, the project emblem and type; the second is the one that won.
- `make-emblem-h.py`, `make-emblem-png.py` - emblem artwork into `src/emblem.h`
  (the console build has no image loader).
- `make-logo-h.py` - the PS4 wordmark into `src/ps4logo.h`.
- `make-ps-mark.py` - the PlayStation mark baked into an alpha map.
- `hd-pass.py`, `hd-pass2.py`, `hd-pass3.py` - three passes that moved looks
  drawn on the old half-resolution grid to the HD grid; kept as the record of
  what each pass changed.
- `sheet.py` - renders every look and lays them out as one contact sheet
  (the predecessor of `make shots`).

If one of these is ever needed again, run it and say so in the ledger; if one is
known broken, say that here rather than letting a reader discover it.
