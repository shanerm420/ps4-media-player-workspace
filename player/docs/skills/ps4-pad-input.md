---
name: ps4-pad-input
description: Read the DualShock 4 directly on PS4: the exact OrbisPadData layout and button bits, opening for a signed-in user, Read vs ReadState, triggers as analog bytes, and the times when input is silently suppressed.
---

# Direct pad input, and the bits that are actually set

## Open, then read

```c
int32_t scePadInit(void);
int32_t scePadOpen(int32_t userID, int32_t type /* 0 = standard */, int32_t index, void *param);
int32_t scePadRead(int32_t handle, OrbisPadData *data, int32_t count);
int32_t scePadReadState(int32_t handle, OrbisPadData *data);
int32_t scePadClose(int32_t handle);
```

- `userID` comes from `sceUserServiceGetInitialUser` (or
  `sceUserServiceGetForegroundUser`). Load `libScePad`'s module and initialise
  UserService first; a bad user id fails the open, and a later read on handle
  `-1` fails with it.
- `scePadRead(handle, data, count)` with `count = 1` returns one report;
  `scePadReadState` returns the current state without queueing. For a UI, poll
  `ReadState` once per frame; use `Read` only if you must not miss a press.
- Open once, keep the handle. Opening and closing per frame is a leak and a stall.

## The struct, in order

```c
typedef struct OrbisPadData {
    uint32_t       buttons;
    stick          leftStick;        /* uint8 x, y — 0..255, centre 128 */
    stick          rightStick;
    analog         analogButtons;    /* uint8 l2, r2 — 0..255 */
    uint16_t       padding;
    vec_float4     orientation;      /* quaternion */
    vec_float3     acceleration;     /* g */
    vec_float3     angularVelocity;
    OrbisPadTouchData touch;         /* 2 fingers max */
    uint8_t        connected;
    uint64_t       timestamp;
    uint8_t        ext[16];
    uint8_t        count;
    uint8_t        unknown[15];
} OrbisPadData;
```

## Button bits (from `_types/pad.h`)

```
L3 0x0002   R3 0x0004   OPTIONS 0x0008
UP 0x0010   RIGHT 0x0020   DOWN 0x0040   LEFT 0x0080
L2 0x0100   R2 0x0200   L1 0x0400   R1 0x0800
TRIANGLE 0x1000   CIRCLE 0x2000   CROSS 0x4000   SQUARE 0x8000
TOUCH_PAD 0x100000
```

Note the shape of that table: the d-pad and the face buttons are not in the
order a keyboard-minded developer expects, and `L2`/`R2` appear both as a bit
(pressed) and in `analogButtons` (how far). Read both if you care about a
half-pressed trigger.

## The trigger trap in this project

A PS4 pad opened **through SDL** is not this API: SDL opens it as a plain
joystick with 6 axes and 20 buttons, in the pad's own report order (0 Cross,
1 Circle, 2 Square, 3 Triangle, 4 L1, 5 R1, 6 L2, 7 R2, 9 OPTIONS, 13 touchpad
click), and the triggers arrive as axes 4 and 5 rather than buttons. Measured on
the owner's console. If you mix SDL events with `scePadRead`, expect two
different truths about the same button.

## When input silently does nothing

- **A system dialog is open.** `SceMsgDialog`, `SceImeDialog` and the browser
  dialog own focus; your pad reads continue returning samples but the user's
  presses are going to the dialog. Design the loop so that "dialog is open" stops
  consuming the same buttons, or one press closes two things.
- **After the app loses foreground.** No input is delivered; the app must not
  interpret that as "the user is holding nothing" and act on a stale state.
- **`connected` is 0.** A disconnected pad reads as a zeroed struct, not an error.
  Check the flag before treating a sample as real.

## What this cannot tell you

- Whether the system's own gesture overlay (share, screenshot, PS button) will
  steal an input first — it can, and it does not report back.
- Anything about latency: the timestamp field is there, but this project has not
  measured pad-to-present latency, and a host number would not transfer.

## Do

- Poll once per frame and store the previous state, so you can detect an edge
  (`now & ~prev`) instead of a held button.
- Debounce by frame count, not by wall clock — the frame time on a console is not
  what a `sleep(50)` assumes.
- Log an unknown button bit rather than ignoring it: the mask above is the pad's,
  and a firmware may add one.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the pad entry points and the data layout.
- **To:** `ui-screen-authoring` — a button that changes nothing visible is not mapped, it is drawn.
- **The join:** input silently suppressed, so a correct mapping reads as an inert prompt and the label gets blamed instead of the open call (the `SQ SHUFFLE` case).
- **Stop:** all twenty buttons pressed once, each with its effect named. Stop when the map is complete.
