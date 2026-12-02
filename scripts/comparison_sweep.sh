#!/bin/bash
# All six methods on the same inputs in one session, for
# plots/fig_comparison.py and comparison_report.tex:
#
#   sequential brute force, sequential MAXIMA2,
#   MPI_Marrygomethod, MPI_DnC_Tree, MPI_DnC_AllGather, MPI_DnC_Rotation.
#
# Run from a build directory whose parent is the repository:
#
#   cd build && ../scripts/comparison_sweep.sh
#
# Output, in ../plots/data/comparison/ (replaced on every run):
#
#   sequential.csv                  both sequential algorithms
#   mpi_marry_go_round_timing.csv   one row per run, with the phase split
#   mpi_dnc_tree_timing.csv
#   mpi_dnc_allgather_timing.csv
#   mpi_dnc_rotation_timing.csv
#
# The quadratic methods take minutes on a million points in 10D, so on the
# largest dataset (LARGE_TEST) sequential brute force runs LARGE_REPS times and
# the marry-go-round only at the process counts in LARGE_BRUTE_FORCE_NP.

set -euo pipefail

NP=${NP:-"1 2 4 6 8 10"}
REPS=${REPS:-3}
DIMS=${DIMS:-"5 10"}
TESTS=${TESTS:-"5 6 7"}
LARGE_TEST=${LARGE_TEST:-7}
LARGE_REPS=${LARGE_REPS:-1}
LARGE_BRUTE_FORCE_NP=${LARGE_BRUTE_FORCE_NP:-"8 10"}

for program in sequential_benchmark MPI_Marrygomethod MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation; do
    if [ ! -x "./$program" ]; then
        echo "$program not found in $(pwd). Build the project with CMake first."
        exit 1
    fi
done

BIN=$(pwd)
DATA=$(cd .. && pwd)/DataSets
OUT=$(cd .. && pwd)/plots/data/comparison

rm -rf "$OUT"
mkdir -p "$OUT"

campaign=$(mktemp -d)
trap 'rm -rf "$campaign"' EXIT
mkdir -p "$campaign/run" "$campaign/results"

for d in $DIMS; do
    for t in $TESTS; do
        file="$DATA/${d}D_Data/Test${t}.txt"

        brute_force_reps=$REPS
        marry_np=$NP

        if [ "$t" = "$LARGE_TEST" ]; then
            brute_force_reps=$LARGE_REPS
            marry_np=$LARGE_BRUTE_FORCE_NP
        fi

        "$BIN/sequential_benchmark" "$OUT/sequential.csv" "$file" maxima2 "$REPS"
        "$BIN/sequential_benchmark" "$OUT/sequential.csv" "$file" brute_force "$brute_force_reps"

        for np in $NP; do
            for program in MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation; do
                for rep in $(seq 1 "$REPS"); do
                    (cd "$campaign/run" && mpirun -np "$np" "$BIN/$program" "$file" > /dev/null)
                done
            done
        done

        for np in $marry_np; do
            for rep in $(seq 1 "$brute_force_reps"); do
                (cd "$campaign/run" && mpirun -np "$np" "$BIN/MPI_Marrygomethod" "$file" > /dev/null)
            done
        done

        echo "$(date +%H:%M:%S) ${d}D Test$t done"
    done
done

for name in mpi_marry_go_round mpi_dnc_tree mpi_dnc_allgather mpi_dnc_rotation; do
    cp "$campaign/results/${name}_timing.csv" "$OUT/${name}_timing.csv"
done
