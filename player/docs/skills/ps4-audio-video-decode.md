---
name: ps4-audio-video-decode
description: Play video and sound on PS4 with the hardware decoder and sceAudioOut: the AvPlayer lifecycle, NV12 output and its pitch rules, why video only flows while audio is pulled, the codec ceiling, and the thread-stack trap that breaks HTTP playback.
---

# Video and audio, on a console with a fixed-function decoder

## What the hardware can decode

H.264/AVC and HEVC/H.265. That is the whole list. AV1, VP9 and VVC have no PS4
decode block and cannot be decoded in real time in software on this CPU — a
software path is for small files and still images, not for playback. Say so in
the UI instead of failing silently: a codec table the user can read beats a black
frame.

## AvPlayer: the lifecycle

`AvPlayer.h` is 65 lines of bare `void sceAvPlayerX();` — name list, no
signatures. The shapes below come from working PS4 players:

```c
SceAvPlayerHandle sceAvPlayerInit(SceAvPlayerInitData *data);
int32_t sceAvPlayerAddSource(SceAvPlayerHandle, const char *filename);
int32_t sceAvPlayerAddSourceEx(SceAvPlayerHandle, SceAvPlayerSourceType, const char *filename);
int32_t sceAvPlayerEnableStream(SceAvPlayerHandle, uint32_t streamId);
int32_t sceAvPlayerGetVideoData(SceAvPlayerHandle, SceAvPlayerFrameInfo *);
int32_t sceAvPlayerGetVideoDataEx(SceAvPlayerHandle, SceAvPlayerFrameInfoEx *);
int32_t sceAvPlayerGetAudioData(SceAvPlayerHandle, SceAvPlayerFrameInfo *);
uint64_t sceAvPlayerCurrentTime(SceAvPlayerHandle);
int32_t sceAvPlayerJumpToTime(SceAvPlayerHandle, uint64_t);
int32_t sceAvPlayerPause / Resume / Stop / Close(...);
```

Init data that is known to work: `memoryReplacement.allocate/deallocate` and
`allocateTexture/deallocateTexture` (AvPlayer allocates through you),
`debugLevel = SCE_AVPLAYER_DBG_NONE`, `basePriority = 160`,
`numOutputVideoFrameBuffers = 4`, `autoStart = 1`, `defaultLanguage = "en"`.
`AddSourceEx` with `SCE_AVPLAYER_SOURCE_TYPE_HLS` for `.m3u8`, plain `AddSource`
otherwise.

**With `autoStart`, the first event is PLAY — there is no READY.** Code that
waits for READY hangs before the first frame. STOP arrives at the end.

## The three facts that decide whether playback works

1. **`AddSource` with an `https://` URL fails.** Measured on FW 11.02. The
   supported path is AvPlayer's *file-replacement* callbacks, answered from your
   own I/O thread over your own HTTP stack.
2. **AvPlayer's own threads have tiny stacks.** Calling your HTTP client from
   inside its callbacks fails with `INSUFFICIENT_STACKSIZE` from `libSceHttp`.
   Answer the callbacks on a thread you created with a normal stack (1 MiB was
   enough in the app that documented this).
3. **Video frames only flow while audio is pulled at real-time pace.** An audio
   thread that calls `sceAudioOutOutput` — which blocks for one grain — is the
   clock. Pull video and skip the audio, and the decoder stalls after a few
   frames. This is the single least obvious thing about the API.

## What comes out of the decoder

**NV12**, from `GetVideoDataEx`:

- `pitch = align64(width)`, `height = align16(height)`, UV plane immediately after
  the aligned height.
- There is no YUV shader on Piglet, so a conversion to RGBA is done on a CPU
  thread — about **4 ms per 1080p frame** with SSE2, measured in a shipping PS4
  app. That is a real budget line, not a rounding error.
- Do not assume the frame buffer is reusable across calls; the buffer you were
  handed belongs to AvPlayer until you are told otherwise.

## Sound

```c
int32_t sceAudioOutInit(void);
int32_t sceAudioOutOpen(OrbisUserServiceUserId user, enum OrbisAudioOutPort port,
                        int32_t index, uint32_t numSamples /* grain */,
                        uint32_t freq /* 48000 */, uint32_t paramType);
int32_t sceAudioOutOutput(int32_t handle, const void *buf);   /* blocks one grain */
int32_t sceAudioOutSetVolume(int32_t handle, int32_t flag, int32_t *vol);
int32_t sceAudioOutClose(int32_t handle);
```

- `sceAudioOutOutput` blocks until the buffer is accepted — that is the feature,
  and it is what paces video.
- The user id is a signed-in user, same as everywhere else.
- Close the port before exit; an open port outlives a crashed app less than you
  would like.

## Order of work, when adding playback to a shell

1. Codec check first, and refuse politely what the hardware cannot decode.
2. Get audio pacing working on a file on disk (`/data`) before touching network.
3. Then range-request HTTP into the file-replacement callbacks.
4. Then HLS, which needs `AddSourceEx` and is a different path.

Skipping step 2 makes every later failure ambiguous between the network, the
container and the pacing.

## Boundaries

- The NV12 layout, the 4 ms conversion, the 11.02 stack failure and "first event
  is PLAY" are another project's measurements, quoted here as such — not
  reproduced in this project.
- Frame times from a host build predict nothing. The decoder is hardware.
- This project has not measured playback on its own console; treat all of the
  above as `verified elsewhere` until it is.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the AvPlayer and `sceAudioOut` signatures are the entry condition.
- **To:** `ps4-console-loop` for the run, and `hardware-test-log` for what the run is allowed to claim.
- **The join:** a silent picture is a decoder question and not a video one: video only flows while audio is pulled, so debugging the video path first spends the console trip on the wrong subsystem.
- **Stop:** two codec refusals on the same file means the file is outside the ceiling, not that the code is wrong. Mark it unsupported and stop.
