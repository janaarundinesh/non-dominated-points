// Marry-go-round method for the maxima problem.
//
// Every process computes the maxima of its share of the data and splits them
// into two halves. The 2P halves then rotate through the processes as in a
// round-robin tournament (circle method): rank 0 keeps its first half fixed,
// and in each of the 2P - 2 rounds every process cross-filters the two halves
// it currently holds. Every pair of halves meets exactly once, so a point that
// survives every meeting is a maximum of the whole set.
//
// Points, the dominance test and the local brute force are the core library's,
// the same code the sequential baseline uses, so a comparison between the two
// measures the decomposition rather than a different data layout.
//
// Usage: MPI_Marrygomethod <dataset_file>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <mpi.h>

#include "brute_force_maxima.hpp"
#include "dataset.hpp"
#include "dominance.hpp"
#include "mpi_benchmark.hpp"
#include "mpi_items.hpp"
#include "point_set.hpp"

namespace {

// Summary file consumed by plots/fig_mpi_dnc.py, one row per run; the
// plotting script takes the median over repetitions.
const char* const kSummaryFile = "../results/mpi_marry_go_round_benchmark.csv";

// Detailed breakdown, one row per run, for plots/fig_comparison.py and plots/fig_cluster.py.
const char* const kTimingFile = "../results/mpi_marry_go_round_timing.csv";

const char* const kTimingHeader =
    "dimensions,num_points,num_processes,total_s,scatter_s,local_s,"
    "crossfilter_s,communication_s,max_communication_s,barrier_s,gather_s,"
    "other_s,load_s,bytes_exchanged,maxima,local_imbalance";

// Removes the points of each half that a point of the other half dominates.
void CrossFilter(std::vector<Item>& first, std::vector<Item>& second, size_t d)
{
    std::vector<bool> remove_first(first.size(), false);
    std::vector<bool> remove_second(second.size(), false);

    for (size_t i = 0; i < first.size(); ++i)
    {
        for (size_t j = 0; j < second.size(); ++j)
        {
            if (Dominates(first[i], second[j], d))
            {
                remove_second[j] = true;
            }
            else if (Dominates(second[j], first[i], d))
            {
                remove_first[i] = true;
            }
        }
    }

    auto keep = [](std::vector<Item>& points, const std::vector<bool>& remove)
    {
        size_t write = 0;

        for (size_t i = 0; i < points.size(); ++i)
        {
            if (remove[i])
            {
                continue;
            }

            if (write != i)
            {
                points[write] = std::move(points[i]);
            }

            ++write;
        }

        points.resize(write);
    };

    keep(first, remove_first);
    keep(second, remove_second);
}

// Sends `outgoing` to `destination` and receives the matching message from
// `source`, count first and points second. Either partner may be
// MPI_PROC_NULL, in which case that direction carries nothing.
std::vector<Item> Exchange(
    const std::vector<Item>& outgoing,
    int destination,
    int source,
    int tag,
    size_t dimensions,
    uint64_t& bytes)
{
    uint64_t send_points = outgoing.size();
    uint64_t receive_points = 0;

    MPI_Sendrecv(
        &send_points, 1, MPI_UINT64_T, destination, tag,
        &receive_points, 1, MPI_UINT64_T, source, tag,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    const std::vector<double> send_data = FlattenItems(outgoing, dimensions);
    std::vector<double> receive_data(receive_points * dimensions);

    MPI_Sendrecv(
        send_data.data(), static_cast<int>(send_data.size()), MPI_DOUBLE,
        destination, tag + 1,
        receive_data.data(), static_cast<int>(receive_data.size()), MPI_DOUBLE,
        source, tag + 1,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE);

    if (destination != MPI_PROC_NULL)
    {
        bytes += sizeof(uint64_t) + send_data.size() * sizeof(double);
    }

    if (source != MPI_PROC_NULL)
    {
        bytes += sizeof(uint64_t) + receive_data.size() * sizeof(double);
    }

    return UnflattenItems(receive_data, receive_points, dimensions);
}

void WriteTimingRow(
    uint64_t dimensions,
    uint64_t num_points,
    int processes,
    const PhaseTimes& times,
    double max_communication,
    double load_time,
    uint64_t bytes_exchanged,
    uint64_t maxima,
    double local_imbalance)
{
    const std::string output_file = kTimingFile;

    const bool file_exists = std::ifstream(output_file).good();

    std::ofstream out(output_file, std::ios::app);

    if (!out)
    {
        std::cerr << "Could not open timing file: " << output_file << std::endl;

        return;
    }

    if (!file_exists)
    {
        out << kTimingHeader << '\n';
    }

    out.precision(9);

    out << dimensions << ','
        << num_points << ','
        << processes << ','
        << times.total << ','
        << times.scatter << ','
        << times.local << ','
        << times.cross << ','
        << times.communication << ','
        << max_communication << ','
        << times.barrier << ','
        << times.gather << ','
        << times.Other() << ','
        << load_time << ','
        << bytes_exchanged << ','
        << maxima << ','
        << local_imbalance << '\n';
}

} // namespace

int main(int argc, char** argv)
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int size = 0;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    const size_t world_size = static_cast<size_t>(size);

