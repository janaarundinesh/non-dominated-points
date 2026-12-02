#!/bin/bash
# Phase breakdown of the marry-go-round on a few datasets: one row per run in
# ../results/mpi_marry_go_round_timing.csv, with the wall time split into
# scatter, local work, cross-filter, communication, barriers, gather and the
# remainder. The finished file is copied to plots/data/, where
# plots/fig_comparison.py reads it.
#
# The binary writes relative to its working directory ("../results"), so run it
# from a build directory whose parent is the repository:
#
#   cd build && ../scripts/mpi_timing_sweep.sh
#
# The campaign starts with fresh CSVs: files left by an earlier run are moved
# aside with a time stamp.

set -euo pipefail

NP=${NP:-"1 2 4 6 8 10"}
REPS=${REPS:-5}
DATASETS=${DATASETS:-"5D_Data/Test5.txt 10D_Data/Test5.txt 10D_Data/Test6.txt"}

if [ ! -x ./MPI_Marrygomethod ]; then
    echo "MPI_Marrygomethod not found in $(pwd). Build it with CMake first."
    exit 1
fi

mkdir -p ../results ../plots/data

stamp=$(date +%Y%m%d-%H%M%S)

for csv in mpi_marry_go_round_benchmark.csv mpi_marry_go_round_timing.csv; do
    if [ -f "../results/$csv" ]; then
        mv "../results/$csv" "../results/${csv%.csv}.$stamp.csv"
    fi
done

for dataset in $DATASETS; do
    for np in $NP; do
        for rep in $(seq 1 "$REPS"); do
            mpirun -np "$np" ./MPI_Marrygomethod "../DataSets/$dataset"
        done
    done
done

cp ../results/mpi_marry_go_round_timing.csv ../plots/data/mpi_marry_go_round_timing.csv
