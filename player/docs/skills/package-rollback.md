---
name: package-rollback
description: Keep one promoted, hash-verified package as the way back, promote only after a logged hardware test, and revert on the console in a fixed order without losing config.ini, playlists or themes. Use before publishing any build, and the moment an installed build breaks something.
---

# The way back

Delivery had no reverse gear. The rollback hashes for v150-v152 existed as prose
in `docs/LEDGER.md`, and nothing said what to do when the package on the console
is worse than the one before it. The packages are fake-signed and produced on a
machine with no console in the loop, so this is the only safety net the project
has.

## The failure it prevents

- **A build promoted to "known good" without ever running.** Every package from
  v140 to v153 is built and unrun. Build-verified is not known-good; a gate is a
  statement about the archive, not about the television.
- **A revert that silently eats the owner's data.** `config.ini`, the last-played
  keys, the theme choice and the playlists live in `/data/ultimate-ps4-media-player/`
  and survive an app reinstall — but only if the revert is done in the order
  below. Deleting the wrong thing, or installing over a newer schema without the
  migration rules, is how a rollback becomes a second incident.
- **A release page that quietly loses its own history.** Replacing an asset or
  deleting a note makes a bad build look like it never shipped.

## 1. The record

`docs/KNOWN-GOOD.md` is the rollback register. One row per promoted package:

| field | what it holds |
|---|---|
| version | `vNNN`, and the filename exactly as archived |
| bytes | from `stat`, not from a note |
| MD5 | `md5sum` of the archived file — the project's package identity |
| SHA-256 | `sha256sum` of the same file — what a release page can be checked against |
| build id | `vN.NN-<source hash>` read back out of `eboot.bin` — proves the source |
| gate | the `check-pkg.py` count at build time (17/17 today) |
| console | model number and firmware, base or Pro — separately |
| test row | the date and the `docs/HARDWARE-TESTS.md` row that promoted it |
| supersedes | the entry this one replaced, so the chain is walkable |

The table starts empty on purpose. Its first row is the first build that has a
hardware test naming the three checks it passed.

## 2. The promotion rule

A package becomes known-good only when all four are true:

1. it passed the 17-item package gate, and the archived file is the gated file
   (same MD5);
2. it has a row in `docs/HARDWARE-TESTS.md` at the level **verified on
   hardware**;
3. that row names the console model, the firmware, the GoldHEN version and what
   was checked;
4. the previous entry is still archived, byte-identical, and named as the
   fallback.

Nothing promotes a build on a render, a gate, an owner's "looks fine" in chat,
or another AI's report. A rollback entry is not deleted when it is superseded —
it moves down the table, because the point of the register is the chain.

## 3. Reverting on the console, in this order

1. **Pull the evidence first.** FTP from `/data/ultimate-ps4-media-player/`:
   `app.log`, `app.old.log`, `config.ini`. The bad run's log is the only thing
   that cannot be recovered later, and `config.ini` is what the revert must not
   damage.
2. **Move the known-good package to `/data/pkg/`** over FTP (port 2121,
   GoldHEN → Server Settings → FTP on). Keep the bad package there too; do not
   delete it, it is the evidence.
3. **Package Installer** → package source **Hdd [`hdd:/data/pkg/`]** → pick the
   older version.
4. **If the installer refuses a lower version:** delete the installed app from
   the home screen (Options → Delete), then install again. `/data` is not part of
   the package and is not removed by that delete; confirm it afterwards rather
   than assuming it.
5. **Check, in this order:** the app boots (no "Cannot start the application");
   `app.log`'s build line names the older `BUILD_ID`; the config line reports
   the same key count with `bad 0` and `unknown 0`; the last-played track,
   picture and video are still there; the chosen skin is still chosen.
6. **Log it.** A row in `docs/LEDGER.md`: what broke, which package went back,
   the build ids on both sides, and what the pull showed. A revert nobody wrote
   down is a revert the next agent will repeat.

Do not write USB instructions into a hand-off. This console moves files by FTP
only (see `ps4-console-loop`); a USB recipe nobody has run is a loop that cannot
be followed.

## 4. Config and data migration

A downgrade must be boring. The rules are already law in `AGENTS.md` G6; here is
what a package author owes them:

- **Every new key ships with a default and a range**, in `src/appcfg.c`'s table,
  so a config written by an older build loads without a warning.
- **A renamed key stays readable as an alias for one version** and logs
  `config key renamed <old> -> <new>`. A removed key is logged as ignored.
- **The startup line is the test:** `config loaded … (N keys, M missing, B bad,
  U unknown)`. After a downgrade, `bad` and `unknown` must still be 0 — a rise is
  our migration bug, not the owner's mistake.
- **A format version goes in the file** the first time a key is removed or its
  meaning changes, so a downgrade can refuse rather than guess.
- **Never reset to defaults silently.** A downgrade that cannot understand a
  value keeps it in place and says so in the log.

## 5. Marking a bad release honestly

If a package is already on the release page:

- edit the release notes: a `BAD — DO NOT INSTALL` line first, what it breaks,
  and the package to use instead;
- **keep the asset.** Deleting it destroys the ability to compare bytes, and the
  release page's own digest is evidence;
- name the known-good package and its SHA-256 in the same note;
- write the row in `docs/LEDGER.md`; a corrected note without a ledger row is a
  silent edit.

A new release is not the fix — the fix is a new version with a new row, after the
cause is known (`ps4-fault-triage`).

## 6. Base PS4 and PS4 Pro

A package verified on one model is verified on that model. The two consoles share
one system image and one package, so "it installs on the Pro" says nothing about
the base machine's frame time or its decoder behaviour. The register carries the
model in its own column, and a promotion reads "verified on CUH-7xxx, 12.52" or
"verified on CUH-12xx, 12.52" — never "verified on PS4".

## 7. Where this hands off

- **From:** `hardware-test-log` promotes a build here after a passed row;
  `round-closeout` and `release-checklist` cannot finish without an entry.
- **To:** `release-checklist` (the notes point at the known-good package),
  `ps4-console-loop` (the FTP and install mechanics), `ps4-pkg-build` (the gate
  and the archive copy).
- **On a failed revert:** stop and treat it as a new fault — `ps4-fault-triage`,
  one probe per run, three failed fixes and stop.

## Evidence boundary

A register with an entry proves one package was installed and checked on one
console, on one date. It does not prove the build is free of bugs, and it does
not make the newer build safe. The fallback is only real if the archived file is
still there and still hashes to the row.
