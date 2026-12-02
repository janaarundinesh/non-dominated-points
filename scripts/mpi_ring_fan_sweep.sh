#!/bin/bash
# The ring and the fan-in/fan-out programs over dimensions, input sizes and
# process counts: one row per run in ../results/mpi_ring_benchmark.csv and
# ../results/mpi_fan_in_out_benchmark.csv. The two programs are interleaved per
# process count, so a slow phase of the machine hits both alike.
#
# Run it from build/, locally or inside a job (jobs/mpi_brute_force.sbatch):
#
#   cd build && ../scripts/mpi_ring_fan_sweep.sh
#
# A campaign starts with fresh CSVs: files left by an earlier campaign are moved
# aside with a time stamp.

set -euo pipefail

NP=${NP:-"1 2 3 4 5 6 7 8 9 10"}
REPS=${REPS:-3}
DIMS=${DIMS:-"5 6 7 8 9 10"}
TESTS=${TESTS:-"1 2 3 4 5 6"}
PROGRAMS=${PROGRAMS:-"MPI_Ringmethod MPI_FanInOut"}

csv_name() {
    case "$1" in
        MPI_Ringmethod) echo mpi_ring_benchmark ;;
        MPI_FanInOut) echo mpi_fan_in_out_benchmark ;;
        *) echo "unknown program $1" >&2; exit 1 ;;
    esac
}

for program in $PROGRAMS; do
    if [ ! -x "./$program" ]; then
        echo "$program not found in $(pwd). Build it with CMake first."
        exit 1
    fi
done

mkdir -p ../results

stamp=$(date +%Y%m%d-%H%M%S)

for program in $PROGRAMS; do
    csv="../results/$(csv_name "$program").csv"

    if [ -f "$csv" ]; then
        mv "$csv" "${csv%.csv}.$stamp.csv"
    fi
done

for d in $DIMS; do
    for t in $TESTS; do
        file="../DataSets/${d}D_Data/Test${t}.txt"

        for np in $NP; do
            for program in $PROGRAMS; do
                for rep in $(seq 1 "$REPS"); do
                    mpirun -np "$np" "./$program" "$file" > /dev/null
                done
            done
        done
    done
done
