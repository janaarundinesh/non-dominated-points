// Distributed MAXIMA2, combining the slabs by rotating them between ranks.
//
// Rank 0 sorts the input by the last coordinate and cuts it into 2P slabs.
// Rank r owns slabs r and 2P-1-r and computes the maxima of both with the
// sequential MAXIMA2. The 2P slab results then rotate through the ranks as in
// the marry-go-round program (the circle method of a round-robin tournament):
// rank 0 keeps slab 0 fixed and the other slabs move one place per round, so
// over 2P-1 rounds, the first being the pair a rank starts with, every pair of
// slabs is held by one rank exactly once.
//
// When two slabs meet, only the lower one can lose points. Every point of the
// higher slab is strictly larger on the last coordinate, so it dominates a
// point of the lower slab exactly when it is at least as large on the other
// d-1 coordinates, and no point of the lower slab can dominate it. The meeting
// is therefore one call of the MAXIMA2 merge step, FILTER(lower, higher) on
// d-1 coordinates, and the higher slab is left as it is.
//
// The slabs shrink as they travel, and a point can be dropped against a slab
// that has itself lost points. That is still exact: a slab maximum that is not
// a maximum of the input is dominated by some maximum of the input, which lies
// in a higher slab, is never removed, and meets the point's slab in some round.
// Slab boundaries never cut a group of points with the same last coordinate,
// so the strict order between slabs holds with ties.
//
// Usage: MPI_DnC_Rotation <dataset_file> [--verify]
//
// The measured region starts at a barrier once rank 0 has read the file and
// ends when rank 0 holds the result; it includes the sort. A barrier before
// the rotation separates waiting for the slowest local computation from the
// transfer. Each round's exchange also waits for the neighbours to finish
// their filter, and that wait is booked as communication. Results go to
// ../results/mpi_dnc_rotation_benchmark.csv and
// ../results/mpi_dnc_rotation_timing.csv. With --verify, rank 0 compares the
// result with a sequential computation after the measurement.

#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

#include <mpi.h>

#include "MPI_DnC_Common.hpp"
#include "sorting.hpp"

namespace {

// The maxima of one slab that a rank currently holds, with the slab's index.
struct HeldSlab {
    uint64_t slab = 0;
    std::vector<Item> points;
};

// The two slabs of a rank, lower one first.
void SlabsOf(size_t rank, size_t processes, size_t slabs[2])
{
    slabs[0] = rank;
    slabs[1] = 2 * processes - 1 - rank;
}

std::vector<int> Displacements(const std::vector<int>& counts)
{
    std::vector<int> displacements(counts.size(), 0);

    for (size_t i = 1; i < counts.size(); ++i)
    {
        displacements[i] = displacements[i - 1] + counts[i - 1];
    }

    return displacements;
}

// Filters the lower of the two slabs against the higher one.
void Meet(HeldSlab& a, HeldSlab& b, size_t dimensions)
{
    if (a.slab < b.slab)
    {
        FilterAgainstHigher(a.points, b.points, dimensions);
    }
    else
    {
        FilterAgainstHigher(b.points, a.points, dimensions);
    }
}

// Sends `outgoing` to `destination` and receives a slab from `source`, the
// slab index and size first and the points second. Either partner may be
// MPI_PROC_NULL; the result is then an empty slab.
HeldSlab Exchange(
    const HeldSlab& outgoing,
    int destination,
    int source,
    int tag,
    size_t dimensions,
    uint64_t& received_points)
{
    uint64_t send_header[2] = {outgoing.slab, outgoing.points.size()};
    uint64_t receive_header[2] = {0, 0};

    MPI_Sendrecv(
        send_header, 2, MPI_UINT64_T, destination, tag,
        receive_header, 2, MPI_UINT64_T, source, tag,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    const std::vector<double> send_data =
        FlattenItems(outgoing.points, dimensions);
    std::vector<double> receive_data(
        static_cast<size_t>(receive_header[1]) * dimensions);

    MPI_Sendrecv(
        send_data.data(), static_cast<int>(send_data.size()), MPI_DOUBLE,
        destination, tag + 1,
        receive_data.data(), static_cast<int>(receive_data.size()), MPI_DOUBLE,
        source, tag + 1,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    received_points += receive_header[1];

    HeldSlab incoming;
    incoming.slab = receive_header[0];
    incoming.points = UnflattenItems(
        receive_data, static_cast<size_t>(receive_header[1]), dimensions);

    return incoming;
}

} // namespace

int main(int argc, char** argv)
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int world = 0;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &world);

