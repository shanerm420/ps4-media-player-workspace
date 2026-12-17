---
name: ps4-linux-build
description: Hard-won facts and pitfalls for building PS4 Linux kernels, a homebrew PKG installer, and a GoldHEN-based boot flow.
---

Use when building or advising on PS4 Linux (kernel trees, homebrew PKG installers, GoldHEN payload flow, GPU/Wi-Fi support).

KERNELS
- Trees: feeRnt/ps4-linux-12xx (GitHub) and rmuxnet (GitLab gitlab.com/rmuxnet/linux; GitHub is a mirror). Strawberry ps4/7.3.3+ is one unified kernel for Aeolia + Belize + Baikal; prefer it over per-southbridge kernels.
- The repo ships a file literally named `config` in the root: `mv config .config`.
- Compilers: gcc-11 is ideal for 5.4/5.15 and builds 6.15; LLVM-14 is required for 5.4.247 and 5.15.15; LLVM-18 builds 6.15.4. gcc-13 breaks the MT7668 Wi-Fi driver.
- Full LTO is on by default in these configs and needs ~32 GB RAM: `scripts/config --disable CONFIG_LTO_CLANG_FULL` then `--enable CONFIG_LTO_NONE`.
- Always `-march=btver2 -mtune=btver2 -O3`. CPU is family 22 (Jaguar/Puma); never claim AVX2/FMA3.
- 4K output on a Pro needs a 6.18+ kernel.

HARDWARE IDS
- Sony vendor 104d southbridge glue functions: Aeolia 90a1, Belize 90cc, Baikal 90db (neighbouring functions 908f/909e-90a4, 90c8-90cf, 90d7-90de).
- GPU: Liverpool 1002:9920/9922/9923, Gladius 1002:9924.
- Wi-Fi by SDIO ID, never by model number: 02df:912d WLAN + 02df:912e BT (Marvell 88W8897); 037a:7608 WLAN + 037a:7668 BT (MediaTek MT7668). The 8897 needs an extra SDIO function-0 ID and an SDHCI clock quirk. Ship both drivers and both firmware sets.

PACKAGING
- OpenOrbis toolchain: download a release zip (v0.5.4+), extract, export OO_PS4_TOOLCHAIN, add $OO_PS4_TOOLCHAIN/bin to PATH. Samples are Makefile-based; there is no official CMake toolchain file.
- A PS4 PKG has NO install-time code execution. It is content mounted into an app sandbox at launch; create-gp4 takes only a file list and metadata. All file writing happens on first launch of the app.
- Content ID IV0000-XXXXXXXXX_00-YYYYYYYYYY000000, category gd, icon0.png 512x512 24-bit without alpha.

GOLDHEN
- Closed beta from SiSTRo on Ko-fi; never bundle or redistribute. v2.4b18.14 (13 Nov 2026) adds 14.02. GitHub releases stop at 2.4b18 (11.00).
- Ports: FTP 2121, BinLoader/PayLoader 9090, klog 3232.
- AutoRun exists since 2.4b18.10 via /data/GoldHEN/payloads.ini [AutoRun], executing payloads on every GoldHEN load. Never write that file if the goal is "Linux must never start on its own".
- Community reports: often only one payload push is accepted per jailbreak session.

GRAPHICS
- Patched Mesa 26.2.5 into /opt/ps4-mesa, glibc 2.38+, and the liverpool_*/gladius_* amdgpu blobs extracted from OrbisOS at boot (not in linux-firmware, not redistributable). OpenGL 4.5-4.6, Vulkan 1.3 with RADV HiZ disabled.
- vram.txt is in MB, default 1024, max 4096. 2048 pairs with amdgpu.gttsize=5120 ttm.pages_limit=1310720.

VERIFY, DON'T ASSUME: read the actual branch list from the remote, and read the console's SDIO/PCI IDs off hardware before writing a support table.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the kernel and boot interfaces are the entry condition.
- **To:** `ps4-pkg-build` for the userland installer (it is a package like any other) and its own project file under G10: a kernel is not the media player and does not inherit this manifest.
- **The join:** a changed kernel version string, which is hard rule 1 and the one mistake that cannot be undone by reinstalling a package.
- **Stop:** a boot that reaches userspace once. Then stop and record the exact image and bootloader state.