    uint64_t info[2] = {0, 0};

    std::vector<double> all_data;

    // Reading is outside the measured region, as for the sequential programs,
    // but it is recorded so that a cold file system cannot be mistaken for
    // slow communication.
    double load_time = 0.0;

    if (rank == 0)
    {
        if (argc < 2)
        {
            std::cerr << "Usage: " << argv[0] << " <dataset_file>" << std::endl;

            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        const double load_start = MPI_Wtime();

        // The shared loader rejects a missing file, a truncated file and
        // inconsistent points, instead of scattering zeros.
        const std::optional<PointSet> set = LoadPointSet(argv[1]);

        if (!set)
        {
            // LoadPointSet has already explained the problem on stderr.
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        info[0] = static_cast<uint64_t>(set->dimensions);
        info[1] = static_cast<uint64_t>(set->points.size());

        all_data = FlattenItems(set->points, set->dimensions);

        load_time = MPI_Wtime() - load_start;
    }

    MPI_Bcast(info, 2, MPI_UINT64_T, 0, MPI_COMM_WORLD);

    RequireIntCounts(info[0], info[1], rank);

    const size_t dimensions = static_cast<size_t>(info[0]);
    const size_t num_points = static_cast<size_t>(info[1]);

    // ========================================================
    // Split the data evenly; the first `remainder` ranks get one
    // point more.
    // ========================================================

    const size_t base_points = num_points / world_size;
    const size_t remainder = num_points % world_size;

    const size_t local_points =
        base_points + (static_cast<size_t>(rank) < remainder ? 1 : 0);

    std::vector<int> send_counts(world_size);
    std::vector<int> displacements(world_size);

    size_t current_offset = 0;

    for (size_t p = 0; p < world_size; ++p)
    {
        const size_t points_for_process = base_points + (p < remainder ? 1 : 0);

        // MPI counts and displacements are in doubles, not points.
        send_counts[p] = static_cast<int>(points_for_process * dimensions);
        displacements[p] = static_cast<int>(current_offset * dimensions);

        current_offset += points_for_process;
    }

    std::vector<double> local_data(local_points * dimensions);

    PhaseTimes times;

    MPI_Barrier(MPI_COMM_WORLD);

    const double start_time = MPI_Wtime();

    MPI_Scatterv(
        all_data.data(), send_counts.data(), displacements.data(), MPI_DOUBLE,
        local_data.data(), static_cast<int>(local_data.size()), MPI_DOUBLE,
        0, MPI_COMM_WORLD);

    times.scatter = MPI_Wtime() - start_time;

    // ========================================================
    // Local maxima, split into the two halves this rank starts
    // the tournament with.
    // ========================================================

    const double local_start = MPI_Wtime();

    std::vector<Item> local_maxima = BruteForceMaxima(
        UnflattenItems(local_data, local_points, dimensions), dimensions);

    times.local = MPI_Wtime() - local_start;

    const size_t first_half_points = local_maxima.size() / 2;

    std::vector<Item> first_half(
        std::make_move_iterator(local_maxima.begin()),
        std::make_move_iterator(local_maxima.begin() +
                                static_cast<std::ptrdiff_t>(first_half_points)));

    std::vector<Item> second_half(
        std::make_move_iterator(local_maxima.begin() +
                                static_cast<std::ptrdiff_t>(first_half_points)),
        std::make_move_iterator(local_maxima.end()));

    // ========================================================
    // Marry-go-round rotation. With one process there are no
    // rounds: the local maxima are already the answer.
    // ========================================================

    uint64_t bytes_exchanged = 0;

    for (int round = 2; round <= 2 * size - 1; ++round)
    {
        const double communication_start = MPI_Wtime();

        // Upwards: rank 0 sends its second half to rank 1, every other rank
        // sends its first half to the next rank.
        const int up_to = (rank < size - 1) ? rank + 1 : MPI_PROC_NULL;
        const int up_from = (rank > 0) ? rank - 1 : MPI_PROC_NULL;

        std::vector<Item> incoming_first = Exchange(
            rank == 0 ? second_half : first_half,
            up_to, up_from, 0, dimensions, bytes_exchanged);

        // Downwards: every rank sends its second half to the previous rank.
        const int down_to = (rank > 0) ? rank - 1 : MPI_PROC_NULL;
        const int down_from = (rank < size - 1) ? rank + 1 : MPI_PROC_NULL;

        std::vector<Item> incoming_second = Exchange(
            second_half, down_to, down_from, 2, dimensions, bytes_exchanged);

        times.communication += MPI_Wtime() - communication_start;

        // The last rank turns the circle around: its old first half becomes
        // its second half. Rank 0 keeps its first half fixed.
        if (rank == size - 1)
        {
            incoming_second = std::move(first_half);
        }

        if (rank != 0)
        {
            first_half = std::move(incoming_first);
        }

        second_half = std::move(incoming_second);

        const double cross_start = MPI_Wtime();

        CrossFilter(first_half, second_half, dimensions);

        times.cross += MPI_Wtime() - cross_start;

        const double barrier_start = MPI_Wtime();

        MPI_Barrier(MPI_COMM_WORLD);

        times.barrier += MPI_Wtime() - barrier_start;
    }

    // ========================================================
    // Gather the surviving points on rank 0.
    // ========================================================

    const double gather_start = MPI_Wtime();

    std::vector<Item> local_result = std::move(first_half);

    local_result.insert(
        local_result.end(),
        std::make_move_iterator(second_half.begin()),
        std::make_move_iterator(second_half.end()));

    const std::vector<double> local_flat = FlattenItems(local_result, dimensions);

    const uint64_t local_result_points = local_result.size();

    std::vector<uint64_t> result_points(world_size);

    MPI_Gather(
        &local_result_points, 1, MPI_UINT64_T,
        result_points.data(), 1, MPI_UINT64_T,
        0, MPI_COMM_WORLD);

    std::vector<int> receive_counts(world_size);
    std::vector<int> receive_displacements(world_size);

    uint64_t total_maxima = 0;

    if (rank == 0)
    {
        for (size_t p = 0; p < world_size; ++p)
        {
            receive_counts[p] = static_cast<int>(result_points[p] * dimensions);
            receive_displacements[p] = static_cast<int>(total_maxima * dimensions);

            total_maxima += result_points[p];
        }
    }

    std::vector<double> final_result(
        rank == 0 ? total_maxima * dimensions : 0);

    MPI_Gatherv(
        local_flat.data(), static_cast<int>(local_flat.size()), MPI_DOUBLE,
        final_result.data(), receive_counts.data(),
        receive_displacements.data(), MPI_DOUBLE,
        0, MPI_COMM_WORLD);

    const double end_time = MPI_Wtime();

    times.gather = end_time - gather_start;
    times.total = end_time - start_time;

    // ========================================================
    // Reporting.
    // ========================================================

    const PhaseTimes critical = CriticalRankTimes(times, rank, size);

    const double imbalance = ImbalanceRatio(times.local, size);

    double max_communication = 0.0;
    double max_load = 0.0;
    uint64_t max_bytes = 0;

    MPI_Reduce(&times.communication, &max_communication, 1, MPI_DOUBLE,
        MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&load_time, &max_load, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&bytes_exchanged, &max_bytes, 1, MPI_UINT64_T, MPI_MAX, 0,
        MPI_COMM_WORLD);

    if (rank == 0)
    {
        AppendSummaryRow(
            kSummaryFile, dimensions, num_points, size, critical.total,
            total_maxima);

        WriteTimingRow(
            dimensions, num_points, size, critical, max_communication,
            max_load, max_bytes, total_maxima, imbalance);

        PrintRunSummary(
            dimensions, num_points, size, critical, imbalance, total_maxima);
    }

    MPI_Finalize();

    return 0;
}
