// Distributed MAXIMA2, combining the slabs with a pairwise merge tree.
//
// Rank 0 sorts the input by the last coordinate and gives rank r the r-th of
// P slabs. Every rank computes the maxima of its slab with the sequential
// MAXIMA2. The slab results are then merged in log2(P) levels: at level s, a
// rank r that is a multiple of 2s holds the maxima of slabs [r, r + s) and
// receives those of slabs [r + s, r + 2s) from rank r + s. The received points
// lie in higher slabs, so they all survive, and the rank's own points only have
// to be filtered against them on d-1 coordinates: the merge step of MAXIMA2,
// done by the library's FILTER. After the last level rank 0 holds the result.
//
// Usage: MPI_DnC_Tree <dataset_file> [--verify]
//
// The measured region starts at a barrier once rank 0 has read the file and
// ends when rank 0 holds the result; it includes the sort. Every rank waits for
// its partner inside the receive, so that wait is booked as communication.
// Results go to ../results/mpi_dnc_tree_benchmark.csv and
// ../results/mpi_dnc_tree_timing.csv. With --verify, rank 0 compares the
// result with a sequential computation after the measurement.

#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

#include <mpi.h>

#include "MPI_DnC_Common.hpp"
#include "sorting.hpp"

int main(int argc, char** argv)
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int world = 0;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &world);

    const size_t processes = static_cast<size_t>(world);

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

    // Rank 0 sorts a copy, so that --verify can still use the input as read.
    std::vector<double> send_buffer;
    std::vector<int> send_counts(processes, 0);
    std::vector<int> displacements(processes, 0);

    if (rank == 0)
    {
        const double sort_start = MPI_Wtime();

        std::vector<Item> sorted = input->points;

        SortByLastCoordinate(sorted);

        const std::vector<size_t> bounds = SlabBoundaries(sorted, processes, d);

        times.sort = MPI_Wtime() - sort_start;

        send_buffer = FlattenItems(sorted, d);

        for (size_t p = 0; p < processes; ++p)
        {
            send_counts[p] = static_cast<int>((bounds[p + 1] - bounds[p]) * d);
            displacements[p] = static_cast<int>(bounds[p] * d);
        }
    }

    // Slab sizes first, then the points.
    const double scatter_start = MPI_Wtime();

    int my_values = 0;

    MPI_Scatter(
        send_counts.data(), 1, MPI_INT, &my_values, 1, MPI_INT, 0,
        MPI_COMM_WORLD);

    std::vector<double> slab_data(static_cast<size_t>(my_values));

    MPI_Scatterv(
        send_buffer.data(), send_counts.data(), displacements.data(),
        MPI_DOUBLE, slab_data.data(), my_values, MPI_DOUBLE, 0,
        MPI_COMM_WORLD);

    times.scatter = MPI_Wtime() - scatter_start;

    std::vector<Item> current =
        UnflattenItems(slab_data, slab_data.size() / d, d);

    const double local_start = MPI_Wtime();

    current = SlabMaxima(std::move(current), d);

    times.local = MPI_Wtime() - local_start;

    volume.local_maxima = current.size();

    for (int step = 1; step < world; step *= 2)
    {
        if (rank % (2 * step) != 0)
        {
            // Hand the maxima of this rank's slabs to the rank below and stop.
            const std::vector<double> outgoing = FlattenItems(current, d);
            const uint64_t count = current.size();

            const double send_start = MPI_Wtime();

            MPI_Send(&count, 1, MPI_UINT64_T, rank - step, 0, MPI_COMM_WORLD);
            MPI_Send(
                outgoing.data(), static_cast<int>(outgoing.size()), MPI_DOUBLE,
                rank - step, 1, MPI_COMM_WORLD);

            times.communication += MPI_Wtime() - send_start;

            current.clear();

            break;
        }

        const int partner = rank + step;

        if (partner >= world)
        {
            continue;
        }

        const double receive_start = MPI_Wtime();

        uint64_t count = 0;

        MPI_Recv(
            &count, 1, MPI_UINT64_T, partner, 0, MPI_COMM_WORLD,
            MPI_STATUS_IGNORE);

        std::vector<double> incoming(static_cast<size_t>(count) * d);

        MPI_Recv(
            incoming.data(), static_cast<int>(incoming.size()), MPI_DOUBLE,
            partner, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        times.communication += MPI_Wtime() - receive_start;

        volume.exchanged_points += count;

        std::vector<Item> higher =
            UnflattenItems(incoming, static_cast<size_t>(count), d);

        const double filter_start = MPI_Wtime();

        FilterAgainstHigher(current, higher, d);

        times.cross += MPI_Wtime() - filter_start;

        current.insert(
            current.end(),
            std::make_move_iterator(higher.begin()),
            std::make_move_iterator(higher.end()));
    }

    times.total = MPI_Wtime() - start_time;

    // Every other rank ends by handing its maxima down the tree, so rank 0 is
    // on the critical path and its own phases make up the wall time. A sender's
    // MPI_Send can return a moment after rank 0 has received the data; picking
    // the slowest rank would then report the sender's phases, which contain no
    // sort and no filter.
    const PhaseTimes& critical = times;
    const double imbalance = ImbalanceRatio(times.local, world);
    const double filter_imbalance = ImbalanceRatio(times.cross, world);
    const RunVolume total_volume = SumOverRanks(volume);

    int exit_code = 0;

    if (rank == 0)
    {
        exit_code = ReportRun(
            "mpi_dnc_tree", options, input, current, dimensions_value,
            num_points, world, critical, imbalance, filter_imbalance,
            total_volume);
    }

    MPI_Finalize();

    return exit_code;
}
