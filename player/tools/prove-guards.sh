#!/bin/sh
# prove-guards - the only acceptable proof that a height guard is an optimisation
# and not a change of picture: build the same look.c twice, once with every
# "if (fy > N)" guard forced true, render every look on both, and compare the
# frames byte for byte. Any look whose frames differ has a guard that cuts
# visible pixels, whatever the bench says.
#
# usage: tools/prove-guards.sh [w] [h]
# exit 0: every look identical.  exit 1: at least one differs (named).
set -eu
cd "$(dirname "$0")/.."
W=${1:-960}
H=${2:-540}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 - "$TMP/look_forced.c" <<'PY'
import re, sys
src = open("rebuild/look.c").read()
n = len(re.findall(r"if \(fy > [-0-9.]+f\) \{ /\* guard:exact \*/", src))
out = re.sub(r"if \(fy > [-0-9.]+f\) \{ /\* guard:exact \*/", "if (fy > -1.0f) {", src)
open(sys.argv[1], "w").write(out)
print("guards forced: %d" % n, file=sys.stderr)
PY
cc -O2 -std=c11 -D_POSIX_C_SOURCE=200809L -Irebuild -Isrc tools/bench-looks.c \
   rebuild/look.c rebuild/draw.c rebuild/theme.c -lm -o "$TMP/a"
cc -O2 -std=c11 -D_POSIX_C_SOURCE=200809L -Irebuild -Isrc tools/bench-looks.c \
   "$TMP/look_forced.c" rebuild/draw.c rebuild/theme.c -lm -o "$TMP/b"
"$TMP/a" "$W" "$H" 1 "$TMP/ga" >/dev/null
"$TMP/b" "$W" "$H" 1 "$TMP/gb" >/dev/null
bad=0
for f in "$TMP/ga"/*.ppm; do
    n=$(basename "$f")
    if cmp -s "$f" "$TMP/gb/$n"; then :; else
        echo "DIFFERS  $n"; bad=$((bad+1))
    fi
done
echo "guard proof: $(ls "$TMP/ga" | wc -l) looks, $bad differ"
[ "$bad" -eq 0 ]
