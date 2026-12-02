#!/bin/bash
# Submits the whole cluster campaign in one go, from the repository root:
#
#   jobs/submit_all.sh
#
# The build job runs first; every measurement job waits for it and starts only
# if the build and its tests succeeded (afterok). The measurement jobs reserve
# their nodes exclusively, so they never share cores with each other, even when
# SLURM runs several of them at once on different nodes.
#
# Pass the names of the jobs to submit to run only some of them, for example
#
#   jobs/submit_all.sh mpi_maxima2 mpi_multi_node
#
# Settings such as NDP_MODULES are taken from the environment of this shell.

set -euo pipefail

if [ ! -f CMakeLists.txt ] || [ ! -f jobs/build.sbatch ]; then
    echo "Run this from the repository root."
    exit 1
fi

JOBS=${*:-"serial mpi_brute_force mpi_maxima2 worst_case_mpi mpi_multi_node"}

for name in $JOBS; do
    if [ ! -f "jobs/$name.sbatch" ]; then
        echo "jobs/$name.sbatch does not exist"
        exit 1
    fi
done

build=$(sbatch --parsable --export=ALL jobs/build.sbatch)
echo "build: job $build"

serial=""

# The serial job and worst_case_mpi both write
# plots/data/worst_case_all_maxima.csv, so the second waits for the first.
for name in serial $JOBS; do
    case " $JOBS " in
        *" $name "*) ;;
        *) continue ;;
    esac

    if [ "$name" = serial ] && [ -n "$serial" ]; then
        continue
    fi

    after="$build"

    if [ "$name" = worst_case_mpi ] && [ -n "$serial" ]; then
        after="$build:$serial"
    fi

    id=$(sbatch --parsable --export=ALL --dependency=afterok:"$after" "jobs/$name.sbatch")
    echo "$name: job $id (starts after job ${after//:/ and })"

    if [ "$name" = serial ]; then
        serial=$id
    fi
done

echo "Follow them with: squeue -u \$USER"
