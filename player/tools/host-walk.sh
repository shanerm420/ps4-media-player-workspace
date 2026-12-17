#!/bin/sh
# Build the fixture library the scripted walk scans, so `make walk` is one
# command from a clean desk. Not a test of the console: three tracks in one
# album, a film with a sidecar subtitle, three pictures.
set -e
dir=${1:-/tmp/r168lib}
src=$(find "$(dirname "$0")/../test" -name '*.mp3' | head -1)
[ -n "$src" ] || { echo "no sample mp3 under test/"; exit 1; }

rm -rf "$dir"
mkdir -p "$dir/Music/Album" "$dir/Videos" "$dir/Pictures"
# Ten tracks, so the page keys have more than one page to move between.
i=1
while [ $i -le 10 ]; do
  cp "$src" "$dir/Music/Album/$(printf '%02d' $i)-track$i.mp3"
  i=$((i + 1))
done
: > "$dir/Videos/clip.mp4"
printf '1\n00:00:01,000 --> 00:00:03,000\nHello\n\n' > "$dir/Videos/clip.srt"
python3 - "$dir" <<'EOF'
import sys, os
from PIL import Image
d = sys.argv[1]
for i, c in enumerate([(120, 60, 40), (40, 90, 140), (90, 140, 60)]):
    im = Image.new('RGB', (800, 600), c)
    for x in range(0, 800, 50):
        for y in range(0, 600, 50):
            im.putpixel((x, y), (255, 255, 255))
    im.save(os.path.join(d, 'Pictures', 'pic%d.jpg' % (i + 1)), quality=90)
EOF
echo "walk library in $dir"
