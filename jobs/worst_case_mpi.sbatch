#!/bin/bash
#SBATCH --job-name=ndp-worst-case-mpi
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=20
#SBATCH --exclusive
#SBATCH --time=06:00:00
#SBATCH --output=ndp-worst-case-mpi-%j.log

# The MPI programs on the antichain, the input on which every point is maximal:
# the marry-go-round at eight processes over all dimensions and sizes, and all
# four programs over process counts in 5D and 10D at 10^4 and 10^5 points.
# Needs python3 (standard library only).

NP=${NP:-"1 2 4 8 10 16 20"}
. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

ndp_require_binaries MPI_Marrygomethod MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation antichain_dataset
ndp_check_process_counts
ndp_record_node

python3 scripts/worst_case_mpi_sweep.py --mpi-binary build/MPI_Marrygomethod \
    --dataset-tool build/antichain_dataset --timeout 3600 --processes 8

python3 scripts/worst_case_mpi_sweep.py --mpi-binary build/MPI_Marrygomethod \
    --dataset-tool build/antichain_dataset --timeout 3600 --processes $NP \
    --dimensions 5 10 --points 10000 100000

for variant in Tree AllGather Rotation; do
    binary=MPI_DnC_$variant
    name=mpi_dnc_$(echo "$variant" | tr '[:upper:]' '[:lower:]')

    python3 scripts/worst_case_mpi_sweep.py --mpi-binary "build/$binary" \
        --dataset-tool build/antichain_dataset --timeout 3600 --algorithm "$name" \
        --scaling-output "plots/data/worst_case_${name}_scaling.csv" \
        --processes $NP --dimensions 5 10 --points 10000 100000
done

echo "worst case finished"
