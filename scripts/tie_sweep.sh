#!/bin/bash
# Running time of MAXIMA2 and the quadratic baseline on tie-heavy inputs, into
# plots/data/tie_benchmark.csv. Run from the repository root after building:
#
#   scripts/tie_sweep.sh build/tie_benchmark
#
# block: share of points (percent) tied on the split coordinate.
# grid:  number of distinct values per coordinate.
# The baseline is stopped at MAX_BRUTE_FORCE points, because it is quadratic.

set -euo pipefail

BINARY=${1:?usage: tie_sweep.sh <path/to/tie_benchmark>}
OUTPUT=${OUTPUT:-plots/data/tie_benchmark.csv}

DIMS=${DIMS:-"5 10"}
POINTS=${POINTS:-"10000 100000"}
SHARES=${SHARES:-"0 10 25 50 75 90 100"}
LEVELS=${LEVELS:-"2 4 16 256"}
MAX_BRUTE_FORCE=${MAX_BRUTE_FORCE:-10000}

mkdir -p "$(dirname "$OUTPUT")"
rm -f "$OUTPUT"

run() {
    "$BINARY" "$OUTPUT" "$1" "$2" "$3" "$4" maxima2

    if [ "$4" -le "$MAX_BRUTE_FORCE" ]; then
        "$BINARY" "$OUTPUT" "$1" "$2" "$3" "$4" brute_force
    fi
}

for d in $DIMS; do
    for n in $POINTS; do
        for share in $SHARES; do
            run block "$share" "$d" "$n"
        done

        for levels in $LEVELS; do
            run grid "$levels" "$d" "$n"
        done
    done
done
