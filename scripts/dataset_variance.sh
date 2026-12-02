#!/bin/bash
# How much a result depends on the particular random dataset, as opposed to
# repeated runs on one dataset: MAXIMA2 on SEEDS freshly generated datasets per
# configuration, one row per dataset in plots/data/dataset_variance.csv.
#
# Run from the repository root after building large_benchmark:
#
#   scripts/dataset_variance.sh build/large_benchmark
#
# The datasets are written to a temporary directory and removed afterwards.

set -euo pipefail

BINARY=${1:?usage: dataset_variance.sh <path/to/large_benchmark>}
OUTPUT=${OUTPUT:-plots/data/dataset_variance.csv}

DIMS=${DIMS:-"5 10"}
POINTS=${POINTS:-"10000 100000"}
SEEDS=${SEEDS:-10}

workdir=$(mktemp -d "${TMPDIR:-/tmp}/ndp_variance.XXXXXX")
trap 'rm -r "$workdir"' EXIT

mkdir -p "$(dirname "$OUTPUT")"
rm -f "$OUTPUT"

for d in $DIMS; do
    for n in $POINTS; do
        for seed in $(seq 1 "$SEEDS"); do
            python3 scripts/create_testcases.py --out "$workdir/s$seed" \
                --dimensions "$d" --points "$n" --seed "$seed" >/dev/null

            dataset=$(ls "$workdir/s$seed/${d}D_Data/"Test*.txt)

            "$BINARY" "$OUTPUT" "$dataset"

            rm -r "$workdir/s$seed"
        done
    done
done
