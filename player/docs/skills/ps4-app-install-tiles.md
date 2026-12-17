---
name: ps4-app-install-tiles
description: Install, query and remove packages from inside a PS4 app with SceAppInstUtil, and know why the PS5 web-app tile recipe (param.json, deeplinkUri, applicationCategoryType 66048) does not apply on PS4 - where a home-screen entry is a package with param.sfo.
---

# Installing and answering for packages from inside an app

## What the SDK actually gives you

`AppInstUtil.h` has 51 declarations and 32 of them are bare `void name();`. The
ones with real signatures are the ones you need:

```c
int32_t sceAppInstUtilInitialize(void);
int32_t sceAppInstUtilTerminate(void);
int32_t sceAppInstUtilAppInstallPkg(const char *pkgPath, void *reserved);
int32_t sceAppInstUtilAppUnInstall(const char *titleId);
int32_t sceAppInstUtilGetTitleIdFromPkg(const char *pkgPath, char *titleId, int32_t *isApp);
int32_t sceAppInstUtilAppExists(const char *titleId, int32_t *exists);
int32_t sceAppInstUtilAppGetSize(const char *titleId, uint32_t *size);
bool    sceAppInstUtilAppIsInInstalling(const char *contentId);
int32_t sceAppInstUtilGetInstallProgress(const char *contentId, uint32_t *progress);
int32_t sceAppInstUtilGetInstallProgressInfo(const char *contentId, uint32_t *state,
            uint32_t *progress, uint32_t *progressSize, uint32_t *totalSize, uint32_t *restSec);
int32_t sceAppInstUtilAppRecoverApp(const char *titleId);
```

Call `Initialize` once before anything else and `Terminate` on the way out.
`GetTitleIdFromPkg` is the honest way to learn what a downloaded file is: it
reads the package's own `param.sfo` and tells you the title id and whether it is
an app — do that before showing an install button, not after.

Progress: `GetInstallProgressInfo` gives state, percent, bytes done, total and an
estimate. Show that, not a spinner; a 6 MB package and a 60 GB one both look like
"nothing is happening" otherwise.

## The tile: what PS4 has and what PS5 has

**This is the part that misleads.** The widely-copied recipe —

```
param.json:  applicationCategoryType 66048 ("Web Based Media App")
             deeplinkUri "http://127.0.0.1:8080/"
             downloadDataSize 256
installed with sceAppInstUtilAppInstallTitleDir
```

— is **PS5**. `param.json` does not exist on PS4 at all; PS4 metadata is
`sce_sys/param.sfo`, and the tile's category is the `CATEGORY` field (this
project uses `gd`), with no URL field of any kind. On PS5 the function used,
`sceAppInstUtilAppInstallTitleDir`, is not in the OpenOrbis header — applications
resolve it out of `libSceAppInstUtil.sprx` by NID. PS4 has no equivalent
published path.

**So on PS4 the app is the tile.** You ship a package, it appears on the home
screen with its `icon0.png`, and when it launches it does whatever it does —
including starting a daemon and handing a URL to the browser. There is no "URL
shortcut" object to create.

If a future firmware does expose a tile-install call on PS4, treat it as
`assumed` until a console shows the tile appearing: an install that returns 0 and
produces nothing is the normal failure here.

## Removing and recovering

- `sceAppInstUtilAppUnInstall(titleId)` and the `...ByUser` variant. Uninstalling
  the package that is currently running is not a thing to try.
- `sceAppInstUtilAppRecoverApp(titleId)` is what the system offers after a
  half-finished install. A package that installs as Corrupted Data has a build
  problem, not a recovery problem — see `ps4-pkg-build`.
- `sceAppInstUtilAppExists` before installing: re-installing over a running title
  is refused, and the refusal code does not say "it is already there".

## The launcher pattern, which is what a shell actually needs

1. Start the daemon and bind `0.0.0.0`.
2. Resolve the console's LAN address (`sceNetCtlGetInfo(14)`).
3. `sceUserServiceInitialize(NULL)`.
4. `sceSystemServiceLaunchWebBrowser("http://<lan-ip>:<port>/", NULL)`.
5. Keep serving; the app stays resident behind the browser.
6. Exit through `sceSystemServiceLoadExec("exit", NULL)`, not by returning from
   `main` — returning is known to crash on the way out in this project.

## Boundaries

- The `AppInstUtil` signatures above are the header's real ones and are safe to
  link; the 32 bare ones are not, and must be resolved and declared as in
  `ps4-sdk-api-surface`.
- Nothing here installs a package that is not fake-signed and installable on a
  HEN/GoldHEN console. A retail console refuses it, and the refusal is not a bug
  in your call.
- The PS5 comparison is researched, not measured here; it is included only so
  nobody copies a PS5 recipe onto a PS4 and concludes the API is broken.

## Where this hands off

- **From:** `ps4-pkg-build` — there is nothing to install until the package passes its gate.
- **To:** `ps4-console-loop` — the tile is how the package is found again after the installer closes.
- **The join:** a package that installs correctly and has no home-screen tile is invisible to its own owner, and the PS5 web-app recipe applied to PS4 produces a tile that never appears.
- **Stop:** one install per question. If the tile is missing after a correct install, read `param.sfo` before reinstalling.
