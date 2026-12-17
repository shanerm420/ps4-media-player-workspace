# Fact check, 2026-11-29: the claims the internet could settle

Method: one claim per row, checked against a primary source (the URL itself, or
the vendor's own release page), then against what this tree does. Written because
the cold-start and self-audit passes turned up several claims that had never been
checked by anything except the code that made them.

| # | claim in this tree | verdict | the line that decides it |
|---|---|---|---|
| 1 | `third_party/minimp3.h` is pinned to an immutable commit | **confirmed** | `48e3a085f0e1a99446b34614e1e7f17f09dc2e82` returns 200 and its body hashes to `eb4b44812cfe77a358aa1820462cc877473a8d97206009ebecd18b60a123875a`, byte-identical to the file in the tree |
| 2 | the Inter font is pinned to an immutable commit | **confirmed** | `5026800714d07231937d92eb4cceabf06e05d74e` returns 200; the file is fetched at build time only when missing |
| 3 | `actions/checkout@v4` is current | **corrected** | v7.0.1 is the current release (2026-07-20); v4 now resolves to 4.4.0. Workflow moved to v7 |
| 4 | `actions/setup-python@v5` is current | **corrected** | v7.1.0 is current (2026-10-22); v5 resolves to 5.6.0. Workflow moved to v7, Python pinned to 3.12 |
| 5 | a stranger can rebuild the compiler cache | **corrected** | the script existed only at `~/bootstrap-toolchain.sh`. Copied to `tools/bootstrap-toolchain.sh` |
| 6 | every URL this project downloads is pinned | **new, open** | `tools/bootstrap-toolchain.sh` fetches `.../micromamba/linux-$ARCH/latest`. Left unpinned deliberately: pinning needs a chosen version and a clean-prefix run, which has not been done |
| 7 | `make check` is what CI should run | **corrected** | it reaches the console archive, which is not in the repository. CI runs `check-self`; the archive tier is local |
| 8 | running `tools/buildstamp.py` by hand gives the build's own hash | **corrected** | the console build sets `STAMP_ROOTS=.,../src,../third_party`; the default roots hash a different set and print different digits. The tool now says so |

Still unsettled, and not researchable from here: how the console behaves on
firmware 12.52 - every remaining claim of that kind needs the machine, not a
search. Nothing in this file was measured on hardware.
