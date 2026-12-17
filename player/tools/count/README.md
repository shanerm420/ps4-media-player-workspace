# The install counter

One Worker, one D1 table, one row per install. The app sends **one** message the
first time it runs on a console and never again (`docs/PRIVACY.md`). This folder
is the receiving end, so the number the owner reads is reproducible from the
repository instead of being a claim.

## What it answers

- **How many people use the app** → `total_installs` (one row per install id).
- **When they arrived** → `per_day` (grouped by first_seen).
- **Which versions are out there** → `by_version`.

It deliberately does **not** report "active users": the app never sends twice, so
any "active" figure would be invented. Daily *new* installs are the real signal.

## Deploy once

Needs a Cloudflare account and `wrangler` (`npm i -g wrangler`), and a free D1
database.

```bash
cd tools/count
wrangler login
wrangler d1 create ump-count
# copy the database_id it prints into wrangler.toml
wrangler d1 execute ump-count --remote --file=schema.sql
wrangler deploy
```

Then set a stats secret so only the owner can read totals:

```bash
wrangler secret put STATS_TOKEN      # type a long random string
```

The Worker prints its URL (`https://ump-count.<you>.workers.dev`).

## Point the app at it

In `config.ini` on the console:

```ini
[net]
count_url = https://ump-count.<you>.workers.dev/count
counting = 1
```

That is the only address the app ever contacts. Leaving it empty, or setting
`counting = 0`, means nothing is sent at all.

## Read the numbers

```bash
curl "https://ump-count.<you>.workers.dev/stats?token=<STATS_TOKEN>"
```

Or straight from the database:

```bash
wrangler d1 execute ump-count --remote --command "SELECT COUNT(*) AS installs FROM installs;"
wrangler d1 execute ump-count --remote --command "SELECT substr(first_seen,1,10) d, COUNT(*) n FROM installs GROUP BY d ORDER BY d DESC LIMIT 30;"
wrangler d1 execute ump-count --remote --command "SELECT version, COUNT(*) n FROM installs GROUP BY version ORDER BY n DESC;"
```

## Why a duplicate cannot inflate it

`install_id` is the primary key and the insert is `INSERT OR IGNORE`. The same
console sending twice — a bug, a reinstall with a preserved data folder, someone
replaying the request — updates `last_seen` and changes no count. The app also
refuses to send twice on its own side (a `counted` marker in its data folder),
so both ends have to fail before a number is wrong.

## What it stores

Exactly the six fields in `docs/PRIVACY.md`: id, first seen, last seen, version,
build, firmware, and whether the console is a Pro. No address, no headers, no
cookies. Cloudflare's own edge logs exist independently of this Worker and are
not read by it.
