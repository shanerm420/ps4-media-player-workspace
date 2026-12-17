---
name: ps4-fs-paths
description: Find a directory a PS4 homebrew can actually write to, read its own packaged files, and write a log that survives a crash - the probe order, the app0 mount, the USB mounts, and why freopen and stat() cannot be trusted.
---

# Paths that exist, and paths that only look like they do

## Where your own files are

An installed package is a read-only image mounted at:

```
/mnt/sandbox/pfsmnt/<TITLE_ID>-app0      ->  /app0
```

`/app0` holds whatever the package carried (`sce_sys/`, assets, your files). It is
read-only. Anything you write must go somewhere else.

## Writable, in the order worth trying

```
/data/<you>              internal storage, survives the app and a reboot
/user/data/<you>         user-scoped internal storage
/mnt/usb0/<you>          USB stick, if one is mounted  (usb1..usb7 for more)
/mnt/ext0/<you>          external/extended storage
/tmp/<you>               last resort, gone on reboot
```

**Probe, do not assume.** Write a real file and check the result — a directory can
exist and still be unwritable, and `access(W_OK)` on this platform has lied
before:

```c
mkdir(path, 0777);                      /* create parents first, one level a time */
FILE *f = fopen(probe, "wb");           /* probe = path/.probe */
if (!f) { /* not this one */ }
else    { fclose(f); unlink(probe); /* usable */ }
```

This project's `paths.c` tries `/data`, `/user/data`, `/mnt/usb0`, `/mnt/ext0`,
`/tmp` in that order and logs which one won, so the console log always names the
directory in use.

## The log must survive the crash you are chasing

- Write it with `sceKernelOpen` / `sceKernelWrite` / `sceKernelFsync` and **fsync
  every line**. A log buffered in libc loses exactly the last lines you need.
- **`freopen` on stdout can fail silently** and leave an empty file even where the
  path is writable. This project hit that: the path was fine, the log was empty.
- One sink is enough. Extra sinks receive the logger's own lines but not the
  process's `printf` output, which produces a log with holes in it.
- Verified writable on the owner's console (12.52, GoldHEN): `/data`,
  `/data/pkg`, `/data/<appdir>` — proven by a log file that was written and read
  back, not by a `mkdir` returning 0.

## `stat()` is broken in this SDK

`struct stat` is misdeclared in the OpenOrbis headers, so `stat()` and `fstat()`
give nonsense. Replace them:

| instead of | use |
|---|---|
| `stat(p, &st)` to test existence | `fopen(p, "rb")`, or open a directory handle |
| `st.st_size` | `fseek(fp, 0, SEEK_END)` + `ftell`, or read until EOF |
| `st.st_mtime` | the app's own recorded value |

This project removed every `stat()` from `diag.c` and `download.c` for exactly
this reason; do not reintroduce one "just to check the size".

## Fios2 is the other file API

`Fios2.h` is one of the larger real headers (167 `sce*` mentions) and it is the
asynchronous/CDN-style reader the system itself uses. For an app like a shell or a
player, plain stdio over `/data` is enough and far easier to debug; reach for
Fios2 when you need async reads from a package image, not before.

## Traps

- Writing to `/app0`: it is the read-only image. The write fails, and a `fopen`
  returning NULL at startup looks like "the app has no storage".
- Assuming `/mnt/usb0` exists: probe it, and do not block startup waiting for a
  USB device that is not there.
- Path buffers: this platform's paths are long. This project uses 512-byte buffers
  for a directory and 700 for a file path, and truncation shows up as a file in
  the wrong place.
- Creating a directory tree: `mkdir` only makes the last component; walk the path
  creating each level, as `paths.c` does.
- Assuming the app's directory is its title id: it is whatever you choose under
  `/data`. Record it in the log, because the next person will need it to fetch the
  log over FTP.

## Boundary

The probe order above is this project's; the writability of `/data` is the
player's, on one console with GoldHEN. On another setup `/user/data` may be the
only writable one — which is why the code probes rather than hard-codes.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the file and logging entry points.
- **To:** `ps4-console-loop` — the log you pull is the reason any of this matters.
- **The join:** `freopen` on stdout can fail silently and leave an empty file on a writable path, so a missing log reads as a crash that never happened.
- **Stop:** the first path proven writable by a written-and-fsynced line. Stop probing there.
