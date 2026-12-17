#!/bin/sh
# Three consecutive green runs of the whole gate, with identical verdicts.
#
# One green run is a fact about one run: a config file, a cache or a build stamp
# can make it pass. The rule is three in a row, on the same tree, with the same
# pass lines. This script is the rule; `make three-green` is the command.
#
# Each pass is:
#   make -C rebuild walk   every screen, every mapped control, play-order checks
#   make check             host tests, package gate, rules, links, skills, mutation
#
# RUNS=5 make three-green overrides the count for a deliberately harder gate.
set -u
runs=${RUNS:-3}
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root" || exit 1
tmp=${TMPDIR:-/tmp}/three-green.$$
mkdir -p "$tmp" || exit 1
trap 'rm -rf "$tmp"' EXIT INT TERM

sig=""
i=1
while [ "$i" -le "$runs" ]; do
    echo "== pass $i/$runs: walk"
    if ! make -C rebuild walk > "$tmp/walk-$i.log" 2>&1; then
        echo "FAIL pass $i: make -C rebuild walk"; tail -20 "$tmp/walk-$i.log"; exit 1
    fi
    echo "== pass $i/$runs: check"
    if ! make check > "$tmp/check-$i.log" 2>&1; then
        echo "FAIL pass $i: make check"; grep -E '^FAIL' "$tmp/check-$i.log" | head -20; exit 1
    fi
    echo "== pass $i/$runs: memory"
    if ! python3 tools/session.py check --quiet > "$tmp/mem-$i.log" 2>&1; then
        echo "FAIL pass $i: tools/session.py check"; sed -n '1,20p' "$tmp/mem-$i.log"; exit 1
    fi
    # The verdict lines, not the clock: identical passes must say identical things.
    this=$(grep -E '^(PASS|FAIL|check-|ALL TESTS|mutation self-test|rule index|visuals check|exam:|skill-use:|skill-routing:)' "$tmp/check-$i.log" | sed 's/[[:space:]]*$//' | sha256sum | cut -c1-16)
    echo "   pass $i verdict digest $this"
    if [ -z "$sig" ]; then
        sig=$this
    elif [ "$this" != "$sig" ]; then
        echo "FAIL pass $i: verdicts differ from pass 1 ($sig vs $this) - a flaky green is a defect"
        grep -E '^(PASS|FAIL)' "$tmp/check-1.log" > "$tmp/a.txt"
        grep -E '^(PASS|FAIL)' "$tmp/check-$i.log" > "$tmp/b.txt"
        diff "$tmp/a.txt" "$tmp/b.txt" | head -20
        exit 1
    fi
    i=$((i + 1))
done
echo "three-green: $runs consecutive passes, identical verdicts ($sig)"
