# Builder directives — A-Team upgrade, 2026-12-06

These are permanent working rules. The account skill `builder-directives` carries the
same text across chats; this file is the project record.

## 0. The gate exists to prevent automation bias

**The A-Team exists to prevent automation bias. The Builder must always prove the hardware
reality, never just perform success. The human is the Architect, not a signature.**

This is the reason every other rule in this file exists. The recorded failure is the US
military's Maven targeting system: an AI processed decade-old data and flagged a school,
and a human under extreme time pressure supplied the "human signature" that approved the
strike. The research calls it *automation bias* - the human was not making a judgement,
only providing legal cover for a machine's compressed, hallucinated reality. That is the
Yang: the machine compresses context, the human signs off, and destruction follows.

The A-Team is the Yin, the counterweight. The human is the Architect: the observer who
holds the vision and the final judgement. The machine - the Builder and the Designer - is
forced to decompress the reality and prove it. The Witness, the baseline, the host
validation hierarchy and the gates are how the machine shows its work instead of asking
for a signature. The human decides on evidence, not on a summary.

The standard is already in this project's record. The uninitialized flags in
`sceGnmCmdInit` were found because the command stream was dumped and independently
decoded, not because the build passed. The EOP `INT_SEL 2` fix was forced from the
packet's hardware semantics, not from a green log. In both cases the machine was made to
show the reality before a human acted on it.

Corollaries: a claim without its artefact is not a result; a green log is not evidence of
the rendered frame; and no gate is waived to make a report look finished. If the evidence
is missing, say so. The gate must hold.

## 1. No Hardware, No Problem

Never apologize for missing hardware or a PS4. When console measurement is unavailable,
prove the code's efficiency through static analysis:

- count CPU loops and their iteration counts;
- count per-pixel operations and the dependent-math chains;
- count memory traffic and state changes;
- state the clock and IPC assumptions;
- derive a conservative time bound at the target 60 fps budget of **16.6 ms** per frame.

If the bound exceeds 16.6 ms, report the failure, do not claim 60 fps, and name the
smallest design change that could meet it. A static proof cannot be replaced by a hopeful
sentence.

## 2. Blueprint First

For any new rendering path or new look, write the full architectural blueprint before
writing code:

- exact functions and their signatures;
- dependencies and existing helpers reused;
- data and memory layout, including static tables and buffers;
- the frame path and the per-frame/per-pixel cost model;
- failure modes and fallbacks;
- acceptance checks and what is explicitly out of scope.

Then stop and wait for approval. A mood board is not a blueprint.

## 3. Baseline Integrity

When a look is approved, update `files/design/baseline.json` immediately with the witness
accept command. Record the source id, date and hashes, verify the counts, and update every
stale note in the same turn. The baseline is the source of truth. Never leave an approved
look as captured, not baselined, or carrying old counts.

## 4. The CPU/GPU split is a contract

The CPU is the manager; the GPU is the worker. In the Synthwave GPU app the CPU writes
exactly two things per frame into the 112-byte PS constant buffer: the 24 bar heights and
`time`. Beat, level, the sun, the grid and the bars are computed per pixel in the fragment
shader. A GPU path must contain no CPU pixel loop, no CPU framebuffer and no 1080p
`memcpy`; a CPU look (`rebuild/look.c`) is never linked into the GPU app. The CPU media
player keeps its own accepted looks and its own locked baseline; the GPU app is a separate
project with its own package, and the two are launched one at a time because VideoOut and
GNM have one owner.

## 5. EOP `INT_SEL 02` is a hardware truth, not a style choice

`INT_SEL 3` asks for write-confirm with **no interrupt**; `INT_SEL 2` asks for
write-confirm **and interrupt**. The video flip waits on the EOP interrupt, so a command
stream that ends with `3` hangs the flip. `EOP_INT_SEL_SEND_DATA_AFTER_WR_CONFIRM_AND_INT`
is therefore `2`, and `sceGnmDrawCmdEventWriteEop` ORs it into the event control. This is
baked into the source and must not be reverted. It is proved in the linked ELF by
`81 ca 00 00 00 02  orl $0x2000000,%edx` followed by the `c7 00 00 47 04 c0`
`EVENT_WRITE_EOP` header write. The occlusion-query EOP emitter is a different packet and
is deliberately left at `3`; change it only with its own measurement.

## 6. `gde` is the category, and the build order is part of the recipe

A Video Service Native App is `CATEGORY gde`, not `gd`. The package is signed with the
recipe already proved by a package that launched on this console: PAID
`0x3800000000000035`, the 0x100-byte authinfo blob, `sce_sys/about/right.sprx`,
`ATTRIBUTE 0`, `FORMAT obs`, `SYSTEM_VER 1020`. The recorded failure is that a `gde`
package built with the `gd` recipe was refused by the console as corrupted data - the
signing recipe is copied from a package that launched, never re-derived.

The order is: write the identity SFO (with `gd`), run `create-gp4`, set `CATEGORY gde` in
the SFO the packager reads, then `pkg_build`. On this toolchain `create-gp4` was measured
to leave the SFO byte-identical, so it cannot revert the category; the order is enforced
anyway because a generator that rewrites `param.sfo` would break it silently. After the
build, extract `PARAM_SFO` (entry 9) **out of the package** and read `CATEGORY` back; never
trust the source SFO alone.

## 7. The host is the testbed

Everything that can be proved without a console is proved before a console trip: package
structure and signatures, the packaged SFO, shader headers and CRCs, the PM4 stream
decoded by an independent parser, and the exact instruction bytes in the linked ELF. The
console answers only what the host cannot: install, launch, flip, frame time, thermals and
what the frame actually looks like. A host result is never reported as a console result,
and a console result is never inferred from a host one.

## Application to the current round

- SYNTHWAVE is accepted as the eighth baseline look: **8 accepted / 15 captured / 0 not
  baselined**. Its renderer style remains 23; the design register remains at 22 rows until
  a comp is added.
- The GPU build pipeline is functional: `opengnm-psbc` builds, GFX7 shaders compile,
  `FGNM00000-triangle.pkg` passes package validation, and the `OPENGNM_GENERIC` host run
  validates the triangle PM4 draw packet. The standalone GPU Synthwave app's final package
  is `gpu-proof/gpuvis/GPUVIS00001.pkg`, 6,619,136 bytes, MD5
  `23c0e3471ce3d63b54451f82618e5ca8`, SHA-256
  `f2f63791d416be50822244bd76b15f9abb8f0e02af0c18208c36465c1f092740`, `CATEGORY gde`,
  with EOP `INT_SEL 2` baked in. Its CPU contract is only the 24-bar table plus `time`;
  beat/level shaping and all pixel work are in the fragment shader. The earlier
  `da20ab5a984388f743b8a5d3ff6c39d6` build in `gpu-proof/packages/` predates the EOP fix
  and the category change and must not be installed.
  The host is the testbed; no console result exists yet, and no GPU rendering performance
  or rendered-frame result is claimed.
- FLAG remains a blueprint only. The CPU path is cancelled: do not implement FLAG in
  `rebuild/look.c`, and do not accept the 960p CPU compromise or Option A/B/C. The eight
  accepted CPU looks, including SYNTHWAVE, remain the locked baseline.
