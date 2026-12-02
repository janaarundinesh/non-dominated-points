#!/bin/bash
#SBATCH --job-name=ndp-serial
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --exclusive
#SBATCH --time=04:00:00
#SBATCH --output=ndp-serial-%j.log

# The sequential baselines on a compute node: MAXIMA2 and brute force on the
# uniform datasets (Test1-Test6), MAXIMA2 with peak memory up to a million
# points (Test7), and both algorithms on the antichain. A parallel run on this
# cluster is only comparable with these numbers, not with a laptop's.
#
# The node is reserved exclusively, so no other job shares its cores or memory
# bandwidth during the timing.

. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

DIMS=${DIMS:-"5 6 7 8 9 10"}

ndp_require_binaries Maxima_method brute_force large_benchmark worst_case_benchmark
ndp_require_datasets "$DIMS" "1 2 3 4 5 6 7"
ndp_record_node

(cd build && DIMS="$DIMS" ../scripts/serial_sweep.sh)
DIMS="$DIMS" scripts/worst_case_sweep.sh build/worst_case_benchmark plots/data/worst_case_all_maxima.csv

echo "serial measurements finished"
