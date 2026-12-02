#!/bin/bash
#SBATCH --job-name=ndp-build
#SBATCH --partition=compute2011
#SBATCH --nodes=1
#SBATCH --ntasks=8
#SBATCH --time=00:30:00
#SBATCH --output=ndp-build-%j.log

# Configures and builds the project in build/ (Release: -O3 -DNDEBUG) on a
# compute node, then runs the test suite, including the MPI tests at up to
# eight processes. Every other job uses the binaries this job leaves in build/.
#
# A fresh build directory is made every time, so a cache from another machine
# or another compiler cannot leak in.

. "${SLURM_SUBMIT_DIR:-.}/jobs/common.sh"

if ! command -v cmake >/dev/null 2>&1; then
    echo "cmake not found. Add its module to NDP_MODULES (see CLUSTER.md)."
    exit 1
fi

rm -rf build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNDP_ENABLE_MPI=ON
cmake --build build --parallel "${SLURM_NTASKS:-4}"

for binary in Maxima_method brute_force large_benchmark worst_case_benchmark \
    antichain_dataset MPI_Ringmethod MPI_FanInOut MPI_Marrygomethod \
    MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation; do
    if [ ! -x "build/$binary" ]; then
        echo "build/$binary was not built; is MPI found by CMake? See the configure output above."
        exit 1
    fi
done

(cd build && ctest --output-on-failure)

ndp_record_node
echo "build finished"
