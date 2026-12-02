#!/bin/bash
# Marry-go-round benchmark over dimensions, input sizes and process counts.
# Writes ../results/mpi_marry_go_round_benchmark.csv (one row per run) and
# ../results/mpi_marry_go_round_timing.csv (the phase split of each run).
#
# Run it from build/, locally or inside a job (jobs/mpi_brute_force.sbatch):
#
#   cd build && NP="1 2 3 4 5 6 7 8 9 10" ../scripts/mpi_marry_go.sh
#
# A campaign starts with fresh CSVs: files left by an earlier campaign are moved
# aside with a time stamp, so one file never mixes two generations of runs.

set -euo pipefail

# Use the CMake-built binary, so that cluster and local runs use the same
# optimisation flags. Configure with -DNDP_ENABLE_MPI=ON.
if [ ! -x ./MPI_Marrygomethod ]; then
    echo "MPI_Marrygomethod not found in $(pwd). Build it with CMake and run from build/."
    exit 1
fi

NP=${NP:-"1 2 3 4 5 6 7 8 9 10"}
REPS=${REPS:-3}
DIMS=${DIMS:-"5 6 7 8 9 10"}
TESTS=${TESTS:-"1 2 3 4 5 6"}

mkdir -p ../results

stamp=$(date +%Y%m%d-%H%M%S)

for csv in mpi_marry_go_round_benchmark.csv mpi_marry_go_round_timing.csv; do
    if [ -f "../results/$csv" ]; then
        mv "../results/$csv" "../results/${csv%.csv}.$stamp.csv"
    fi
done

for d in $DIMS; do
    for t in $TESTS; do
        file="../DataSets/${d}D_Data/Test${t}.txt"
        for np in $NP; do
            for rep in $(seq 1 "$REPS"); do
                mpirun -np "$np" ./MPI_Marrygomethod "$file"
            done
        done
    done
done
