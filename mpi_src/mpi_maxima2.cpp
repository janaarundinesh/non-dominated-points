// Distributed MAXIMA2: the divide-and-conquer maxima recursion spread over MPI
// ranks.
//
// The serial algorithm sorts by the last coordinate, splits at the median and
// merges the halves with FILTER, which is allowed to compare d-1 coordinates
// because every last coordinate of the left half is at or below every one of the
// right half. The distributed version keeps exactly that argument: rank 0 sorts
// the input, every rank takes a contiguous slice of the sorted order, computes
// the maxima of its slice, and neighbouring groups of slices are merged pairwise
// up a tree. A merge only ever joins neighbouring groups, so the threshold
// condition holds at every level and each merge still needs only d-1
// coordinates.
//
// Slices are cut at tie boundaries, so two points with the same last coordinate
// never land in different slices. Without that rule the threshold argument would
// break on ties: a point tying on the split coordinate but worse on the others
// would be filtered out although nothing dominates it.
//
// The sort is still done by a single rank; the recursion, the pruning and the
// merges are distributed. That limit is deliberate and shows up in the timings.
//
// Usage: MPI_Maxima2 <dataset_file>

#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

#include <mpi.h>

#include "dataset.hpp"
#include "filter.hpp"
#include "item.hpp"
#include "maxima2.hpp"
#include "mpi_items.hpp"
#include "point_set.hpp"
#include "sorting.hpp"

namespace {

// Merges the maxima of two neighbouring groups, `left` first. Every last
// coordinate of `left` is strictly below every last coordinate of `right`, so
// this is the recursion's FILTER step with the split coordinate dropped.
void MergeOrdered(std::vector<Item>& left, std::vector<Item>& right, size_t d)
{
    if (right.empty())
    {
        return;
    }

    if (left.empty() || d == 1)
    {
        // An empty group has no candidates to filter, and in one dimension the
        // larger coordinate wins outright, so `left` cannot contribute.
        left = std::move(right);
        right.clear();
        return;
    }

    const size_t survivors =
        FILTER(left.data(), left.size(), right.data(), right.size(), d - 1);

    left.resize(survivors);

    // FILTER reorders `right` but never drops from it, so all of it survives.
    left.insert(left.end(), right.begin(), right.end());
    right.clear();
}

// Contiguous slices of the sorted input, cut at tie boundaries. Each slice is
// grown forward until the boundary sits between two different last coordinates.
std::vector<size_t> SliceBoundaries(
    const std::vector<Item>& points,
    size_t world,
    size_t d)
{
    const size_t count = points.size();

    std::vector<size_t> start(world + 1, 0);

    for (size_t p = 0; p < world; ++p)
    {
        size_t end = (p + 1 == world) ? count : (count * (p + 1)) / world;

        if (end < start[p])
        {
            end = start[p];
        }

        while (end > 0 && end < count &&
               points[end - 1].coords[d - 1] == points[end].coords[d - 1])
        {
            ++end;
        }

        start[p + 1] = end;
    }

    return start;
}

} // namespace

