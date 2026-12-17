#!/bin/sh
# coldstart.sh - walk the documented way in, from the committed tree only.
#
# Written 2026-11-29 because the generational review claimed a stranger could
# build and verify this project from the tree alone, and that claim had never
# been tested. It extracts HEAD into a temp directory, then runs the steps the
# tree's own documents give a newcomer, reporting where each one stops.
#
#   sh tools/coldstart.sh
#
# Exit status is 0 only if the steps a desk can complete all complete. The
# console build stops at sce_module/ on purpose: those are Sony runtime modules
# and are not committed (see docs/COLD-START.md).
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
TMP=${TMPDIR:-/tmp}/ump-coldstart-$$
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT

git -C "$ROOT" archive HEAD | tar -x -C "$TMP" || {
    echo "FAIL  cannot extract HEAD"
    exit 1
}
P="$TMP/files/ps4-media-player"
[ -d "$P" ] || P="$TMP"
echo "cold tree: $P"
echo

fail=0
step() {
    name=$1
    shift
    log="$TMP/step.log"
    if ( cd "$P" && "$@" ) > "$log" 2>&1; then
        echo "PASS  $name"
        return 0
    fi
    echo "FAIL  $name"
    tail -4 "$log" | sed 's/^/        /'
    fail=$((fail + 1))
    return 1
}

step "make deps (dependency fetch)" make deps
step "make status (generate the board the gate wants)" make status
# The board must land inside the tree it describes. It used to land in the
# folder above, which in a clone is somebody's home directory; the test passed
# anyway because the extracted tree sat in a parent named files/.
if [ -f "$P/files/STATUS.html" ]; then
    echo "PASS  status board written inside the tree"
elif [ -f "$(dirname "$P")/STATUS.html" ]; then
    echo "FAIL  status board written outside the tree ($(dirname "$P")/STATUS.html)"
    fail=$((fail + 1))
else
    echo "FAIL  make status wrote no board anywhere"
    fail=$((fail + 1))
fi
step "make check-self (gate tier that needs only this tree)" make check-self

# The full gate also reaches into the archive of console logs and packages, which
# is deliberately not in version control. In a cold tree that must be reported,
# not silently skipped and not papered over.
log="$TMP/fullcheck.log"
( cd "$P" && make check ) > "$log" 2>&1
if [ $? -eq 0 ]; then
    echo "PASS  make check (full gate)"
elif grep -q "can be reached from this archive" "$log"; then
    echo "EXPECTED  make check stops at the evidence archive (logs and packages are not versioned)"
else
    echo "FAIL  make check (full gate) stopped somewhere new:"
    grep -E "^FAIL" "$log" | head -3 | sed 's/^/        /'
    fail=$((fail + 1))
fi

# Compile, not just gate. Until 2026-11-29 this test never compiled anything: the
# console build stops at the Sony-module check before the compiler runs, so a
# third_party/ with no tracked files went unnoticed and a clone could not build.
step "make -C rebuild host (compile from the clean tree)" make -C rebuild host

# The console build needs the toolchain and the Sony modules; both are outside a
# clean tree by design. Run it only to record where it stops.
if [ -n "${OO_PS4_TOOLCHAIN:-}" ] && [ -d "$OO_PS4_TOOLCHAIN" ]; then
    log="$TMP/build.log"
    ( cd "$P/rebuild" && make PKG_LD="${PKG_LD:-}" ) > "$log" 2>&1
    if grep -q "sce_module/ is empty" "$log"; then
        echo "EXPECTED  console build stops at sce_module/ (Sony modules, not committed)"
    elif grep -q "\.pkg" "$log" && [ -f "$P/rebuild/IV0000-BREM00001_00-ULTIMATEMEDIA000.pkg" ]; then
        echo "PASS  console build reached a package without the Sony step (unexpected)"
    else
        echo "FAIL  console build stopped somewhere new:"
        tail -5 "$log" | sed 's/^/        /'
        fail=$((fail + 1))
    fi
else
    echo "SKIP  console build (OO_PS4_TOOLCHAIN not set)"
fi

echo
if [ "$fail" -eq 0 ]; then
    echo "coldstart: every desk-completable step passed"
else
    echo "coldstart: $fail step(s) failed"
fi
[ "$fail" -eq 0 ]