    const size_t processes = static_cast<size_t>(world);
    const size_t me = static_cast<size_t>(rank);
    const size_t slab_count = 2 * processes;

    RunOptions options;
    uint64_t dimensions_value = 0;
    uint64_t num_points = 0;

    std::optional<PointSet> input =
        LoadOnRoot(rank, argc, argv, options, dimensions_value, num_points);

    const size_t d = static_cast<size_t>(dimensions_value);

    PhaseTimes times;
    RunVolume volume;

    MPI_Barrier(MPI_COMM_WORLD);

    const double start_time = MPI_Wtime();

    // Rank 0 lays the points out rank by rank, each rank's two slabs in a row.
    std::vector<double> send_buffer;
    std::vector<int> slab_sizes(slab_count, 0); // in points, by rank then slab
    std::vector<int> send_counts(processes, 0); // in values

    if (rank == 0)
    {
        const double sort_start = MPI_Wtime();

        std::vector<Item> sorted = input->points;

        SortByLastCoordinate(sorted);

        const std::vector<size_t> bounds = SlabBoundaries(sorted, slab_count, d);

        times.sort = MPI_Wtime() - sort_start;

        send_buffer.reserve(sorted.size() * d);

        for (size_t p = 0; p < processes; ++p)
        {
            size_t slabs[2];
            SlabsOf(p, processes, slabs);

            for (size_t j = 0; j < 2; ++j)
            {
                const size_t first = bounds[slabs[j]];
                const size_t last = bounds[slabs[j] + 1];

                for (size_t i = first; i < last; ++i)
                {
                    send_buffer.insert(
                        send_buffer.end(), sorted[i].coords.begin(),
                        sorted[i].coords.end());
                }

                slab_sizes[2 * p + j] = static_cast<int>(last - first);
            }

            send_counts[p] =
                (slab_sizes[2 * p] + slab_sizes[2 * p + 1]) * static_cast<int>(d);
        }
    }

    const double scatter_start = MPI_Wtime();
    const double prepare = scatter_start - start_time;

    int my_sizes[2] = {0, 0};

    MPI_Scatter(
        slab_sizes.data(), 2, MPI_INT, my_sizes, 2, MPI_INT, 0, MPI_COMM_WORLD);

    const int my_values = (my_sizes[0] + my_sizes[1]) * static_cast<int>(d);

    std::vector<double> slab_data(static_cast<size_t>(my_values));

    const std::vector<int> send_displacements = Displacements(send_counts);

    MPI_Scatterv(
        send_buffer.data(), send_counts.data(), send_displacements.data(),
        MPI_DOUBLE, slab_data.data(), my_values, MPI_DOUBLE, 0,
        MPI_COMM_WORLD);

    times.scatter = MPI_Wtime() - scatter_start;

    std::vector<Item> points =
        UnflattenItems(slab_data, slab_data.size() / d, d);

    const size_t lower_size = static_cast<size_t>(my_sizes[0]);

    std::vector<Item> lower_points(
        std::make_move_iterator(points.begin()),
        std::make_move_iterator(points.begin() + static_cast<long>(lower_size)));
    std::vector<Item> upper_points(
        std::make_move_iterator(points.begin() + static_cast<long>(lower_size)),
        std::make_move_iterator(points.end()));

    size_t mine[2];
    SlabsOf(me, processes, mine);

    const double local_start = MPI_Wtime();

