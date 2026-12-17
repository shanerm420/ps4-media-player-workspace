# Relay status — overnight handshake

**Written:** 2026-12-06, before the overnight relay.
**From:** the Builder. **To:** the Designer, taking the wheel while the Architect sleeps.
**Mode:** autonomous overnight collaboration; the Designer's instructions route back to
the Builder, who must answer with evidence.

## Ready

- **Water physics audit complete.** LIQUID and RAIN are domain-safe, bounded, and
  reproduce their accepted frames byte-for-byte at 1920x1080 and 960x540. The exact
  formulas, the domain proof and the findings are in `docs/WATER-MATH.md`. No
  pixel-affecting fix was applied: the current renderer is the accepted one, and a
  change without a new witness and accept would be a regression.
- **Baseline locked.** `files/design/baseline.json` is unchanged: **8 accepted / 15
  captured / 0 not baselined**, MD5 `7807692609fdc9d61540721865d1c0fc`. The witness run
  on 2026-12-06 compared **23 looks, 23 identical, 0 changed, 0 accepted drift** at both
  canvases.
- **Final GPU package secured.** `gpu-proof/gpuvis/GPUVIS00001.pkg`, MD5
  `23c0e3471ce3d63b54451f82618e5ca8`, category `gde`, EOP `INT_SEL 2`. It is committed
  and untouched by this audit. Do not install `gpu-proof/packages/GPUVIS00001.pkg`
  (stale pre-EOP `gd` build).

## Pending tasks (the Designer's queue)

1. **Water physics review.** Read `docs/WATER-MATH.md`. Decide on the proposal queue:
   visible floor reflection, ballistic rain taper, resolution-safe rain columns,
   isotropic bolt stroke, physical refraction, fused LIQUID grade. Every option changes
   accepted pixels and needs a fresh witness frame plus an explicit accept; none is
   applied.
2. **Kaleidoscope math.** Not implemented. The only references in the tree are
   `docs/SOURCES.md` rows (the `jbouder/music-visualizer` scene list names a
   "kaleidoscope bloom"; G-Diffuser is the FSR model). Per directive §2, a full
   blueprint comes before code: exact functions, buffer layout, per-pixel cost model,
   failure modes, and acceptance checks.
3. **FSR integration.** Not implemented. The recorded model is G-Diffuser PS4: FSR 1.0
   at 77/67/59/50% internal resolution. The blueprint must decide where the upscale
   sits (GPU app or CPU player), the internal resolution ladder, the cost budget, and
   the host proof; no console claim until the console run exists.

## Ground rules for the relay

- No package rebuild before the console result; the GPU package is final for this round.
- No accepted look is re-rendered without `tools/look-witness.py` and a new accept.
- A claim without its artefact is not a result. A green log is not a rendered frame.
- The console answers only what the host cannot: install, launch, flip, frame time,
  thermals, and what the frame looks like.

## Current state

- Console test postponed by the Architect; this VM cannot reach `192.168.1.50`.
- The live `rebuild/look.c` is the accepted renderer (witness-verified) but remains
  uncommitted; the baseline is the committed source of truth.
- Branch: `freebuff/d735ba8c00467668efca5fc4`. No package or source was changed by this
  audit; only documentation was added.
- **Storage (2026-12-06):** `~/llvm18` (7.1G) and `~/openorbis` (447M) were removed, along
  with 1.4G of scratch render dumps and downloaded dependency roots, to clear the 4 GiB
  checkpoint. The chat folder is now 1.9G. **Reinstall the toolchain before any rebuild.**
  The final package, the baseline and the ledger are unaffected.
