# Morning briefing — GPU Synthwave app

**Written:** 2026-12-06, end of the build round.
**For:** the Architect, on return.
**State:** package built and host-validated. Console test postponed to tomorrow.

## 1. Where the work stands

The standalone GPU Synthwave app is finished as a package and is waiting for one console
run. The EOP select is baked at `02`, the category is `gde`, and the packaged
`param.sfo` has been read back out of the package to prove it. No console install, launch,
flip or frame has happened; every number below is a host result.

## 2. The artifact to install

| item | value |
|---|---|
| package | `gpu-proof/gpuvis/GPUVIS00001.pkg` |
| size | 6,619,136 bytes |
| MD5 | `23c0e3471ce3d63b54451f82618e5ca8` |
| SHA-256 | `f2f63791d416be50822244bd76b15f9abb8f0e02af0c18208c36465c1f092740` |
| category | `gde` (Video Service Native App), read from `PARAM_SFO` entry 9 inside the package |
| other sfo fields | `FORMAT obs`, `SYSTEM_VER 1020`, `ATTRIBUTE 0`, `APP_TYPE 1`, `CONTENT_ID IV0000-GVIS00001_00-GPUVISUALIZER000`, `TITLE_ID GVIS00001` |
| EOP select | `INT_SEL 2` (write-confirm + interrupt), baked in `sceGnmDrawCmdEventWriteEop` |

**Do not install `gpu-proof/packages/GPUVIS00001.pkg`.** That is the earlier
`da20ab5a984388f743b8a5d3ff6c39d6` build: pre-EOP-fix, category `gd`. The only valid
artifact is the `gpu-proof/gpuvis/` copy above. `gpu-proof/gpuvis/IV0000-GVIS00001_00-GPUVISUALIZER000.pkg`
is a byte-identical copy (same MD5), not a second build.

## 3. What is proven, and what is not

Proven on the host:

- the EOP emitter carries `02`, proved in the linked ELF: `2bcb0: 81 ca 00 00 00 02 orl
  $0x2000000,%edx`, followed by the `c7 00 00 47 04 c0` `EVENT_WRITE_EOP` header write;
- the category is `gde` in the SFO **inside the package**, 13 keys, no duplicates;
- the build order holds: identity sfo (`gd`) -> `create-gp4` -> `CATEGORY gde` ->
  `pkg_build`; `create-gp4` was measured to leave the SFO byte-identical, so it cannot
  revert the category on this toolchain;
- the package hash above, re-checked after the build;
- the shader binaries and the PM4 validation files are present in the tree (see §8). The
  decoded PM4 stream belongs to the earlier `da20...` build; the final build's command
  stream was not re-decoded, and its one new packet-level artefact is the EOP instruction
  in the linked ELF.

Not proven, and not to be claimed until the console run:

- that the package installs and launches from its own tile;
- that the screen is the Synthwave frame rather than black or a red fatal screen;
- that the flip succeeds, or any frame time, `gpu_us`, `present_us` or fps;
- that the frame visually matches the accepted CPU SYNTHWAVE look.

The `02` is a statement about the packet. The flip becoming an observation requires the
metal.

## 4. The pending console handoff

This workspace is a cloud VM and cannot reach the console (`192.168.1.50:2121` answers
connection refused from here). Run these from a machine on the console's network.

```sh
# 1. transfer (GoldHEN FTP, port 2121, anonymous), from the repository root
curl -T gpu-proof/gpuvis/GPUVIS00001.pkg \
  ftp://192.168.1.50:2121/data/pkg/GPUVIS00001.pkg
```

Also check that the uploaded file is 6,619,136 bytes before installing.

2. On the PS4: **Package Installer -> Hdd -> `/data/pkg` -> `GPUVIS00001.pkg` -> Install**,
   then launch the **GPU Visualizer** tile.
3. Pull both log paths back:

```sh
curl -o gpuvis.log "ftp://192.168.1.50:2121/data/Alpha%20PS4%20test%20kit/gpuvis.log"
curl -o gpuvis-root.log "ftp://192.168.1.50:2121/data/gpuvis.log"
```

If that returns 550, list the folder first and send the listing:
`curl "ftp://192.168.1.50:2121/data/Alpha%20PS4%20test%20kit/"`.

