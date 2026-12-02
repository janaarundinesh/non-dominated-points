#!/bin/bash
#SBATCH --job-name=ndp-mpi-brute-force
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=20
#SBATCH --exclusive
#SBATCH --time=08:00:00
#SBATCH --output=ndp-mpi-brute-force-%j.log

# The three distributed brute-force programs on one node: the phase breakdown
# of the marry-go-round, then the marry-go-round, the ring and the
# fan-in/fan-out over every dimension and Test1-Test6.
#
# --ntasks is the largest process count; raise it together with NP if a node
# has more cores (jobs/environment.sbatch shows how many).

NP=${NP:-"1 2 3 4 5 6 7 8 9 10 12 16 20"}
. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

DIMS=${DIMS:-"5 6 7 8 9 10"}
TESTS=${TESTS:-"1 2 3 4 5 6"}
REPS=${REPS:-3}

ndp_require_binaries MPI_Marrygomethod MPI_Ringmethod MPI_FanInOut
ndp_require_datasets "$DIMS" "$TESTS"
ndp_check_process_counts
ndp_record_node

cd build

# Both marry-go-round sweeps write the same two CSVs and each moves the files of
# the one before aside. The phase breakdown goes first: it copies its timing
# file to plots/data/ itself, and the full campaign then stays in results/.
NP="$NP" REPS=5 ../scripts/mpi_timing_sweep.sh > /dev/null
echo "phase breakdown finished"

NP="$NP" DIMS="$DIMS" TESTS="$TESTS" REPS="$REPS" ../scripts/mpi_marry_go.sh > /dev/null
echo "marry-go-round finished"

NP="$NP" DIMS="$DIMS" TESTS="$TESTS" REPS="$REPS" ../scripts/mpi_ring_fan_sweep.sh
echo "ring and fan-in/fan-out finished"
