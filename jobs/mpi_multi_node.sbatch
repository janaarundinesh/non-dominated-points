#!/bin/bash
#SBATCH --job-name=ndp-multi-node
#SBATCH --partition=compute2011
#SBATCH --nodes=8
#SBATCH --ntasks-per-node=16
#SBATCH --exclusive
#SBATCH --time=12:00:00
#SBATCH --output=ndp-multi-node-%j.log

# One node against several nodes, up to 128 processes: every process count is
# run packed (ranks fill one node before the next) and spread (ranks dealt
# round-robin over all eight nodes), in the same allocation. See
# scripts/mpi_placement_sweep.sh for what is measured and where it is written.
#
# 8 nodes x 16 tasks give 128 slots. With fewer or larger nodes keep
# nodes x tasks-per-node >= the largest NP, for example:
#
#   sbatch --nodes=4 --ntasks-per-node=32 jobs/mpi_multi_node.sbatch

NP=${NP:-"1 2 4 8 16 32 64 128"}
. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

DIMS=${DIMS:-"5 10"}
TESTS=${TESTS:-"5 6 7"}

ndp_require_binaries MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation MPI_Marrygomethod large_benchmark
ndp_require_datasets "$DIMS" "$TESTS"
ndp_check_process_counts

echo "nodes: ${SLURM_JOB_NODELIST:-unknown} (${SLURM_NNODES:-?} nodes, ${SLURM_NTASKS_PER_NODE:-?} tasks per node)"

out="results/cluster/multi_node_${SLURM_JOB_ID:-local}"

NP="$NP" DIMS="$DIMS" TESTS="$TESTS" scripts/mpi_placement_sweep.sh "$out"

ndp_record_node
mv "results/cluster_node_${SLURM_JOB_ID:-local}.txt" "$out/node.txt"
echo "${SLURM_JOB_NODELIST:-unknown}" > "$out/nodelist.txt"

echo "multi-node campaign finished: $out"
