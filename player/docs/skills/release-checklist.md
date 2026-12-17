---
name: release-checklist
description: Publish a package in one pass that cannot be wrong about itself - bytes and digests read from the asset, claim levels taken from the hardware log, a rollback entry written first, and notes that name the models tested and the models not. Use before publishing or editing a release, never after.
---

# Publishing without overclaiming

The GitHub release page for v1.0.0 already does most of this well — digests read
from the asset, an install path, honest wording. What it does not do is say which
consoles ran it, and the notes for v147-v153 have never been written at all.
This playbook makes the practice repeatable, and it is where `round-closeout`
hands a finished round over to the public record.

## The failure it prevents

- **A release described as tested.** The single most damaging sentence in a
  homebrew release is "tested and working" written by someone who only compiled
  it. The claim levels from `hardware-test-log` are the only permitted wording.
- **Bytes quoted from prose.** A byte count retyped from a build log is a guess
  with a decimal point. It is read from the file, and the published digest is
  checked against a fresh download.
- **No way back published with the way forward.** A release that does not name
  the previous known-good package leaves its users with no instruction if it
  misbehaves.
- **A settings or theme change nobody documented.** A new key with no default or
  a skin that no longer validates turns a routine update into a support thread.

## 1. The checks, in order

Each line is a command or an inspection, and none may be skipped silently.

1. **Version and filename.** `Ultimate-Media-Player-vNNN.pkg`, one package for
   this build, no zip, and the version in the name matches `BUILD_ID`.
2. **Bytes.** `stat -c %s` on the archived file, not on a copy, not from a note.
3. **Hashes.** `md5sum` and `sha256sum` of that same file. MD5 is the project's
   identity; SHA-256 is what the release page and a downloader can check.
4. **Build id.** `tools/check-pkg.py` reads `BUILD_ID` out of `eboot.bin` and
   confirms the archive came from the source tree that was built.
5. **Gate.** The 17-item package check passed in this build, and the archived
   file is the gated file.
6. **Signing status, stated plainly.** Fake-signed with the OpenOrbis `fake_*`
   keys; it installs on a jailbroken console running HEN or GoldHEN, and it will
   not install on a stock machine. Say so in those words.
7. **Install steps, from this project's loop.** FTP to `/data/pkg/` on port 2121,
   then **Package Installer** → **Hdd [`hdd:/data/pkg/`]** → pick the version.
   A USB recipe is not part of this setup and must not be offered as if it were
   tested here (`ps4-console-loop`).
8. **Claim levels.** Every status sentence in the notes is built, verified in
   build or verified on hardware, and comes from `docs/HARDWARE-TESTS.md`.
9. **Models and firmware.** The row(s) that exist, named by model number and
   firmware; and an explicit "not tested on" line for the other model and for
   any firmware the project has not seen.
10. **Rollback first, then publish.** A `package-rollback` entry exists and the
    notes name the previous known-good package with its SHA-256. If the register
    is empty, the notes say that instead of inventing a fallback.
11. **Settings and theme schema.** If any `config.ini` key was added, renamed or
    removed, `docs/SETTINGS-REFERENCE.md` is updated and the startup line still
    reports `bad 0`, `unknown 0` on a config written by the previous version.
    Themes: the skins in `src/ui.c` still validate against the four contrast
    thresholds, the default theme is unchanged, the `theme` key's range equals
    `ui_theme_count() - 1`, and `docs/THEME-RECIPE.md` §5 is followed for a new
    skin. Overrides: absent, or every one of them validating at load.
12. **Notes written to the template** below.
13. **Signed commits.** The tree published is the tree built: `git log --show-signature`
    on the release commit, and the source hash in `BUILD_ID` matches that tree.
14. **One package per build.** No second build under the same version, ever; a
    rebuild is a new `vNNN`.

## 2. The notes template

```
Ultimate Media Player vNNN

Status: built / verified in build / verified on hardware
  <one sentence per level that applies, no sentence above its evidence>

Package
  Ultimate-Media-Player-vNNN.pkg
  <bytes> bytes
  MD5      <hash>
  SHA-256  <hash>
  Build    vN.NN-<source hash>

Install
  Fake-signed (OpenOrbis); requires HEN or GoldHEN on a jailbroken console.
  FTP the package to /data/pkg/, then Package Installer -> Hdd -> vNNN.

Verified on
  CUH-xxxx (base/Pro), firmware x.xx, GoldHEN x.x — <what was checked>
Not tested on
  <the other model, other firmware, and anything the row says it did not cover>

What changed
  <three to six lines, the same ones the ledger row uses>

Rollback
  Previous known-good: vNNN, SHA-256 <hash>
  Revert order: docs/skills/package-rollback.md
```

## 3. Not yet true here, and named so it does not get claimed

- **`docs/THEME-RECIPE.md` exists as a specification, not as code.** The six
  skins are real and their contrast is computed; the palette still reads app
  constants rather than the skin, and per-element overrides are designed but
  not built — the Theme page reports `OVERRIDES NONE` because that is the
  truth. A skin can be authored and validated today; an app that follows it
  cannot yet be claimed.
- **No release notes exist for v147-v153.** Their rows in `MANIFEST.md` §4 are
  the record; a release page per build is not something this project has done,
  and the checklist says so rather than assuming one.
- **No promoted known-good package yet.** See `docs/KNOWN-GOOD.md`.

## 4. When publishing is not allowed

Publishing is the owner's decision (delivery rules: never upload or publish
without being asked). Running this checklist proves the release **could** be
published; it does not publish anything. The one thing that may be done without
asking is a local rehearsal: every command above, against the local file.

## 5. Where this hands off

- **From:** `round-closeout` (the gate passed, the rows are appended) and
  `hardware-test-log` (the claim levels and the model rows).
- **Needs:** a `package-rollback` entry, which needs a promoted known-good
  package, which needs a passed hardware row. That chain is the point: a release
  that cannot be rolled back does not ship.
- **To:** the release page itself, and `MANIFEST.md` §4 with the digest line.

## Evidence boundary

A completed checklist proves the published description matches the local file:
bytes, digests, build id, gate count and wording. It proves nothing about the
console beyond the hardware rows it cites, and it does not make an unrun build
tested. If the row does not exist, the notes say "built" and stop there.
