---
name: ps4-sdk-api-surface
description: Find out whether a PS4 system function actually exists, whether it can be linked, and what its real argument list is - because the OpenOrbis headers mostly declare `void name();` with no parameters, and the browser-launch call in them is declared wrong. Use before calling any system API for the first time.
---

# What the SDK gives you, and what it only pretends to give you

The OpenOrbis toolchain ships **163 headers** in `include/orbis` — from `Ajm.h` to
`Zlib.h`, including `WebKit2.h`, `WebBrowserDialog.h`, `ImeDialog.h`,
`AppInstUtil.h` and `Http.h`. The count is the good news. The declarations are
not.

## Measured: most of them have no argument list

Counted on v0.5.4, `decls` = every `sce*` declaration, `bare` = declared as
`void name();` with an empty parameter list:

| header | decls | bare |
|---|---|---|
| `UserService.h` | 340 | 330 |
| `Net.h` | 174 | 138 |
| `Http.h` | 105 | 74 |
| `Pad.h` | 85 | 67 |
| `RegMgr.h` | 44 | 38 |
| `Ssl.h` | 34 | 33 |
| `SysUtil.h` | 21 | 20 |
| `ImeDialog.h` | 14 | 10 |
| `UsbStorage.h` | 9 | 9 |
| `AppMessaging.h` | 8 | 8 |
| `MsgDialog.h` | 10 | **0** |
| `WebBrowserDialog.h` | 11 | **11** |

`MsgDialog.h` is the exception: its signatures are real and can be trusted.
`WebKit2.h` is 56 KB of `cairo_*()` and `void sceWebKit2X();` — a name list, not
an API.

## The case that matters here

`SystemService.h` declares:

```c
void sceSystemServiceLaunchWebBrowser();     // no parameters, no return
```

The real function is:

```c
int32_t sceSystemServiceLaunchWebBrowser(const char *uri, void *reserved);
```

Evidenced three ways: the payload SDK's `int (*)(const char *, void *)`; the
ps4libdoc dump naming NID `FFEDE163ECBC6CDA` / encoded `-+3hY+y8bNo`, exported
from `libSceSystemService` under the logical library
`libSceSystemServiceWebBrowser`; and every working sample calling
`sceSystemServiceLaunchWebBrowser(url, NULL)`.

In C an empty parameter list means "unspecified", so the wrong declaration does
not fail to compile — it compiles, links and silently discards your arguments.
That is the failure mode this whole procedure exists to prevent.

## Rule

**Declare the ABI yourself; never edit the SDK header.** Keep a `compat.h`:

```c
/* orbis/SystemService.h declares this with an empty parameter list. */
int32_t sceSystemServiceLaunchWebBrowser(const char *uri, void *reserved);
int32_t sceSystemServiceLoadExec(const char *path, const char *args[]);
int32_t sceSystemServiceHideSplashScreen(void);
```

Removing the `#include <orbis/SystemService.h>` for that file is fine as long as
the symbols still come from `-lSceSystemService`.

## Where a real signature comes from, in order

1. **The toolchain's samples** — `samples/` in the release, and any sample that
   calls the same function.
2. **ps4libdoc NID dumps** — proves the module *and the symbol* exist on a real
   console, and gives the NID for a `dlsym` fallback.
3. **Community SDKs that document modules** — the dialog, browser, IME and
   sysmodule families are written out field by field in SharpProspero (C#), which
   names every struct offset.
4. **Emulator symbol tables** (shadPS4's `LIB_FUNCTION("encodedid", "lib", ...)`)
   — give the arity and the NIDs, even where the body is stubbed.
5. **Your own console log** — a return code and a working call beat all of the
   above, and are the only thing you may quote as verified.

## Three separate questions, asked in this order

1. **Does the module exist on this console?** `libSce<Name>.sprx` in
   `/system/common/lib/`, or its ps4libdoc dump. `libSceGLESv2.sprx` does not
   exist; `libSceWebBrowserDialog.sprx` does.
2. **Is it linkable?** header + stub in `$OO_PS4_TOOLCHAIN/lib` → `-lSce<Name>`.
   No stub → load at runtime:
   `sceKernelLoadStartModule("/system/common/lib/libSce<Name>.sprx", 0,0,0,NULL,NULL)`
   then `sceKernelDlsym(handle, "sce<Name>Fn", (void**)&fn)`.
3. **Is it callable yet?** Some libraries fault if their module is not loaded
   first — load `libSceSystemService`, `libSceUserService` and
   `libSceCommonDialog` through `sceSysmoduleLoadModuleInternal` before the first
   call (ids `0x80000010`, `0x80000011`, `0x80000018`). A crash at the first call
   is a missing module, not a missing feature.

## Reading a failure

- A negative `0x8xxxxxxx` return is an answer: log it, name the step, move on.
- A crash on the call is a **setup** bug — module not loaded, pool not created,
  user not initialised.
- "The feature does not exist" is only true when the module is absent from the
  console's `/system/common/lib` listing. Anything else is your declaration, your
  setup or your arguments.

## Do not assert what you did not see

`void name();` is not documentation. A struct you copied from another console's
SDK is a hypothesis until a call returns 0 on this one. Mark each API
`verified` / `assumed` / `blocked` in the note that records it, exactly the way
the rest of this project's files do.

## Where this hands off

- **From:** any design that touches a subsystem for the first time, usually written against `feature-spec`.
- **To:** the platform playbook that owns the subsystem — `ps4-pad-input`, `ps4-fs-paths`, `ps4-net-http-ssl`, `ps4-dialogs-ime` or `ps4-gpu-piglet`. This one never stands alone.
- **The join:** the OpenOrbis headers declare `void name();` with no parameters, so a signature taken from the header compiles and passes the wrong arguments, and the browser-launch call in them is declared wrong outright.
- **Stop:** three sources agreeing, or the call is marked unverified and does not ship.
