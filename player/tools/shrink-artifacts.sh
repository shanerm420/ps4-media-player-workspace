#!/usr/bin/env bash
# Keep the chat workspace inside Cloud's 4 GiB saved-copy limit.
#
# The space was never the project's source: it was two things that can be
# rebuilt - uncompressed .bmp frames written by the preview renderer (8 MB each,
# ~400 of them) and package caches in $HOME. This converts the frames to PNG
# losslessly and drops the caches. Nothing it removes is a build input.
#
# Run it when Cloud says the project is too big to save, or after a long
# render pass:
#
#   bash tools/shrink-artifacts.sh           # act
#   bash tools/shrink-artifacts.sh --dry-run # only report
#
# Exit 0 always: it is a housekeeping tool, not a gate.
set -u

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"   # tools -> player -> files -> chat workspace
DRY=0
[ "${1:-}" = "--dry-run" ] && DRY=1

say() { printf '%s\n' "$*"; }

human() { du -sh "$1" 2>/dev/null | cut -f1; }

say "workspace: $ROOT  ($(human "$ROOT"))"
say "home:      $HOME  ($(human "$HOME"))"

n=$(find "$ROOT" -name '*.bmp' 2>/dev/null | wc -l)
bytes=$(find "$ROOT" -name '*.bmp' -printf '%s\n' 2>/dev/null | awk '{s+=$1} END{print s+0}')
say "bmp frames: $n files, $(awk -v b="$bytes" 'BEGIN{printf "%.2f GiB", b/1073741824}')"

if [ "$DRY" = 0 ] && [ "$n" -gt 0 ]; then
  python3 - "$ROOT" <<'PY'
import os, sys
from PIL import Image
root = sys.argv[1]
bmps = [os.path.join(d, f) for d, _, fs in os.walk(root) for f in fs if f.lower().endswith(".bmp")]
saved = 0
for p in bmps:
    png = p[:-4] + ".png"
    try:
        before = os.path.getsize(p)
        if not (os.path.exists(png) and os.path.getsize(png) > 0):
            with Image.open(p) as im:
                im.save(png, "PNG", compress_level=6)
        os.remove(p)
        saved += before - os.path.getsize(png)
    except Exception as e:
        print("skip", p, e)
print("converted %d frames, freed %.2f GiB" % (len(bmps), saved / 1073741824))
PY
fi

for cache in "$HOME/mamba/pkgs" "$HOME/apt/lists"; do
  if [ -d "$cache" ]; then
    say "cache $(human "$cache")  $cache"
    [ "$DRY" = 0 ] && rm -rf "$cache"
  fi
done

say "now workspace $(human "$ROOT"), home $(human "$HOME")"
