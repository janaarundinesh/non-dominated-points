#!/bin/bash
# The sequential measurements, from a build directory whose parent is the
# repository:
#
#   cd build && ../scripts/serial_sweep.sh
#
# 1. Maxima_method and brute_force over Test1-Test6 of every dimension, into
#    ../results/maxima_benchmark.csv and ../results/brute_force_benchmark.csv
#    (one row per configuration, replaced on re-runs).
# 2. large_benchmark over Test1-Test7 of every dimension, one dataset per
#    process, into ../plots/data/memory_and_large_n.csv. That file is started
#    afresh, because large_benchmark appends.

set -euo pipefail

DIMS=${DIMS:-"5 6 7 8 9 10"}
LARGE_TESTS=${LARGE_TESTS:-"1 2 3 4 5 6 7"}

for binary in Maxima_method brute_force large_benchmark; do
    if [ ! -x "./$binary" ]; then
        echo "$binary not found in $(pwd). Build the project with CMake first."
        exit 1
    fi
done

mkdir -p ../results ../plots/data

for d in $DIMS; do
    ./Maxima_method "../DataSets/${d}D_Data"
    ./brute_force "../DataSets/${d}D_Data"
done

memory_csv=../plots/data/memory_and_large_n.csv
rm -f "$memory_csv"

for d in $DIMS; do
    for t in $LARGE_TESTS; do
        ./large_benchmark "$memory_csv" "../DataSets/${d}D_Data/Test${t}.txt"
    done
done
