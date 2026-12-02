#!/bin/bash
# The three distributed versions of MAXIMA2 over process counts, on the uniform
# datasets: one row per run in
# ../results/mpi_dnc_{tree,allgather,rotation}_benchmark.csv and, with the
# phase split, in ../results/mpi_dnc_{tree,allgather,rotation}_timing.csv.
# The finished timing files are copied to plots/data/, where the figure scripts
# read them. Afterwards the sequential MAXIMA2 is timed on the same inputs into
# plots/data/mpi_dnc_sequential.csv, so that the speed-ups compare runs of
# one session: between sessions the same binary can differ by 10 % or more.
#
# The programs write relative to their working directory ("../results"), so
# run this from a build directory whose parent is the repository:
#
#   cd build && ../scripts/mpi_dnc_sweep.sh
#
# The campaign starts with fresh CSVs: files left by an earlier run are moved
# aside with a time stamp. Only the CSVs of the programs in PROGRAMS are
# touched, so one program can be measured again on its own:
#
#   cd build && PROGRAMS=MPI_DnC_Tree ../scripts/mpi_dnc_sweep.sh

set -euo pipefail

NP=${NP:-"1 2 3 4 5 6 7 8 9 10"}
REPS=${REPS:-3}
DIMS=${DIMS:-"5 10"}
TESTS=${TESTS:-"5 6 7"}
PROGRAMS=${PROGRAMS:-"MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation"}

for program in $PROGRAMS; do
    if [ ! -x "./$program" ]; then
        echo "$program not found in $(pwd). Build it with CMake first."
        exit 1
    fi
done

mkdir -p ../results ../plots/data

stamp=$(date +%Y%m%d-%H%M%S)

csv_name() {
    case "$1" in
        MPI_DnC_Tree) echo mpi_dnc_tree ;;
        MPI_DnC_AllGather) echo mpi_dnc_allgather ;;
        MPI_DnC_Rotation) echo mpi_dnc_rotation ;;
        *) echo "unknown program $1" >&2; exit 1 ;;
    esac
}

for program in $PROGRAMS; do
    name=$(csv_name "$program")

    for kind in benchmark timing; do
        csv="../results/${name}_${kind}.csv"

        if [ -f "$csv" ]; then
            mv "$csv" "../results/${name}_${kind}.$stamp.csv"
        fi
    done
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

for program in $PROGRAMS; do
    name=$(csv_name "$program")

    if [ -f "../results/${name}_timing.csv" ]; then
        cp "../results/${name}_timing.csv" "../plots/data/${name}_timing.csv"
    fi
done

if [ -x ./large_benchmark ]; then
    sequential=../plots/data/mpi_dnc_sequential.csv
    rm -f "$sequential"

    for d in $DIMS; do
        for t in $TESTS; do
            ./large_benchmark "$sequential" "../DataSets/${d}D_Data/Test${t}.txt" > /dev/null
        done
    done
fi
