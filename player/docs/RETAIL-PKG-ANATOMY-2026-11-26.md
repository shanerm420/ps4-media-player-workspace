# Retail package anatomy, and what it teaches a homebrew app

2026-11-26. Six research briefs on how PS4 packages are actually built and how the
best-looking titles shipped. Structure and public documentation only — no game data was
downloaded, extracted or stored, and nothing here is a Sony binary, key or licence.

## 1. A package is three layers, not one

The thing everyone calls "the PKG" is a wrapper around a wrapper:

```
PKG  ──►  outer PFS (signed, optionally encrypted)  ──►  one file: pfs_image.dat (PFSC)
                                                          └──► inner PFS ──► /app0
```

- **Header**, 0x5A0 bytes, big-endian: magic `7F 43 4E 54` ("CNT"), content id at 0x40,
  `pfs_image_count` at 0x404, `pfs_image_offset/size` at 0x410/0x418, `package_size` at
  0x430, split sizes at 0x480. An RSA-2048 signature over SHA-256 of the first 0x1000
  bytes sits at 0x1000.
- **Entry table** at 0x2A80, 32 bytes per row, with a names blob (entry 0x200). Structural
  entries are `DIGESTS`, `ENTRY_KEYS`, `IMAGE_KEY`, `GENERAL_DIGESTS`, `METAS`,
  `ENTRY_NAMES`; everything from 0x400 up is a content file (`license.dat`, `license.info`,
  `param.sfo`, `playgo-*`, `icon0.png`, `pic0/pic1`, `snd0.at9`, `trophy/*.trp`).
- **Body** at 0x2000, PFS image at 0x80000, 64 KiB blocks. The outer PFS contains exactly
  one file, `pfs_image.dat`, and inside that is the inner PFS — the actual application —
  mounted read-only at `/app0`, visible in a running title as
  `/mnt/sandbox/pfsmnt/<TITLE_ID>-app0`.
- Sizes are structural, not content-driven: a measured 24 GB AAA base has **25 entry rows
  and 14 files** in its inner image; a 3.4 GB day-one patch has 41 rows and 11 files. Size
  lives in a handful of giant archives inside the PFS, not in the file count.

## 2. What "fake" changes — and what it does not

A fake package is the same format with a different trust root. Four things are swapped:

1. the header signature, signed with a fake keyset instead of Sony's;
2. the `FINALIZED` flag in `pkg_type`, cleared;
3. `IMAGE_KEY`, which holds the image key RSA-encrypted with a fake "mount-image" key;
4. `license.dat`, generated as a debug RIF rather than a real entitlement.

Plus the passcode is conventionally 32 zeros, which makes the derived keys reproducible
from the content id. That is the whole point: the package is unchanged structurally, it
simply can't be verified by a stock console — and HEN's job is to patch those two checks.

Our build does exactly this through `create-gp4` → `PkgTool.Core`, with
`IV0000-BREM00001_00-ULTIMATEMEDIA000`, `CATEGORY gd`, `ATTRIBUTE 2`. That puts us on the
same footing as every other homebrew package: nothing to fix, nothing to gain.

## 3. Where our package already matches retail practice

| Practice | Retail | Ours | Note |
|---|---|---|---|
| Content id grammar | `SERVICEID-PUBID-TITLEID_00-LABEL`, 36 chars, chars 7-15 must equal `TITLE_ID` | same shape, `BREM00001` in the middle | mismatch is a hard install error (`CE-34629-4`) |
| `param.sfo` at `sce_sys/` root | required | yes | a nested `sce_sys/<TITLE_ID>/` is the classic packaging bug |
| `icon0.png` | 512×512, 24-bit, no alpha | yes | a 32-bit icon is a known rejection |
| `sce_sys/about/right.sprx` | ships in every bootable package | yes, from our own toolchain | not a Sony binary |
| One delivery chunk | retail uses many (+ 4 GB CDN splits) | one, auto-generated | correct for a locally installed app |
| PFS image count | 1 in practice | 1 | split images are a delivery concept |


## 3a. The same anatomy, measured on our own package