What a good run looks like: `gpuvis: start`, `first frame` (with resolution, shader and
target sizes), then about 60 seconds of per-second `frame ... gpu_us ... present_us ...`,
ending `gpuvis: done frames=...`. A failure names itself as
`gpuvis: FAILED stage=... rc=0x...`; that line plus the log is the report.

## 5. Next steps on return

1. **One console run, one question:** does this app own GNM and VideoOut and draw one
   correct Synthwave frame? Do not add audio, media or a second change to this trip.
2. If it draws and the flip succeeds: run the 5-minute drift check from the app brief §9
   item 8, with the first and last minute reported separately.
3. Only then decide the integration into the Hybrid media player. That is a new stage,
   not part of this proof.
4. If it fails: send the last `FAILED stage` line and the log. Change one stage and rerun
   once; do not change five things. Expected failure points, in order: VideoOut open,
   render-target registration/tiling, shader parse/load, PS descriptor binding, EOP
   timeout, flip equeue.
5. Do not rebuild the package before the console result. The `02` is already inside it.

## 6. The CPU baseline is locked

`files/design/baseline.json` records **8 accepted / 15 captured / 0 not baselined**:

| accepted look | source id |
|---|---|
| SPECTRUM | `30eb5406b0dc` |
| MIRROR | `56ac1de0c635` |
| SCOPE | `5de82015b9c5` |
| LIQUID | `bf687000f0a9` |
| NEON | `5f050585f892` |
| WORM | `f1c46ffb879c` |
| RAIN | `713d5ebb387d` |
| SYNTHWAVE | `d440ec2676cb` |

Evidence that this round did not touch it: `files/design/baseline.json` MD5
`7807692609fdc9d61540721865d1c0fc`, mtime 05:51; `rebuild/look.c` MD5
`b245c328d8d4ef70144af3e65ae21a16`, mtime 05:42; the GPU package was built at 08:16. No
file under `rebuild/` or `src/` was written in this round, and no player package was built.

**One honest caveat.** The working tree's `rebuild/look.c` already carried later,
unaccepted SPECTRUM/LIQUID experiments from earlier on 2026-12-06 (recorded in the ledger,
not packaged). The accepted witnesses above are unchanged in `baseline.json`, but the CPU
source in the worktree is not the version those witnesses were rendered from. Do not
package the player from this worktree until those experiments are accepted or reverted; the
baseline file is the lock, and it is untouched.

## 7. Do not do these

- Do not install the `gpu-proof/packages/` copy (wrong hash, wrong category, no EOP fix).
- Do not rebuild or repackage before the console result.
- Do not link `rebuild/look.c` into the GPU app, or add a CPU pixel path to it.
- Do not revert the `02` select, and do not change the occlusion-query emitter with it.
- Do not claim a console result that was not measured.

## 8. Where the memory lives

| what | where |
|---|---|
| today's row: EOP bake, `gde`, hashes, build order | `docs/LEDGER.md`, top row, 2026-12-06 |
| the app's final build section | `docs/GPU-VISUALIZER-APP-BRIEF.md` §13 |
| permanent rules: CPU/GPU split, EOP, `gde`, host-as-testbed | `docs/BUILDER-DIRECTIVES.md` §4-§7 |
| the CPU lock | `files/design/baseline.json` |
| packaged shaders | `gpu-proof/gpuvis/assets/shaders/`, `assets/misc/` |
| PM4 evidence | `gpu-proof/opengnm-probe/host-validation/` |
| the EOP source change | `gpu-proof/opengnm-probe/opengnm/include/pm4/sid.h`, `src/drawcommandbuffer.c` |

Everything named above is committed in the repository, including the package. The
`gpu-proof/gpuvis/` build leftovers (`eboot.bin`, `gpuvis`, `pkg.gp4`, `.spv`) and the
Sony runtime modules are deliberately untracked; they are regenerable or not ours to
commit.

## 9. One-line status

`GPUVIS00001.pkg` — `gde`, EOP `02`, MD5 `23c0e3471ce3d63b54451f82618e5ca8` — built and
packaged; console install and flip test pending; CPU baseline 8/8 locked.
