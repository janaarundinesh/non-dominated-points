# Shared set-up for the job scripts in jobs/. Each job sources this file first.
#
# Jobs must be submitted from the repository root (sbatch jobs/<name>.sbatch),
# because SLURM runs a copy of the job script from its own spool directory and
# the submit directory is the only way back to the checkout.
#
# Settings a job takes from the environment, all optional:
#
#   NDP_MODULES  modules to load, separated by spaces
#                (default: mpi/openmpi/4.1.0)
#   NP           process counts of the MPI sweeps (default: 1 to 10)
#   REPS         repetitions per configuration
#   DIMS, TESTS  dimensions and dataset numbers (Test1 .. Test7)
#
# Pass them with sbatch, for example:
#
#   sbatch --export=ALL,NP="1 2 4 8",REPS=5 jobs/mpi_maxima2.sbatch

NDP_REPO=${SLURM_SUBMIT_DIR:-$(pwd)}

if [ ! -f "$NDP_REPO/CMakeLists.txt" ] || [ ! -d "$NDP_REPO/jobs" ]; then
    echo "Submit the job from the repository root: cd non-dominated-points && sbatch jobs/<name>.sbatch"
    exit 1
fi

cd "$NDP_REPO"

if ! command -v module >/dev/null 2>&1 && [ -f /etc/profile.d/modules.sh ]; then
    . /etc/profile.d/modules.sh
fi

NDP_MODULES=${NDP_MODULES-"mpi/openmpi/4.1.0"}

if [ -n "$NDP_MODULES" ]; then
    if ! command -v module >/dev/null 2>&1; then
        echo "The module command is not available on $(hostname); cannot load: $NDP_MODULES"
        exit 1
    fi

    for name in $NDP_MODULES; do
        if ! module load "$name"; then
            echo "module load $name failed. Run jobs/environment.sbatch to list the modules of this cluster."
            exit 1
        fi
    done
fi

set -euo pipefail

export NP=${NP:-"1 2 3 4 5 6 7 8 9 10"}

echo "job ${SLURM_JOB_ID:-none} (${SLURM_JOB_NAME:-interactive}) on $(hostname), $(date)"
echo "repository: $NDP_REPO"
echo "modules: ${NDP_MODULES:-none}"
echo "tasks: ${SLURM_NTASKS:-unset}"

# The binaries the job needs must have been built by jobs/build.sbatch.
ndp_require_binaries() {
    local binary

    for binary in "$@"; do
        if [ ! -x "build/$binary" ]; then
            echo "build/$binary is missing. Submit jobs/build.sbatch first and wait until it has finished."
            exit 1
        fi
    done
}

# The benchmark datasets are not in git; they are copied to the cluster by hand
# (see CLUSTER.md).
ndp_require_datasets() {
    local d t file

    for d in $1; do
        for t in $2; do
            file="DataSets/${d}D_Data/Test${t}.txt"

            if [ ! -f "$file" ]; then
                echo "$file is missing. Copy DataSets/ to the cluster first (see CLUSTER.md)."
                exit 1
            fi
        done
    done
}

# mpirun may only start as many processes as SLURM has given the job.
ndp_check_process_counts() {
    local np largest=0

    for np in $NP; do
        if [ "$np" -gt "$largest" ]; then
            largest=$np
        fi
    done

    if [ -n "${SLURM_NTASKS:-}" ] && [ "$largest" -gt "$SLURM_NTASKS" ]; then
        echo "NP goes up to $largest, but the job has only $SLURM_NTASKS tasks. Submit with --ntasks=$largest."
        exit 1
    fi
}

# What the measurements were taken on, next to the CSVs they belong to.
ndp_record_node() {
    local record="results/cluster_node_${SLURM_JOB_ID:-local}.txt"

    mkdir -p results

    {
        echo "job: ${SLURM_JOB_ID:-none} ${SLURM_JOB_NAME:-}"
        echo "date: $(date)"
        echo "host: $(hostname)"
        echo "modules: ${NDP_MODULES:-none}"
        echo
        lscpu 2>/dev/null || true
        echo
        grep -E "^CMAKE_CXX_COMPILER:|^CMAKE_BUILD_TYPE:" build/CMakeCache.txt 2>/dev/null || true
        mpirun --version 2>&1 | head -2 || true
    } > "$record"

    echo "node details written to $record"
}