Everything above was read from documentation. This is the same structure read out of
`files/Ultimate-Media-Player-v144.pkg` byte by byte, which is the only kind of package we
are entitled to dissect:

```
magic      7F434E54  "CNT"
type/flags 00000001  FINALIZED clear  ->  a fake package, as expected
entries    entry=14  sc=6  field@0x0C=15   table@0x2A80  entry data=3584 B
body       @0x2000 size=516096   (0x7E000)
content id IV0000-BREM00001_00-ULTIMATEMEDIA000  (36 chars)
pfs        count=1 @0x80000 size=6,094,848  mount 0 / 6,619,136
pkg size   6,619,136 = file size exactly;  body_off + body_size == pfs_off  (0x80000)
hash table 101 chunks x 4 B = 404 B = 0.0061% of the package
```

Two of those numbers are earned rather than free. **0x2A80 is arithmetic**, not a magic
constant: metadata region start `0x2000` + `0x800` of entry keys (a seed digest plus **seven**
derived-key digests and seven 0x100 encrypted keys) + `0x100` image key + `0x180` of general
digests. That last term is type-dependent - 0x180 for digest type 0x100, 0x1C0 for 0x101,
0x1E0 otherwise - so a package carrying a wider digest set would put its table at 0x2AC0 or
0x2AE0. The table offset is a **header field at 0x18**, and that is what any parser must read. And **0x5A0 is the parsed CNT struct**, not the header - the header section is
`0x1000`, with a 32-byte digest at `0xFE0` and a 256-byte signature at `0x1000` that lies
outside it. Both should always be *read* (0x18 for the table, 0x410 for the image), never
assumed; a large title's PlayGo hashes push the image well past 0x80000.

Three things this settles that prose could not:

- **The builder's arithmetic is exact.** `0x2000 + 0x7E000 = 0x80000`, the image sits
  exactly there, and the header's `package_size` equals the file size to the byte. A
  package that installs has these three numbers in agreement; a package that fails to
  install is usually one of them out of step.
- **The hash-table figure is confirmed, not inferred.** 101 chunks and 404 bytes, from the
  same formula the documentation gives, on a real file.
- **A public table is wrong on one field.** psdevwiki calls the dword at 0x0C
  `pkg_file_count`; our package has **15** there and **14** entries, and LibOrbisPkg writes
  a constant `0xF` into that position. A count that is 15 when the count is 14 is a
  constant, not a count - so the field at 0x0C is a fixed 0xF and `entry_count` at 0x10 is
  the only count. Third-party teardown notes repeat the wiki's reading, which is how a
  wrong field name outlives the truth.

## 3b. What we will not dissect

A retail game package from a public "collection" is a commercial work distributed without a
licence. Downloading one to inspect its archives, shaders or data is handling a pirated
copy, and reverse-engineering its contents is a second problem on top. The structure we
actually need is the container format - documented above, and measurable on our own
packages, which is the better teacher anyway: their 24 GB file and our 6.6 MB file obey the
same header, and only ours can be shipped in a bug report.

## 4. Two things we are leaving on the table

- **`pic1.png` (1920×1080) is the startup image** and `pic0.png` the background; `snd0.at9`
  is home-screen music. We ship neither image. The builder promotes whichever of these
  exist in `sce_sys/` into plaintext header entries, so adding them is a file drop and no
  code change. That is a visible-quality change, so it is the owner's call, not mine.
- **`snd0.at9` needs an ATRAC9 encoder**, which is Sony tooling; there is no legitimate
  open encoder. We never ship home-screen music, and that is settled rather than pending.

## 4a. The three SFO fields an installer actually judges

Checked against both community wikis and the decompiled validator, because our builds live or
die on them:

- **`CONTENT_ID`** — 36 characters, and characters 7-15 must equal `TITLE_ID` (0-indexed; in
  1-indexed terms, 8-16). Ours satisfies this by construction. Note that `CE-34629-4` is *not*
  this error: it means the pkg header's content id disagrees with the SFO's.
