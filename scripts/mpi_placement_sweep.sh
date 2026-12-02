#!/bin/bash
# One node against several nodes at the same process count.
#
# Every configuration is run twice inside one multi-node allocation:
#
#   packed  ranks fill one node before the next is used, so up to one node's
#           worth of processes the run stays on a single node;
#   spread  ranks are dealt round-robin over all nodes of the allocation, so
#           from two processes on the messages cross the network.
#
# Both placements use the same nodes, binaries and inputs, so their difference
# is the cost of the interconnect. With all slots of all nodes in use the two
# placements are the same run.
#
# Run from the repository root inside the allocation (jobs/mpi_multi_node.sbatch):
#
#   scripts/mpi_placement_sweep.sh results/cluster/<name>
#
# Output, under the given directory, which must not exist yet:
#
#   packed/results/*.csv, spread/results/*.csv   the programs' own CSVs
#   placement.csv     nodes and ranks per node actually used by each run
#   sequential.csv    MAXIMA2 on one core of the first node, same inputs
#   verify.log        the distributed MAXIMA2 checked against the sequential
#                     result at the largest process count
#
# The mapping flags are those of Open MPI; with another MPI library set
# PACKED_FLAGS and SPREAD_FLAGS to its equivalents.

set -euo pipefail

OUT=${1:?usage: mpi_placement_sweep.sh <output directory>}

NP=${NP:-"1 2 4 8 16 32 64 128"}
REPS=${REPS:-3}
DIMS=${DIMS:-"5 10"}
TESTS=${TESTS:-"5 6 7"}
BRUTE_FORCE_TESTS=${BRUTE_FORCE_TESTS:-"5 6"}
PROGRAMS=${PROGRAMS:-"MPI_DnC_Tree MPI_DnC_AllGather MPI_DnC_Rotation MPI_Marrygomethod"}
PACKED_FLAGS=${PACKED_FLAGS-"--map-by core --bind-to core"}
SPREAD_FLAGS=${SPREAD_FLAGS-"--map-by node --bind-to core"}
VERIFY=${VERIFY:-1}

if [ -e "$OUT" ]; then
    echo "$OUT already exists; give every campaign its own directory."
    exit 1
fi

BIN=$(pwd)/build
DATA=$(pwd)/DataSets

for program in $PROGRAMS large_benchmark; do
    if [ ! -x "$BIN/$program" ]; then
        echo "$BIN/$program not found. Build the project first."
        exit 1
    fi
done

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

for placement in packed spread verify; do
    mkdir -p "$OUT/$placement/run" "$OUT/$placement/results"
done

flags_of() {
    if [ "$1" = packed ]; then
        echo "$PACKED_FLAGS"
    else
        echo "$SPREAD_FLAGS"
    fi
}

contains() {
    local item

    for item in $2; do
        if [ "$item" = "$1" ]; then
            return 0
        fi
    done

    return 1
}

largest=0

for np in $NP; do
    if [ "$np" -gt "$largest" ]; then
        largest=$np
    fi
done

# Where the ranks really end up, counted from the host names they report.
echo "placement,num_processes,nodes_used,max_ranks_per_node" > "$OUT/placement.csv"

for placement in packed spread; do
    for np in $NP; do
        # shellcheck disable=SC2046
        counts=$(mpirun $(flags_of "$placement") -np "$np" hostname | sort | uniq -c | awk '{print $1}')
        nodes=$(echo "$counts" | wc -l | tr -d ' ')
        most=$(echo "$counts" | sort -n | tail -1)

        echo "$placement,$np,$nodes,$most" >> "$OUT/placement.csv"
        echo "$placement P=$np: $nodes node(s), at most $most rank(s) per node"
    done
done

if [ "$VERIFY" = 1 ]; then
    for program in $PROGRAMS; do
        case "$program" in
            MPI_DnC_Tree|MPI_DnC_AllGather|MPI_DnC_Rotation) ;;
            *) continue ;;
        esac

        for d in $DIMS; do
            file="$DATA/${d}D_Data/Test5.txt"

            # shellcheck disable=SC2046
            line=$(cd "$OUT/verify/run" && mpirun $(flags_of spread) -np "$largest" "$BIN/$program" "$file" --verify | grep "verified=" || true)

            echo "$program ${d}D Test5 P=$largest: $line" | tee -a "$OUT/verify.log"

            case "$line" in
                *verified=yes*) ;;
                *)
                    echo "$program returned a different result from the sequential MAXIMA2; stopping."
                    exit 1
                    ;;
            esac
        done
    done
fi

for d in $DIMS; do
    for t in $TESTS; do
        "$BIN/large_benchmark" "$OUT/sequential.csv" "$DATA/${d}D_Data/Test${t}.txt" > /dev/null
    done
done

for d in $DIMS; do
    for t in $TESTS; do
        file="$DATA/${d}D_Data/Test${t}.txt"

        for np in $NP; do
            for program in $PROGRAMS; do
                if [ "$program" = MPI_Marrygomethod ] && ! contains "$t" "$BRUTE_FORCE_TESTS"; then
                    continue
                fi

                for placement in packed spread; do
                    if [ "$placement" = spread ] && [ "$np" = 1 ]; then
                        continue
                    fi

                    for rep in $(seq 1 "$REPS"); do
                        # shellcheck disable=SC2046
                        (cd "$OUT/$placement/run" && mpirun $(flags_of "$placement") -np "$np" "$BIN/$program" "$file" > /dev/null)
                    done
                done
            done

            echo "$(date +%H:%M:%S) ${d}D Test$t P=$np done"
        done
    done
done

rm -rf "$OUT/packed/run" "$OUT/spread/run" "$OUT/verify/run"