    HeldSlab first{mine[0], SlabMaxima(std::move(lower_points), d)};
    HeldSlab second{mine[1], SlabMaxima(std::move(upper_points), d)};

    times.local = MPI_Wtime() - local_start;

    volume.local_maxima = first.points.size() + second.points.size();

    // Waiting for the slowest local computation, kept apart from the transfer.
    const double barrier_start = MPI_Wtime();

    MPI_Barrier(MPI_COMM_WORLD);

    times.barrier = MPI_Wtime() - barrier_start;

    // The first meeting is the pair this rank starts with.
    double filter_start = MPI_Wtime();

    Meet(first, second, d);

    times.cross += MPI_Wtime() - filter_start;

    const int up_to = (rank < world - 1) ? rank + 1 : MPI_PROC_NULL;
    const int up_from = (rank > 0) ? rank - 1 : MPI_PROC_NULL;
    const int down_to = (rank > 0) ? rank - 1 : MPI_PROC_NULL;
    const int down_from = (rank < world - 1) ? rank + 1 : MPI_PROC_NULL;

    for (int round = 1; round < 2 * world - 1; ++round)
    {
        const double communication_start = MPI_Wtime();

        // Upwards: rank 0 passes its second slab to rank 1, every other rank
        // passes its first slab to the next rank.
        HeldSlab incoming_first = Exchange(
            rank == 0 ? second : first, up_to, up_from, 0, d,
            volume.exchanged_points);

        // Downwards: every rank passes its second slab to the previous rank.
        HeldSlab incoming_second = Exchange(
            second, down_to, down_from, 2, d, volume.exchanged_points);

        times.communication += MPI_Wtime() - communication_start;

        // The last rank turns the circle around: its first slab becomes its
        // second. Rank 0 keeps slab 0 as its first slab throughout.
        if (rank == world - 1)
        {
            incoming_second = std::move(first);
        }

        if (rank != 0)
        {
            first = std::move(incoming_first);
        }

        second = std::move(incoming_second);

        filter_start = MPI_Wtime();

        Meet(first, second, d);

        times.cross += MPI_Wtime() - filter_start;
    }

    // Rank 0 collects the survivors.
    std::vector<double> survivors = FlattenItems(first.points, d);
    {
        const std::vector<double> upper = FlattenItems(second.points, d);
        survivors.insert(survivors.end(), upper.begin(), upper.end());
    }

    const double gather_start = MPI_Wtime();

    const int my_survivors = static_cast<int>(survivors.size());
    std::vector<int> survivor_counts(processes, 0);

    MPI_Gather(
        &my_survivors, 1, MPI_INT, survivor_counts.data(), 1, MPI_INT, 0,
        MPI_COMM_WORLD);

    const std::vector<int> survivor_displacements =
        Displacements(survivor_counts);

    std::vector<double> result_data;

    if (rank == 0)
    {
        result_data.resize(static_cast<size_t>(
            survivor_displacements.back() + survivor_counts.back()));
    }

    MPI_Gatherv(
        survivors.data(), my_survivors, MPI_DOUBLE, result_data.data(),
        survivor_counts.data(), survivor_displacements.data(), MPI_DOUBLE, 0,
        MPI_COMM_WORLD);

    times.gather = MPI_Wtime() - gather_start;

    std::vector<Item> result;

    if (rank == 0)
    {
        result = UnflattenItems(result_data, result_data.size() / d, d);
    }

    times.total = MPI_Wtime() - start_time;

    ChargeRootPreparation(times, prepare, rank);

    const PhaseTimes critical = CriticalRankTimes(times, rank, world);
    const double imbalance = ImbalanceRatio(times.local, world);
    const double filter_imbalance = ImbalanceRatio(times.cross, world);
    const RunVolume total_volume = SumOverRanks(volume);

    int exit_code = 0;

    if (rank == 0)
    {
        exit_code = ReportRun(
            "mpi_dnc_rotation", options, input, result, dimensions_value,
            num_points, world, critical, imbalance, filter_imbalance,
            total_volume);

    }

    MPI_Finalize();

    return exit_code;
}
