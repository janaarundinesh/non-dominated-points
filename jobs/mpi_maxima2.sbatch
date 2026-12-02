#!/bin/bash
#SBATCH --job-name=ndp-mpi-maxima2
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=20
#SBATCH --exclusive
#SBATCH --time=04:00:00
#SBATCH --output=ndp-mpi-maxima2-%j.log

# The two distributed versions of MAXIMA2 (merge tree and slab filter) on one
# node, over process counts, in 5D and 10D at 10^4, 10^5 and 10^6 points. The
# results are first checked against the sequential MAXIMA2 at the largest
# process count; the job stops if they differ.
#
# --ntasks is the largest process count; raise it together with NP if a node
# has more cores.

NP=${NP:-"1 2 3 4 5 6 7 8 9 10 12 16 20"}
. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

DIMS=${DIMS:-"5 10"}
TESTS=${TESTS:-"5 6 7"}
REPS=${REPS:-3}

ndp_require_binaries MPI_Maxima2Tree MPI_Maxima2Slab
ndp_require_datasets "$DIMS" "$TESTS"
ndp_check_process_counts
ndp_record_node

largest=$(echo $NP | tr ' ' '\n' | sort -n | tail -1)
check=$(mktemp -d)
mkdir -p "$check/run" "$check/results"

for program in MPI_Maxima2Tree MPI_Maxima2Slab; do
    for d in $DIMS; do
        line=$(cd "$check/run" && mpirun -np "$largest" "$NDP_REPO/build/$program" "$NDP_REPO/DataSets/${d}D_Data/Test5.txt" --verify | grep "verified=" || true)
        echo "$program ${d}D Test5 P=$largest: $line"

        case "$line" in
            *verified=yes*) ;;
            *) echo "$program does not match the sequential MAXIMA2; stopping."; exit 1 ;;
        esac
    done
done

rm -rf "$check"

cd build
NP="$NP" DIMS="$DIMS" TESTS="$TESTS" REPS="$REPS" ../scripts/mpi_maxima2_sweep.sh

echo "distributed MAXIMA2 finished"