- **`ATTRIBUTE 2`** — bit `0x2` is "Enter Button for the common dialog is Cross" (TRC R4207);
  a documented, per-title flag. One wiki lists a per-category mask `0x19001590` for `gd` that
  would exclude it, but that mask is single-source, self-contradictory (it also excludes the
  documented HDR and NEO bits) and describes a submission checker rather than the installer.
  We keep `2`; the mask is not something to design around.
- **`APP_VER`** — the documented format is `XX.YY`, `param_len` 0x6, minimum `01.00`. **We ship
  `1.44`, which is off-spec.** It has installed correctly 144 times, so it is not broken on this
  console, but an unpadded value has no defined numeric reading, and patch and `TARGET_APP_VER`
  logic compares numerically. Changing it is a one-way experiment: if the installer read
  `01.44` as older, updates would be refused. So it stays, recorded as an off-spec risk with a
  console test as the only way to retire it - not a silent fix.
- **`SYSTEM_VER`** — ours is `0`, which is the right answer: a high value makes install refuse
  with "You must update the system software", and only HEN's partial version-check bypass
  saves it. Zero removes the dependency.

## 4b. Four blanks closed by inference, and the one that stays open

**1. `0x0C` counts nothing — settled without a console.** Twelve research briefs in two
rounds, then a sweep of **all 86 packages we have ever built**: every one has `0x0C = 0x0F`,
across entry counts of **13 and 14**, and a retail THIEF dump has `0x0F` with **21** entries.
A field that does not move when the count moves is not a count, so psdevwiki's
`pkg_file_count` name is dead. What it *is* stays ranked, not settled: the most economical
reading is that it is PS3's `pkg_metadata_count` slot (a real count there, 8 and 13 in
documented dumps) carried into the PS4 header after PS4 moved its metadata into the entry
table, and frozen at 15. The competing reading is that it duplicates the DRM type — and in
our package `0x0C` and `0x70` are both `0x0F`, which is exactly what that predicts. **The
test that separates them is a package whose DRM type is not `0x0F`; our toolchain cannot
build one, so that stays open, honestly labelled.**

**2. The 768 MiB memory figure was never our class.** Our app asks for 4,608 MB and a homebrew `gd` app has been measured at **4,608 MiB direct** —
the same number, from one author's probe on a **base** PS4; a Pro reports ~4.4 GiB unsigned for
NEO and 5,056 MiB in NEO mode, so the figure is a floor and a base-console one. 768 MiB is the
**documented default for the mini-app family** (`CATEGORY gde`, `DMEM_FLAG` 0), which is why
the Piglet port that needed it reported 768 MiB and ~255 MiB flexible. Two consequences: the
earlier "768 MiB direct vs our 4,608 MB" line was comparing two identity classes, not two
configurations; and a `gde` route is not capped at 768 forever — `DMEM_FLAG` 0-4 is documented at 768/1024/1280/1536/1792 MiB — but no source shows `gde`
being permitted to set it, so that ceiling is documented for the key, not proven for the
category. Since Piglet itself wants 512 MiB of video-shared plus 128 MiB
system-shared, a `gde` GPU route is feasible but lives at a **1.75 GiB ceiling** against our
4.5 GiB, which is a real price for the renderer decision and belongs beside the decision.

