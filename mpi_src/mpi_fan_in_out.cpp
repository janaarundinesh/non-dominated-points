// Fan-out / fan-in method for the maxima problem.
//
// Rank 0 scatters the data, every process computes the maxima of its share, and
// the partial results are combined up a reduction tree.
//
// Usage: MPI_FanInOut <dataset_file>
//
// Prints one summary line in the common format of the MPI programs and appends
// the run to ../results/mpi_fan_in_out_benchmark.csv. The tree delivers the
// result to rank 0, so there is no separate gather phase: the measured region
// ends when rank 0 has merged its last partner's maxima.

#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

#include <mpi.h>

#include "brute_force_maxima.hpp"
#include "dataset.hpp"
#include "dominance.hpp"
#include "mpi_benchmark.hpp"
#include "mpi_items.hpp"
#include "point_set.hpp"

namespace {

const char* const kSummaryFile = "../results/mpi_fan_in_out_benchmark.csv";

// Both inputs are individually non-dominated, so only the cross pairs matter.
std::vector<Item> MergeMaxima(
    const std::vector<Item>& existing,
    const std::vector<Item>& incoming,
    size_t d)
{
    std::vector<Item> result;
    result.reserve(existing.size() + incoming.size());

    // Keep existing points that are not dominated by any incoming point
    for (const auto& e : existing)
    {
        bool dominated = false;

        for (const auto& n : incoming)
        {
            if (Dominates(n, e, d))
            {
                dominated = true;
                break;
            }
        }

        if (!dominated)
        {
            result.push_back(e);
        }
    }

    // Keep incoming points that are not dominated by any existing point
    for (const auto& n : incoming)
    {
        bool dominated = false;

        for (const auto& e : existing)
        {
            if (Dominates(e, n, d))
            {
                dominated = true;
                break;
            }
        }

        if (!dominated)
        {
            result.push_back(n);
        }
    }

    return result;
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

    // ========================================================
    // 1. Rank 0 reads the dataset
    // ========================================================

    uint64_t info[2] = {0, 0};

    std::vector<double> all_data;

    if (rank == 0)
    {
        if (argc < 2)
        {
            std::cerr << "Usage: " << argv[0] << " <dataset_file>" << std::endl;

            MPI_Abort(MPI_COMM_WORLD, 1);
        }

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
    }

    MPI_Bcast(info, 2, MPI_UINT64_T, 0, MPI_COMM_WORLD);

    RequireIntCounts(info[0], info[1], rank);

    const size_t dimensions = static_cast<size_t>(info[0]);
    const size_t num_points = static_cast<size_t>(info[1]);

    // ========================================================
    // 2. Calculate how many points each process gets
    // ========================================================

    const size_t base_points = num_points / world_size;
    const size_t remainder = num_points % world_size;

    const size_t local_points =
        base_points + (static_cast<size_t>(rank) < remainder ? 1 : 0);

    // ========================================================
    // 3. Prepare send counts and displacements
    // ========================================================

    std::vector<int> send_counts(world_size); // Number of values to send to each process
    std::vector<int> displacements(world_size); // Starting index in all_data for each process

    size_t current_offset = 0;

    for (size_t p = 0; p < world_size; ++p)
    {
        const size_t points_for_process =
            base_points + (p < remainder ? 1 : 0);

        send_counts[p] = static_cast<int>(points_for_process * dimensions);

        displacements[p] = static_cast<int>(current_offset * dimensions);

        current_offset += points_for_process;
    }

    // ========================================================
    // 4. Fan-out: rank 0 distributes the data
    // ========================================================

    std::vector<double> local_data(local_points * dimensions);

    PhaseTimes times;

    MPI_Barrier(MPI_COMM_WORLD);

    const double start_time = MPI_Wtime();

    MPI_Scatterv(
        all_data.data(),
        send_counts.data(),
        displacements.data(),
        MPI_DOUBLE,

        local_data.data(),
        static_cast<int>(local_data.size()),
        MPI_DOUBLE,

        0,
        MPI_COMM_WORLD
    );

    // ========================================================
    // 5. Local maxima
    // ========================================================

    times.scatter = MPI_Wtime() - start_time;

    const double local_start = MPI_Wtime();

    const std::vector<Item> local_items =
        UnflattenItems(local_data, local_points, dimensions);

    std::vector<Item> local_maxima = BruteForceMaxima(local_items, dimensions);

    times.local = MPI_Wtime() - local_start;

    // ========================================================
    // 6. Fan-in over a reduction tree
    // ========================================================

    int step = 1;

    while (step < world)
    {
        // ----------------------------------------------------
        // RECEIVERS
        // ----------------------------------------------------

        if (rank % (2 * step) == 0)
        {
            const int sender = rank + step;

            if (sender < world)
            {
                int received_count = 0;

                const double receive_start = MPI_Wtime();

                MPI_Recv(
                    &received_count,
                    1,
                    MPI_INT,
                    sender,
                    0,
                    MPI_COMM_WORLD,
                    MPI_STATUS_IGNORE
                );

                std::vector<double> received_data(
                    static_cast<size_t>(received_count) * dimensions
                );

                MPI_Recv(
                    received_data.data(),
                    static_cast<int>(received_data.size()),
                    MPI_DOUBLE,
                    sender,
                    1,
                    MPI_COMM_WORLD,
                    MPI_STATUS_IGNORE
                );

                // Includes waiting for the partner to finish its own work.
                times.communication += MPI_Wtime() - receive_start;

                const std::vector<Item> received_maxima = UnflattenItems(
                    received_data,
                    static_cast<size_t>(received_count),
                    dimensions
                );

                const double cross_start = MPI_Wtime();

                local_maxima = MergeMaxima(local_maxima, received_maxima, dimensions);

                times.cross += MPI_Wtime() - cross_start;
            }
        }

        // ----------------------------------------------------
        // SENDERS
        // ----------------------------------------------------

        else
        {
            const int receiver = rank - step;

            const int count = static_cast<int>(local_maxima.size());

            const std::vector<double> maxima_data =
                FlattenItems(local_maxima, dimensions);

            const double send_start = MPI_Wtime();

            MPI_Request requests[2];

            MPI_Isend(
                &count,
                1,
                MPI_INT,
                receiver,
                0,
                MPI_COMM_WORLD,
                &requests[0]
            );

            MPI_Isend(
                maxima_data.data(),
                static_cast<int>(maxima_data.size()),
                MPI_DOUBLE,
                receiver,
                1,
                MPI_COMM_WORLD,
                &requests[1]
            );

            MPI_Waitall(2, requests, MPI_STATUSES_IGNORE);

            times.communication += MPI_Wtime() - send_start;

            break;
        }

        step *= 2;
    }

    times.total = MPI_Wtime() - start_time;

    const PhaseTimes critical = CriticalRankTimes(times, rank, world);

    const double imbalance = ImbalanceRatio(times.local, world);

    if (rank == 0)
    {
        std::cout << "\nNumber of processes: " << world << std::endl;

        std::cout << "\nInitial number of points: " << num_points << std::endl;

        std::cout << "\nFinal maxima: " << local_maxima.size() << std::endl;

        PrintRunSummary(
            dimensions, num_points, world, critical, imbalance,
            local_maxima.size());

        AppendSummaryRow(
            kSummaryFile, dimensions, num_points, world, critical.total,
            local_maxima.size());
    }

    MPI_Finalize();

    return 0;
}
