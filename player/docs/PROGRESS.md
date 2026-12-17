# PROGRESS - read this first

A context window is not memory. This file is the memory: it survives a session
reset, and every session starts by reading it and ends by updating it.

The first command of every session is `python3 tools/session.py start`: it
prints the numbers below beside the values the tree actually has, the gate
receipts, and the one open item with its next step. `tools/session.py check`
fails when this file and the tree disagree, so a stale sentence here is a red
gate, not a typo.

## Where the build is

- Shipped: `files/Ultimate-Media-Player-v226.pkg`,
  MD5 `6a1d947f90faa0c46f1450e28b1b910e`, build id `v2.26-56ac1de0c635`.
- v226: RAVE DJ is rebuilt and measured at **48.2 ms** at 640x360, under the
  project's 50 ms line (75.8 before), with the frame byte-identical at 640x360
  and 960x540. The cost was division-bound: the beam algebra now divides once
  instead of three times, the five lasers and the DJ's fourteen capsules run
  four lanes at a time in SSE2, and the wall's static fields are built once per
  canvas. At 1920x1080 seven channel values differ by one level; nothing else
  moved.
- v225: the music pill fades after 2.6 s of quiet and is gone by 3.3 s, the
  video chrome's curve. Any pad input or a new track restarts its clock; L1
  still toggles it off and on.
- Gates: every green is a receipt in `files/gates/RECEIPTS.json`, keyed by the
  source hash it ran on. At v226's source, 8/8: `check-pkg` 27/27 from the
  build and from the root, `prove-guards` 22 looks / 0 differ, `check-visuals`
  22 registered / 20 rebuilt / 0 problems, `aaa-bar` 0 problems,
  `check-manifest` 30/30, `gate-extra drift` and `scale` PASS,
  `check-warnings` clean.
- Register: **20 of 22 looks `rebuilt`.** The other two are the approved
  references, ORBIT and LIQUID. No look is `legacy` any more.

## The last look, closed

RAVE DJ was 75.8 ms at 640x360 on the fastest-of-five instrument; it is 48.2.
Every change is exact on the two canvases that are gated:

| change | why it was safe |
|---|---|
| one-division beam algebra | the same number, multiplied through |
| SSE2, 4 beams and 4 capsules at a time | each lane keeps the scalar expression order |
| grain, halo, specular, brick tint, band table | functions of the pixel or of one frame |
| tighter crowd and DJ boxes | the capsules are exactly zero outside them |
| wall skipped under the booth | the cabinet assigns every channel there |
| beams early-out above the rig | `fall` is exactly zero there |

Proof: before/after frames dumped in fresh processes, **0 differing bytes at
640x360 and 960x540**, PULSE unchanged as a control. At 1920x1080 seven channel
values move by 1/255 from the reassociated beam expression; recorded, not
hidden, and invisible. The 1920 target still stands.

## What is left

One thing: the console. Nothing else on the graphics or measurement side is
open.

## Console work, untouched

Last console-verified player is **v138 (2026-11-25)**, home screen only.
Needs: launch, log, one look on the TV, pad, pacing. Nothing since v138 has
been on hardware. This cannot be done from the cloud workspace.

## Gates, the full set

```
python3 tools/check-pkg.py .        # package structure, 27 checks
tools/prove-guards.sh 960 540       # bit-exact pixels
python3 tools/check-visuals.py      # register vs bench, fresh bench required
python3 tools/aaa-bar.py            # 22-look cost against the host calibration
python3 tools/check-manifest.py     # documentation budget
python3 tools/gate-extra.py drift   # no look may creep past +8% of its last cost
python3 tools/gate-extra.py scale   # no look may cost superlinearly vs resolution
python3 tools/look-loop.py "NAME" --budget 50   # one look, one verdict, exit code
```

`python3 tools/session.py prove all` runs the eight gates above and records each
result against the current source hash, so a quoted green names the code it was
measured on.

## Standing rules

`docs/WORKING-PROCESS.md` section 8 (gate lies) and section 9 (how the agent
itself fails). Read both before trusting a number or a "done".