**3. The frame is one vblank plus work, and the copy is not the villain.** 21.9 ms is 1.31
vsyncs; 8,294,400 bytes in 2.3 ms is 3.61 GB/s, which matches the port's own logged
3,572 MB/s to 1% - though that check is close to circular, since both figures come from the
same timer. It is 7.910 MiB, not "8 MB". So 2.3 ms is the copy's self-time and the vblank wait
is the rest. The
second figure in the same file — 3.4 ms — is *contested*: one reading charges it to L2
eviction (a 4 MiB refill at 3.57 GB/s is 1.17 ms, and 3.4 − 2.3 = 1.1), but that story
double-counts write traffic and treats an overlapped write-back as serial. The mundane
explanation — a frame-level charge that includes submit and completion latency, or a
worst-case rather than a mean - fits the same residual with no invented mechanism. The file
disagrees with itself by 32% (3.61 vs 2.44 GB/s) on an identical byte count, so the honest
carry is **2.3-3.4 ms**, not a single number. A figure of 1-1.5 GB/s for a single Jaguar core was written here first and is **wrong**: it
was a guess, and measurement contradicts it. Single-core STREAM on a 1.5 GHz Kabini part
lands at ~3.25 GB/s of copied bytes (~3.5 GB/s at 1.6 GHz), a PS4 Pro measures 4.47 GB/s on
Geekbench's memcpy, and the *eight-thread* ceiling on that same console is only ~6.4 GB/s.
**Round six (2026-11-26): that per-thread figure is inferred from a desktop part of the same
family, not measured on a PS4.** No public on-console single-thread memcpy benchmark exists,
and Digital Foundry's ~20 GB/s CPU-access estimate is not one. Treat 3.25-3.5 GB/s as an
assumption: 8.3 MB at 3.5 GB/s is 2.4 ms, so the 3.4 ms end of the carry needs the 2.44 GB/s
figure, and the range is a range of assumptions rather than two measurements. So
3.6 GB/s is ordinary **single-threaded** behaviour, not evidence of clever threading - which
means the 2.3 ms figure cannot be dismissed as unreachable for our own single-threaded row
copy either, and equally cannot be used to prove that copy is the bottleneck. A GPU-side copy
of the same surface is ~0.1 ms by bandwidth arithmetic.

**4. A 62-82 ms frame is a measurement problem before it is an optimisation problem.**
The 60 Hz tier's arithmetic says the pixel-bound share decides everything: if 55 ms of our
frame is pixels, 720p takes 62 to 30; if 5 ms is, it takes 62 to 59. One boot settles it —
change **viewport and scissor** together at 1080p, 720p, 360p and 8x8 into the *same* target,
fit the line, and read the intercept. A large intercept means resolution and content cuts
both fail and the present path is the fault; a large slope means 720p is roughly free. **No
one has run that sweep on this project**, so every 60 fps plan so far has been an opinion.

## 5. The scale trap we should know about before adding assets

`playgo-chunk.sha` holds a 4-byte truncated SHA-256 **per 64 KiB of the whole package**, so
it costs 0.0061% of package size. The builder reserves space for it with a 16-byte cushion
computed before the body is re-aligned, so when the table pushes the body across a 512 KiB
boundary the build throws `Playgo Chunk hash file was not allocated enough space`. Open in
the tool's tracker since 2020 (#56, #64, #88).

Our numbers: a 6.6 MB package is about **101 hash chunks and a 404-byte table**, so the
risk is negligible. At 1 GB of assets it becomes 16,384 chunks and 64 KiB; in my reading
of the estimator, once a package passes 8 GiB the boundary is crossed *every time*. We are
three orders of magnitude away from that, and this is the reason not to hand-edit the GP4
or carry stale `playgo-*` files into the tree — that, not size, is what breaks builds.

## 6. How the best-looking titles shipped, and what it says about the ceiling

| Title | Base PS4 | Pro |
|---|---|---|
| The Last of Us Part II | 1080p30, no dynamic scaling | native 1440p30 |
| Red Dead Redemption 2 | 1080p30 | 1920×2160 native, reconstructed to 2160p |
| Horizon Forbidden West | dynamic 1080p30 | dynamic 1800p checkerboard |
| God of War | 1080p30 | checkerboard 2160p30, or 1080p **unlocked** (not 60) |
| Death Stranding | 1080p30 | checkerboard 2160p30 |
| Uncharted 4 | 1080p30 campaign; **1600×900** in 60 fps multiplayer | 1440p30, plain upscale |
| Cyberpunk 2077 | ~720p, 15-30 fps | ~1080p, dips to 18 |

