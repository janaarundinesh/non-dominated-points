// Distributed MAXIMA2, combining the slabs in one exchange.
//
// Rank 0 sorts the input by the last coordinate and cuts it into 2P slabs.
// Every rank computes the maxima of its slabs with the sequential MAXIMA2, and
// one MPI_Allgatherv gives every rank the maxima of all slabs. A slab maximum
// is a maximum of the whole input exactly when no maximum of a higher slab
// weakly dominates it on the other d-1 coordinates:
//
//   * a point of a higher slab is strictly larger on the last coordinate, so
//     weak dominance on the rest is dominance;
//   * a point of a lower slab is strictly smaller there and cannot dominate;
//   * if a dominating point is itself not a slab maximum, a maximum of its own
//     slab dominates it, and so dominates the point as well.
//
// So every rank filters its own slab maxima against the maxima of all higher
// slabs with the library's FILTER, independently of the others, and rank 0
// gathers the survivors.
//
// The lowest slab is filtered against everything above it and the highest
// against nothing. To even that out, rank r owns two slabs, r and 2P-1-r: one
// low slab with much above it and one high slab with little above it.
//
// Usage: MPI_DnC_AllGather <dataset_file> [--verify]
//
// The measured region starts at a barrier once rank 0 has read the file and
// ends when rank 0 holds the result; it includes the sort. A barrier before
// the exchange separates waiting for the slowest local computation from the
// transfer itself. Results go to
// ../results/mpi_dnc_allgather_benchmark.csv and
// ../results/mpi_dnc_allgather_timing.csv. With --verify, rank 0 compares the
// result with a sequential computation after the measurement.

#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

#include <mpi.h>

#include "MPI_DnC_Common.hpp"
#include "sorting.hpp"

namespace {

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

    const double local_start = MPI_Wtime();

    std::vector<Item> own[2] = {
        SlabMaxima(std::move(lower_points), d),
        SlabMaxima(std::move(upper_points), d),
    };

    times.local = MPI_Wtime() - local_start;

    volume.local_maxima = own[0].size() + own[1].size();

    // Waiting for the slowest local computation, kept apart from the transfer.
    const double barrier_start = MPI_Wtime();

    MPI_Barrier(MPI_COMM_WORLD);

    times.barrier = MPI_Wtime() - barrier_start;

    const std::vector<double> outgoing = [&]()
    {
        std::vector<double> data = FlattenItems(own[0], d);
        const std::vector<double> upper = FlattenItems(own[1], d);

        data.insert(data.end(), upper.begin(), upper.end());

        return data;
    }();

    const double exchange_start = MPI_Wtime();

    int my_maxima[2] = {
        static_cast<int>(own[0].size()), static_cast<int>(own[1].size())};
    std::vector<int> maxima_sizes(slab_count, 0); // by rank then slab

    MPI_Allgather(
        my_maxima, 2, MPI_INT, maxima_sizes.data(), 2, MPI_INT, MPI_COMM_WORLD);

    std::vector<int> receive_counts(processes, 0);

    for (size_t p = 0; p < processes; ++p)
    {
        receive_counts[p] =
            (maxima_sizes[2 * p] + maxima_sizes[2 * p + 1]) * static_cast<int>(d);
    }

    const std::vector<int> receive_displacements = Displacements(receive_counts);

    std::vector<double> everything(
        static_cast<size_t>(receive_displacements.back() + receive_counts.back()));

    MPI_Allgatherv(
        outgoing.data(), static_cast<int>(outgoing.size()), MPI_DOUBLE,
        everything.data(), receive_counts.data(), receive_displacements.data(),
        MPI_DOUBLE, MPI_COMM_WORLD);

    times.communication = MPI_Wtime() - exchange_start;

    volume.exchanged_points =
        everything.size() / d - own[0].size() - own[1].size();

    // Where each slab's maxima sit in the gathered buffer, in points.
    std::vector<size_t> slab_offset(slab_count, 0);
    std::vector<size_t> slab_maxima(slab_count, 0);

    for (size_t p = 0; p < processes; ++p)
    {
        size_t slabs[2];
        SlabsOf(p, processes, slabs);

        const size_t base = static_cast<size_t>(receive_displacements[p]) / d;

        slab_offset[slabs[0]] = base;
        slab_maxima[slabs[0]] = static_cast<size_t>(maxima_sizes[2 * p]);
        slab_offset[slabs[1]] = base + slab_maxima[slabs[0]];
        slab_maxima[slabs[1]] = static_cast<size_t>(maxima_sizes[2 * p + 1]);
    }

    size_t mine[2];
    SlabsOf(me, processes, mine);

    for (size_t j = 0; j < 2; ++j)
    {
        // The maxima of every slab above this one.
        std::vector<Item> higher;

        for (size_t s = mine[j] + 1; s < slab_count; ++s)
        {
            const size_t first = slab_offset[s];

            for (size_t i = first; i < first + slab_maxima[s]; ++i)
            {
                Item point;
                point.coords.assign(
                    everything.begin() + static_cast<long>(i * d),
                    everything.begin() + static_cast<long>((i + 1) * d));
                higher.push_back(std::move(point));
            }
        }

        const double filter_start = MPI_Wtime();

        FilterAgainstHigher(own[j], higher, d);

        times.cross += MPI_Wtime() - filter_start;
    }

    // Rank 0 collects the survivors.
    std::vector<double> survivors = FlattenItems(own[0], d);
    {
        const std::vector<double> upper = FlattenItems(own[1], d);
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
            "mpi_dnc_allgather", options, input, result, dimensions_value,
            num_points, world, critical, imbalance, filter_imbalance,
            total_volume);
    }

    MPI_Finalize();

    return exit_code;
}
