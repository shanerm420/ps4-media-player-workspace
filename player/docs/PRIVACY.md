# What this app sends, and when

This is the same text a user reads on **Help → page 2**, in the app itself. It
is here so it can be read, quoted and checked without installing anything, and
so a change to it has to be a change to a file in the repository.

## The short version

**One anonymous message per install. Never a second one.**

Not per launch, not per track, not per update, not after a reinstall that keeps
the app's data folder. It exists so the owner can tell how many people actually
use the player, which a log per launch cannot answer: one person playing daily
would look like hundreds of people a year.

## What is in the message

| Field | Example | Why |
|---|---|---|
| `install` | `9f2c…` (32 hex characters) | a random id made on this console the first time the app runs. It is not a console id, not a MAC address, not a PSN account, not a hardware serial. |
| `version` | `1.78` | which build is in use |
| `build` | `v1.78-3a40a029f3d6` | which source produced it |
| `firmware` | `12.52` | which console firmware it runs on |
| `neo` | `1` | whether the console is a Pro, because the player's quality ladder behaves differently there |
| `schema` | `1` | so the receiving end can change shape later without guessing |

That is the whole body. There is no free-text field and no field for anything a
person typed, played or owns.

## What is never sent

- no file names, folder names or paths;
- no library, playlists, queue, history, favourites or settings;
- no IP address is recorded by the app (the receiving server sees one, as every
  web server does; see *The receiving end* below);
- no log, no frames, no screenshots, no crash dumps;
- nothing from any other application on the console.

The log (`player.log`) stays on the console. It is not uploaded anywhere, and
the Settings screen no longer offers to send it.

## How "once" is guaranteed

Three things, in this order:

1. **`install.id`** — written once, on the first launch, at
   `/data/ultimate-ps4-media-player/install.id`. Every later launch reads it.
   If it cannot be written, the count is skipped rather than sent without one.
2. **`counted`** — a marker file written **only after the server answered 2xx**.
   If a launch finds it, no request is made at all; the log says
   `usage: install … already counted, no request sent`.
3. **One caller** — nothing else in the app can start this request. There is no
   button for it, no timer, and no retry loop.

A failed attempt (no network, server down) is retried **once on the next
launch**, never twice in one launch, until the server accepts it once.

Reinstalling the package over itself keeps `/data`, so the id and the marker
survive and it is not counted again. Deleting the app's data folder or using a
different console makes a new install and therefore a new count — the honest
limit of this method, and the reason the receiving end also de-duplicates by
`install` id.

## Turning it off

Either is enough:

- `[net] counting = 0` in `config.ini` — nothing is sent, ever;
- leave `[net] count_url` empty — nothing is sent, ever.

The app still works fully with the count off. The Settings screen shows the
state in one line (`Install count: off`), and so does the Help page.

## The receiving end

The endpoint is a small Cloudflare Worker plus D1 in `tools/count/` in this
repository: `worker.js`, `schema.sql`, and a README with the deploy steps and
the queries. It stores one row per install id (`INSERT OR IGNORE` on the primary
key), so even a duplicate request cannot inflate the number.

It records the timestamp the row was first seen and the version/firmware from
the body. It does **not** need cookies, headers or anything else. Cloudflare's
own request logs are outside this app's control; the Worker does not read or
store the caller's address.

Owner queries (in `tools/count/README.md`):

- total installs ever: `SELECT COUNT(*) FROM installs;`
- installs active in the last 30 days: `SELECT COUNT(*) FROM installs WHERE last_seen >= date('now','-30 days');`
- by version: `SELECT version, COUNT(*) FROM installs GROUP BY version;`

## Updates

**There is no in-app updater.** v178 removed the code that checked for, downloaded
and installed a newer package; that code is gone, not disabled.

New versions are published as a **new package** (`Ultimate-Media-Player-vNNN.pkg`)
that the user installs the same way as the first one — Package Installer, source
`Hdd`, pick the new file. The previous package stays as the rollback.

## What is not proven yet

The request path (PS4 `sceHttp` POST to an HTTPS endpoint) is the one recorded as
unverified in `docs/REMOTE.md` since v172: it compiles, it is the same call shape
that already shipped, and **no console run has confirmed it**. Until one does,
treat the count as "should work", not "works". Everything about *when* it is sent
is local file logic and can be checked in `player.log` without any network at all.
