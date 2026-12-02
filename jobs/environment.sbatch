#!/bin/bash
#SBATCH --job-name=ndp-environment
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --time=00:10:00
#SBATCH --output=ndp-environment-%j.log

# Describes the cluster from inside a job: the node's processor and core count,
# the modules on offer and the compilers, CMake and MPI found after loading
# NDP_MODULES. Submit it first and read ndp-environment-<job id>.log before
# choosing modules and process counts.

NDP_MODULES=${NDP_MODULES-""}
. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

set +eu

echo
echo "== node"
lscpu
echo
nproc
free -g 2>/dev/null

echo
echo "== SLURM view of this node"
scontrol show node "$(hostname -s)" 2>/dev/null

echo
echo "== available modules"
module avail 2>&1

for candidate in "mpi/openmpi/4.1.0"; do
    echo
    echo "== after module load $candidate"
    module load "$candidate" 2>&1
    for tool in cmake c++ g++ mpicxx mpirun python3; do
        printf '%-8s %s\n' "$tool" "$(command -v $tool)"
    done
    cmake --version 2>&1 | head -1
    c++ --version 2>&1 | head -1
    mpirun --version 2>&1 | head -1
    python3 --version 2>&1
done
