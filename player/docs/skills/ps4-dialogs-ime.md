---
name: ps4-dialogs-ime
description: Put system UI on screen from a PS4 app - message dialogs with progress bars, the on-screen keyboard for text entry, system notifications - with the initialisation order, the per-frame status contract, and the one SDK header whose signatures can be trusted.
---

# System UI an app is allowed to use

Every dialog is drawn by the system, not by your renderer. You own only the
lifecycle: initialise once, open, poll every frame, read the result, close.

## Order that holds for all of them

1. `int32_t sceCommonDialogInitialize(void)` — the shared subsystem, first.
2. Load the dialog's module through `sceSysmoduleLoadModuleInternal`:
   `ORBIS_SYSMODULE_MESSAGE_DIALOG = 0x00A4`, `ORBIS_SYSMODULE_IME_DIALOG = 0x0096`,
   `ORBIS_SYSMODULE_WEB_BROWSER_DIALOG = 0x00AB`,
   `ORBIS_SYSMODULE_COMMON_DIALOG = 0x80000018`.
3. The dialog's own `...Initialize()`.
4. `...Open(&param)`.
5. `...UpdateStatus()` once per frame until it returns `Finished` (3).
6. `...GetResult(&result)`, then `...Close()`, `...Terminate()`.

`bool sceCommonDialogIsUsed(void)` reports whether one is already open. **One
dialog at a time** — a second `Open` while one runs is refused, and the refusal
looks like "the dialog does not work".

## Status values (shared by every dialog)

```
0 None          subsystem not initialised
1 Initialized   up, nothing open
2 Running       open and drawing
3 Finished      read the result now
```

`UpdateStatus()` advances the dialog and returns the new state; `GetStatus()`
only reads it. **A dialog that appears frozen is nearly always a loop that stopped
calling `UpdateStatus()`** — it is the pump, and your frame timer is what drives
it.

## Message dialog — the one header you can trust

`orbis/MsgDialog.h` is the only header measured with 0 of 10 declarations bare.
Use it as written:

```c
int32_t sceMsgDialogInitialize(void);
int32_t sceMsgDialogOpen(const OrbisMsgDialogParam *param);
OrbisCommonDialogStatus sceMsgDialogGetStatus(void);
OrbisCommonDialogStatus sceMsgDialogUpdateStatus(void);
int32_t sceMsgDialogGetResult(OrbisMsgDialogResult *result);
int32_t sceMsgDialogClose(void);
int32_t sceMsgDialogTerminate(void);
int32_t sceMsgDialogProgressBarSetMsg(OrbisMsgDialogProgressBarTarget target, const char *barMsg);
int32_t sceMsgDialogProgressBarSetValue(OrbisMsgDialogProgressBarTarget target, uint32_t rate);
int32_t sceMsgDialogProgressBarInc(OrbisMsgDialogProgressBarTarget target, uint32_t delta);
```

A progress bar dialog is the honest way to show "installing / downloading" —
it is the console's own UI, so it cannot look wrong, and it is the only progress
the user sees while your frame loop is busy.

## On-screen keyboard

`sceImeDialog` only has four trustworthy signatures (`Init`, `GetStatus`,
`GetResult`, `Term`); the rest are `void name();` name lists:

```c
int32_t sceImeDialogInit(const OrbisImeDialogSetting *param, OrbisImeSettingsExtended *ext);
OrbisDialogStatus sceImeDialogGetStatus(void);
int32_t sceImeDialogGetResult(OrbisDialogResult *result);
int32_t sceImeDialogTerm(void);
```

- The settings struct carries a **user id**; take it from
  `sceUserServiceGetInitialUser`. Without a signed-in user the dialog does not
  appear.
- The result carries the text buffer you supplied, plus an enter/cancel `result`
  code — read the code, not just the string, or a cancel looks like an empty
  entry.
- `sceImeDialogForceClose()` and `sceImeDialogAbort()` exist and are declared
  bare; use them only to recover a stuck dialog, never as the normal path.

## Notifications

```c
void sceSysUtilSendSystemNotificationWithText(int type, const char *message);
```

Real signature (from `SysUtil.h`). It draws in the corner over everything,
including the system browser — which makes it the only way to tell the user
something while a page is on screen. Keep it to one line, and never use it as the
app's error channel: it disappears.

## Screenshot overlay

`sceScreenShotSetOverlayImage(path, x, y)` sets an **overlay** drawn into
captures, not a capture. It does not take a screenshot; it decorates the ones the
system takes. Do not build a capture feature out of it.

## Traps

- Initialising a dialog without `sceCommonDialogInitialize()` first: `Initialize`
  fails, and the failure is the only clue.
- Opening before loading the module: crash, not a code.
- Polling with `GetStatus()` in the frame loop: nothing advances.
- Closing before `Finished`: the subsystem stays `used` and the next dialog is
  refused.
- Drawing your own UI underneath a modal dialog and expecting the user to ignore
  it: the system dialog takes focus, so stop the tutorial/prompt behind it, or
  the screen shows two competing instructions.
- Reading a dialog's pixels back and judging them: they are composited by the
  system after your frame, so what you screenshot is not what the user sees.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the dialog and IME entry points, with their real argument lists.
- **To:** `ui-screen-authoring` — a dialog is a surface with its own focus contract, not a modal bolted onto a screen.
- **The join:** the per-frame status contract ignored, so the dialog draws and never returns, and the app appears to hang with the log still running.
- **Stop:** three attempts, then report the system dialog as unavailable on this firmware rather than guessing at its init order.
