---
name: ps4-web-browser-dialog
description: Show a web page from a PS4 app: either hand it to the system Internet Browser, or host it in an in-app browser dialog with a caller-sized window. Includes the real argument list the SDK header gets wrong, the module id, the 328-byte parameter block with its address-derived check value, and the poll loop.
---

# Two ways to show a page, and only one of them is documented

## A. Hand the URL to the system Internet Browser

```c
int32_t sceUserServiceInitialize(void *);                            /* NULL */
int32_t sceSystemServiceLaunchWebBrowser(const char *uri, void *reserved); /* NULL */
```

- The module must be loaded first: `sceSysmoduleLoadModuleInternal` with
  `0x80000011` (UserService) and `0x80000010` (SystemService).
- `orbis/SystemService.h` declares this as `void sceSystemServiceLaunchWebBrowser();`.
  That is wrong. Declare the real ABI yourself; see `ps4-sdk-api-surface`.
- NID `FFEDE163ECBC6CDA`, encoded `-+3hY+y8bNo`, logical library
  `libSceSystemServiceWebBrowser` inside `libSceSystemService.sprx`.
- **The app keeps running behind the browser.** The browser is a separate process;
  a local HTTP daemon keeps serving while the user browses. This is the pattern
  every "browser app" in the scene uses.
- The PS4 browser begins on `psno:`/`psns:` scheme handling and loads
  `libSceSystemService` for it — the same library you called.

**Local URLs:** the browser is sandboxed and may refuse `127.0.0.1`. Ask
`sceNetCtlGetInfo(14)` for the console's LAN address and open
`http://<lan-ip>:<port>/`; fall back to loopback only when there is no address.
Log which one you used — a black screen with no log is the alternative.

## B. An in-app browser dialog (full screen, or a window you size)

This exists on PS4: ps4libdoc has a real dump of
`/system/common/lib/libSceWebBrowserDialog.sprx`, sysmodule id
**`ORBIS_SYSMODULE_WEB_BROWSER_DIALOG = 0x00AB`**, exporting 13 symbols:

```
sceWebBrowserDialogInitialize      sceWebBrowserDialogOpen
sceWebBrowserDialogOpenForPredeterminedContent
sceWebBrowserDialogGetStatus       sceWebBrowserDialogUpdateStatus
sceWebBrowserDialogGetResult       sceWebBrowserDialogClose
sceWebBrowserDialogTerminate       sceWebBrowserDialogSetCookie
sceWebBrowserDialogResetCookie     (+3 unnamed)
```

Its own dependencies name the order: `libSceCommonDialog`, `libSceUserService`,
`libSceSystemService`, `libSceSysUtil`.

### The sequence, in this order

1. `sceCommonDialogInitialize()` — the shared dialog subsystem comes up first or
   the browser's own initialize fails.
2. Load module `0x00AB`.
3. `sceWebBrowserDialogInitialize()`.
4. Fill the parameter block (below) and `sceWebBrowserDialogOpen(&param)`.
5. Once per frame: `sceWebBrowserDialogUpdateStatus()`.
   `Running` (2) → keep drawing; `Finished` (3) → stop.
6. `sceWebBrowserDialogGetResult(&result)` — 256-byte block, `int Result` at 0.
7. `sceWebBrowserDialogClose()`, `sceWebBrowserDialogTerminate()`, unload.

### The 328-byte parameter block

| off | field | notes |
|---|---|---|
| 0 | `uint64_t BaseParam.Size` | **48** |
| 44 | `uint32_t BaseParam.Magic` | `0xC0D1A109 + (uint32_t)(uintptr_t)&BaseParam` |
| 48 | `uint64_t Size` | **328** |
| 56 | `int Mode` | 0 invalid · 1 full presentation · **2 caller-sized window** |
| 60 | `int UserId` | must be a signed-in user — see below |
| 64 | `char *Url` | null-terminated |
| 72 | `void *CallbackInitParam` | |
| 80 | `uint16_t Width` | mode 2 |
| 82 | `uint16_t Height` | mode 2 |
| 84 | `uint16_t PositionX` | mode 2 |
| 86 | `uint16_t PositionY` | mode 2 |
| 88 | `uint32_t Parts` | which interface parts to show |
| 92 | `uint16_t HeaderWidth` | 94 `HeaderPositionX`, 96 `HeaderPositionY` |
| 100 | `uint32_t Control` | which buttons the user may use |
| 104 | `void *ImeParam` | optional text-entry parameters |
| 112 | `void *WebViewParam` | optional view parameters |
| 120 | `uint32_t Animation` | presentation animation |
| 128 | — | zeroed to 328 |

**The check value is derived from the block's own address.** Fill it in where the
block lives and never copy the block afterwards; a `memcpy` between filling and
the call makes the service reject it with no useful error.

**`UserId`:** call `sceUserServiceGetInitialUser(&uid)` and pass that. `0` and
`-1` are not in the list of signed-in users, and the dialog refuses to open.

### Cookies and the allow-list

- `sceWebBrowserDialogSetCookie(&p)`: 280-byte block, `Size` at 0, `char *Url` at
  8, `char *Cookie` at 16.
- `sceWebBrowserDialogResetCookie(&p)`: 264-byte block, `Size` at 0.
- `sceWebBrowserDialogOpenForPredeterminedContent(&param, &allow)`: skips the
  parental-control check and restricts the browser to the allow-list — a
  424-byte block, `Size` at 0, then **20** domain slots (`uint64_t` each, each a
  null-terminated address or null). For a shell that only ever shows its own
  pages, that is the safer call.

## What is verified, and what is not

- **Verified:** the module exists on PS4 with those 13 export names (ps4libdoc
  dump); the sysmodule id is in the SDK's `_types/sysmodule.h`; the hand-off call
  is used by working homebrew.
- **Assumed:** that the PS4 block layout is field-for-field the PS5 one these
  offsets come from. Same dialog family, same symbol names, but no one has
  published a PS4 `Open` that returned 0 here. Treat the first successful `Open`
  on hardware as the proof, and record the return code.
- **Therefore:** try mode 1 first — it needs fewer fields to be right — and only
  then mode 2 with an explicit window rectangle. A `0x8xxxxxxx` from `Open` with
  mode 2 proves nothing about mode 1.

## Failure modes seen in this project

- Calling `LaunchWebBrowser` before UserService is initialised: crash, not an
  error code.
- Launching at `127.0.0.1` when the daemon bound `0.0.0.0`: browser opens, page
  never loads, no error anywhere.
- Assuming the call blocks until the browser closes: it does not, so the daemon
  must already be accepting connections before the launch.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the module id and the call that the header gets wrong.
- **To:** `ps4-web-engine-ceiling` — what the page may contain is decided by the engine that will draw it.
- **The join:** the 328-byte parameter block built from the header's argument list, which produces a dialog that never opens and a check value derived from the wrong address.
- **Stop:** one dialog opened and closed on the console. Stop there; the page's content is the next playbook's problem.