**There is no 1080p30 ceiling — there are two tiers, and resolution is what gets traded.**
A second round on this question overturned the first answer, and the first answer was wrong
the moment it was written. The 60 Hz tier is real and much larger than one datapoint:
WipEout Omega ships a **locked native 1080p60**; MGSV is native 1080p at a near-flawless 60;
Doom (2016) holds up to 1080p at ~60 under dynamic resolution; Wolfenstein: The New Order locks 60 inside a dynamic framebuffer measured at roughly
1,728-1,760 × 1080 (its sequel runs a fixed native 1080p on base PS4 but *targets* 60,
dipping to the mid-50s in complex scenes - the pair is worth remembering because the naive
reading of "Wolfenstein" gets one of them wrong); Devil May Cry 5 is native 1080p at a 60 target; GT Sport renders natively at 1080p targeting 60; its lowest *published* dip is 56 fps, and
that test was run on the launch-week demo build, so no public frame-time measurement of the
retail build exists on base hardware. The widely-quoted mid-40s figure is the May 2017
closed beta. Base-PS4 replays are capped at 30 fps by design.

What separates the two tiers is **not the pipeline name** — Doom's engine is hybrid
forward/clustered-deferred, which kills the tidy "deferred is 30 fps" story — but what the
frame is spent on: fixed or baked light transport instead of dynamic time-of-day, constrained
volumetrics, enclosed or static scenery, sparse alpha and dynamic objects, and above all a **small per-pixel budget**. The discriminator is GPU cost, not CPU: a Pro has
the same CPU and 2.3x the GPU and turns base-console GT Sport dips into a lock, which could not
happen if simulation were what separated the tiers. CPU cost is the separate reason a frame
*cannot* be rescued by lowering resolution - it is not what these six titles traded. Every 60 Hz title above was built around a 16.6 ms budget from the start and scaled
everything else to fit it; the 30 Hz titles spent that budget on lighting and density instead.
Resolution was the cheapest thing to give up; shading budget was the axis that mattered.

What bought the image quality, in order of leverage: **temporal accumulation** (TAA,
checkerboard, tangram — all of it a software resolve, no fixed-function hardware needed),
**baked or precomputed global illumination** (no real-time GI shipped in any of them),
**screen-space effects at reduced resolution**, and **compute-driven placement and culling**
on the idle CUs. Resolution was the cheapest thing to give up; shading budget was the axis
that mattered.

For us specifically: 1080p60 is reachable either by internal-rendering around 720-900p and
temporally upscaling, or by keeping shading far below the AAA baseline. Our current step-3
frames at 62-82 ms are 4-5 vsyncs, so this is not a hypothetical.

## 7. Asset and streaming practice worth copying at our scale

- **No seeks.** A stock PS4 HDD has a 21.1 ms access time against an SSD's 0.06 ms (HD Tune, drives benchmarked on a PC, not in the console),
  so engine advice is literally "no seeks ever" — few large contiguous reads, and duplicate
  data rather than seek over it.
- **Read granularity** 64 KiB to 512 KiB; the system file layer's default maximum chunk is
  512 KiB.
- **Decompression is CPU work on this console.** Measured on a Jaguar core: miniz 85.65 MB/s, zlib-ng 109.30, brotli-9 95.36,
  zstd 133.50, Kraken 342, Kraken 342, Selkie 1229. A 74.75 MB/s figure once recorded here is the **Switch's** deflate, not the PS4's —
  a table row is not a platform. The stock drive benchmarks at 116.5 MB/s sequential (and far
  less in practice), so single-threaded zlib-class decode sits about *at* disk speed — which is why PS4-era titles compressed in small blocks and
  why a hardware decompression block never mattered here (Kraken in silicon is PS5).
- **Patches are whole separate containers that overlay the base**, not file diffs; DLC is a
  third mount with its own mount point. Our app has neither, and needs neither.

## 8. What we will not do

Ship Sony tools or SDK libraries. Redistribute game assets or retail licences. Reuse a real
`CUSA` title id (it would squat another title's sandbox and save data). Use a retail
passcode or entitlement. Copy `playgo-*` files out of a retail package into ours.

## 9. What this adds to the checklist

- **C18** `pic1.png` startup image and `pic0.png` background — a visual choice for the
  owner, one file each, no code.
- **C19** Measure install and first-launch time from the pkg on the console, so a future
  version can be compared rather than described.
- **C20** If we ever ship asset packs above ~100 MB, build one deliberately oversized test
  package to find the PlayGo digest boundary ourselves instead of trusting the estimate.
