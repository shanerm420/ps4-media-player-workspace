# Reporting and updates

**v178 replaced what was here.** This file used to describe two features: an
in-app updater that checked a JSON document, downloaded a package and handed it
to `sceAppInstUtilAppInstallPkg`, and a log upload that POSTed the log tail to a
`[net] log_url`. The owner removed both on 2026-11-29:

> "take out the update part and change the log part to an address that we can
> check to see how many users are actually using the App … make sure it states
> it in the information section of the app for transparency … make a system so
> it only logs a system one time so there's not competing logs being built on
> our side."

## What is left

One anonymous install count, described for a user in `docs/PRIVACY.md` and on the
app's own Help screen (page 2). In one line: **one message per install, ever**.

| | v177 and earlier | v178 |
|---|---|---|
| Log upload | POST to `[net] log_url`, manually from Settings | removed; the log stays on the console |
| Update check | GET `[net] update_url`, download, install in-app | removed entirely |
| Network at launch | log push (if armed) and update check on a button | one count, once per install |
| Config keys | `log_url`, `update_url`, `auto_send` | `count_url`, `counting` |

The old keys are no longer read. `config.ini` will report them as unknown keys at
startup (`config loaded … U unknown`), which is the project's own way of saying a
key has gone; the values remain in the file untouched for the owner to delete.

## Why one message and not a log

A log per launch answers "how many runs", not "how many people": one owner
playing daily looks like 300 users a year. The count answers the question the
owner actually asked, and it costs a user one anonymous request on first run and
nothing afterwards.

The three guarantees, all local and all visible in `player.log`:

1. `install.id` is written once, and reused.
2. `counted` is written only after a 2xx, and its presence stops every later
   attempt before a socket is opened.
3. Nothing else in the app can start that request — no button, no timer.

Log lines to look for:

```
usage: counting=1 count_url=https://…
usage: first launch of this install, sending one count
usage: POST -> HTTP 204 rc=0x00000000
usage: this install is counted once; no further message will be sent from it
```

and on every launch after that:

```
usage: install 9f2c… already counted, no request sent
```

## Updates are packages

There is no in-app update path. A new version is
`Ultimate-Media-Player-vNNN.pkg`, installed from Package Installer → `Hdd` →
pick the file, exactly like the first install. The previous package stays beside
it as the rollback. This is also why the app can promise it never downloads or
installs anything.

## Still unproven on hardware

The HTTPS POST from `sceHttp` on this firmware is **not** verified by a console
run. It is the same call shape that shipped in v172 for the log push (template →
connection → request → send → read → delete in reverse), and the same code path
is compiled into v178. What *is* verifiable without a console: every decision
about whether to send (config, marker, id) is local file logic and is logged.

If the first console run shows `usage: POST -> HTTP -1`, the count did not land;
the app will try once on the next launch. That is the one open question in this
file, and the test that settles it is a launch with `count_url` set and
`player.log` pulled afterwards.