int main(int argc, char** argv)
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int world = 0;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &world);

    const size_t world_size = static_cast<size_t>(world);

    uint64_t header[2] = {0, 0};

    std::vector<double> all_data;    // rank 0 only
    std::vector<int> send_counts;    // rank 0 only
    std::vector<int> displacements;  // rank 0 only

    double load_time = 0.0;

    if (rank == 0)
    {
        if (argc < 2)
        {
            std::cerr << "Usage: " << argv[0] << " <dataset_file>" << std::endl;

            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        const double load_start = MPI_Wtime();

        std::optional<PointSet> loaded = LoadPointSet(argv[1]);

        load_time = MPI_Wtime() - load_start;

        if (!loaded)
        {
            // LoadPointSet has already explained the problem on stderr.
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        PointSet& set = *loaded;

        header[0] = static_cast<uint64_t>(set.dimensions);
        header[1] = static_cast<uint64_t>(set.points.size());

        // The order the recursion relies on: everything below a boundary is at
        // or below everything above it.
        SortByLastCoordinate(set.points);

        const std::vector<size_t> boundaries =
            SliceBoundaries(set.points, world_size, set.dimensions);

        send_counts.resize(world_size);
        displacements.resize(world_size);

        for (size_t p = 0; p < world_size; ++p)
        {
            send_counts[p] = static_cast<int>(
                (boundaries[p + 1] - boundaries[p]) * set.dimensions);

            displacements[p] = static_cast<int>(
                boundaries[p] * set.dimensions);
        }

        all_data = FlattenItems(set.points, set.dimensions);
    }

    MPI_Bcast(header, 2, MPI_UINT64_T, 0, MPI_COMM_WORLD);

    const size_t dimensions = static_cast<size_t>(header[0]);
    const size_t num_points = static_cast<size_t>(header[1]);

    if (dimensions == 0)
    {
        if (rank == 0)
        {
            std::cerr << "Dataset has no dimensions." << std::endl;
        }

        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // Every rank needs its own share before the scatter, so the counts travel
    // with the header rather than being derived locally.
    if (rank != 0)
    {
        send_counts.assign(world_size, 0);
        displacements.assign(world_size, 0);
    }

    MPI_Bcast(send_counts.data(), world, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(displacements.data(), world, MPI_INT, 0, MPI_COMM_WORLD);

    const size_t local_values =
        static_cast<size_t>(send_counts[static_cast<size_t>(rank)]);

    const size_t local_count = local_values / dimensions;

    std::vector<double> local_data(local_values);

    MPI_Barrier(MPI_COMM_WORLD);

    const double start_time = MPI_Wtime();

    MPI_Scatterv(
        all_data.data(),
        send_counts.data(),
        displacements.data(),
        MPI_DOUBLE,

        local_data.data(),
        static_cast<int>(local_values),
        MPI_DOUBLE,

        0,
        MPI_COMM_WORLD
    );

    MPI_Barrier(MPI_COMM_WORLD);

    const double scatter_time = MPI_Wtime() - start_time;

    // The scatter buffer is dead once every rank has its slice.
    all_data.clear();
    all_data.shrink_to_fit();

    // ========================================================
    // Local step: the maxima of this rank's slice. The slice is
    // already sorted by the last coordinate, which MAXIMA2
    // would otherwise have to do itself.
    // ========================================================

    PointSet local_set;

    local_set.dimensions = dimensions;
    local_set.points = UnflattenItems(local_data, local_count, dimensions);

    local_data.clear();
    local_data.shrink_to_fit();

    const double local_start = MPI_Wtime();

    std::vector<Item> maxima = MAXIMA2(local_set);

    const double local_time = MPI_Wtime() - local_start;

    local_set.points.clear();

    // ========================================================
    // Merge step: neighbouring groups of slices are merged pairwise,
    // halving the number of groups per round. Only group leaders and
    // their right-hand neighbours take part; everyone else has already
    // handed its maxima over and waits.
    // ========================================================

    double cross_time = 0.0;
    double communication_time = 0.0;
    double barrier_time = 0.0;

    for (size_t stride = 1; stride < world_size; stride *= 2)
    {
        const size_t block = static_cast<size_t>(rank) / stride;

        const bool holds_left_group = (block % 2 == 0) &&
            (static_cast<size_t>(rank) % stride == 0);

        const bool holds_right_group = (block % 2 == 1) &&
            (static_cast<size_t>(rank) % stride == 0);

        if (holds_left_group)
        {
            const size_t partner = static_cast<size_t>(rank) + stride;

            if (partner < world_size)
            {
                int incoming_points = 0;

                const double receive_start = MPI_Wtime();

                MPI_Recv(
                    &incoming_points, 1, MPI_INT, static_cast<int>(partner), 0,
                    MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                std::vector<double> incoming(
                    static_cast<size_t>(incoming_points) * dimensions);

                MPI_Recv(
                    incoming.data(),
                    static_cast<int>(incoming.size()),
                    MPI_DOUBLE, static_cast<int>(partner), 1,
                    MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                communication_time += MPI_Wtime() - receive_start;

                std::vector<Item> right = UnflattenItems(
                    incoming, static_cast<size_t>(incoming_points), dimensions);

                const double cross_start = MPI_Wtime();

                MergeOrdered(maxima, right, dimensions);

                cross_time += MPI_Wtime() - cross_start;
            }
        }
        else if (holds_right_group)
        {
            const int outgoing_points = static_cast<int>(maxima.size());
            const std::vector<double> outgoing =
                FlattenItems(maxima, dimensions);

            const double send_start = MPI_Wtime();

            MPI_Send(
                &outgoing_points, 1, MPI_INT,
                static_cast<int>(static_cast<size_t>(rank) - stride), 0,
                MPI_COMM_WORLD);

            MPI_Send(
                outgoing.data(),
                static_cast<int>(outgoing.size()),
                MPI_DOUBLE,
                static_cast<int>(static_cast<size_t>(rank) - stride), 1,
                MPI_COMM_WORLD);

            communication_time += MPI_Wtime() - send_start;

            // This rank's group now belongs to the leader.
            maxima.clear();
        }

        const double barrier_start = MPI_Wtime();

        MPI_Barrier(MPI_COMM_WORLD);

        barrier_time += MPI_Wtime() - barrier_start;
    }

    const double elapsed_time = MPI_Wtime() - start_time;

    // ========================================================
    // Reporting. Rank 0 holds the maxima of the whole set.
    // ========================================================

    const size_t total_maxima = maxima.size();

    double max_total = 0.0;
    double local_sum = 0.0;
    double max_local = 0.0;

    MPI_Reduce(&elapsed_time, &max_total, 1, MPI_DOUBLE, MPI_MAX, 0,
        MPI_COMM_WORLD);

    MPI_Reduce(&local_time, &local_sum, 1, MPI_DOUBLE, MPI_SUM, 0,
        MPI_COMM_WORLD);

    MPI_Reduce(&local_time, &max_local, 1, MPI_DOUBLE, MPI_MAX, 0,
        MPI_COMM_WORLD);

    // The breakdown is reported for the rank that determined the wall time, so
    // its components add up to the total. Taking the maximum of each component
    // separately would let the parts exceed the whole.
    const int not_critical = world;
    const int candidate = (elapsed_time >= max_total) ? rank : not_critical;

    int critical_rank = 0;

    MPI_Allreduce(&candidate, &critical_rank, 1, MPI_INT, MPI_MIN,
        MPI_COMM_WORLD);

    double critical[6] = {
        elapsed_time,
        local_time,
        cross_time,
        communication_time,
        barrier_time,
        scatter_time
    };

    MPI_Bcast(critical, 6, MPI_DOUBLE, critical_rank, MPI_COMM_WORLD);

    if (rank == 0)
    {
        const double local_mean = local_sum / static_cast<double>(world);

        const double imbalance =
            local_mean > 0.0 ? max_local / local_mean : 1.0;

        std::cout << "\nNumber of processes: " << world << std::endl;

        std::cout << "\nInitial number of points: " << num_points << std::endl;

        std::cout << "\nFinal maxima: " << total_maxima << std::endl;

        // Same field names as the other MPI programs, so one script can parse
        // every implementation. There is no gather phase: the tree hands the
        // answer to rank 0 as it goes.
        std::cout << "d=" << dimensions
                  << " N=" << num_points
                  << " P=" << world
                  << " total=" << max_total
                  << " local=" << critical[1]
                  << " cross=" << critical[2]
                  << " comm=" << critical[3]
                  << " barrier=" << critical[4]
                  << " scatter=" << critical[5]
                  << " gather=" << 0.0
                  << " imbalance=" << imbalance
                  << " maxima=" << total_maxima
                  << " load=" << load_time
                  << std::endl;
    }

    MPI_Finalize();

    return 0;
}
