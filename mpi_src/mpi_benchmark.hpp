#pragma once

// Timing and reporting shared by the MPI programs, so that every distributed
// strategy is measured over the same region and reported in the same format.
//
// The measured region starts at a barrier before the input is scattered and
// ends when the result has been gathered on rank 0: what a caller waits for
// once the data is in memory. Reading the file is excluded, as it is for the
// sequential programs. Each rank times consecutive phases, and whatever falls
// between them (copying points into and out of message buffers) is booked as
// `other`, so a rank's phases add up exactly to its total.

#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include <mpi.h>

// MPI counts and displacements are int, and every buffer the programs move
// holds at most num_points * dimensions doubles. Larger inputs would wrap those
// counts negative inside the collectives, so the run stops here with a message
// instead. Collective in effect: every rank evaluates the same condition after
// the shape has been broadcast, and rank 0 explains it.
inline void RequireIntCounts(uint64_t dimensions, uint64_t num_points, int rank)
{
    const uint64_t limit =
        static_cast<uint64_t>(std::numeric_limits<int>::max());

    if (dimensions == 0 || num_points <= limit / dimensions)
    {
        return;
    }

    if (rank == 0)
    {
        std::cerr << "Dataset too large for MPI int counts: " << num_points
                  << " points x " << dimensions << " dimensions exceeds "
                  << limit << " values" << std::endl;
    }

    MPI_Abort(MPI_COMM_WORLD, 1);
}

struct PhaseTimes {
    double total = 0.0;
    double sort = 0.0;
    double scatter = 0.0;
    double local = 0.0;
    double cross = 0.0;
    double communication = 0.0;
    double barrier = 0.0;
    double gather = 0.0;

    double Other() const
    {
        const double accounted =
            sort + scatter + local + cross + communication + barrier + gather;

        return total > accounted ? total - accounted : 0.0;
    }
};

// The breakdown of the rank that determined the wall time. Its phases add up to
// the reported total; taking the maximum of each phase over all ranks instead
// would let the parts exceed the whole, because different ranks can be slow in
// different phases. Collective: every rank must call it.
inline PhaseTimes CriticalRankTimes(const PhaseTimes& mine, int rank, int size)
{
    double slowest = 0.0;

    MPI_Allreduce(&mine.total, &slowest, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);

    const int candidate = (mine.total >= slowest) ? rank : size;
    int critical_rank = 0;

    MPI_Allreduce(&candidate, &critical_rank, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);

    double values[8] = {
        mine.total, mine.sort, mine.scatter, mine.local, mine.cross,
        mine.communication, mine.barrier, mine.gather
    };

    MPI_Bcast(values, 8, MPI_DOUBLE, critical_rank, MPI_COMM_WORLD);

    PhaseTimes critical;
    critical.total = values[0];
    critical.sort = values[1];
    critical.scatter = values[2];
    critical.local = values[3];
    critical.cross = values[4];
    critical.communication = values[5];
    critical.barrier = values[6];
    critical.gather = values[7];

    return critical;
}

// Slowest over mean of one per-rank value, reduced to rank 0: 1.0 means every
// rank needed the same time. Collective: every rank must call it.
inline double ImbalanceRatio(double value, int size)
{
    double sum = 0.0;
    double maximum = 0.0;

    MPI_Reduce(&value, &sum, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&value, &maximum, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    const double mean = sum / static_cast<double>(size);

    return mean > 0.0 ? maximum / mean : 1.0;
}

// One line per run in a fixed key=value format, which the sweep scripts parse.
inline void PrintRunSummary(
    uint64_t dimensions,
    uint64_t num_points,
    int processes,
    const PhaseTimes& times,
    double imbalance,
    uint64_t maxima)
{
    std::cout << "d=" << dimensions
              << " N=" << num_points
              << " P=" << processes
              << " total=" << times.total
              << " sort=" << times.sort
              << " scatter=" << times.scatter
              << " local=" << times.local
              << " cross=" << times.cross
              << " comm=" << times.communication
              << " barrier=" << times.barrier
              << " gather=" << times.gather
              << " other=" << times.Other()
              << " imbalance=" << imbalance
              << " maxima=" << maxima
              << std::endl;
}

// Appends one run to a summary CSV (times in seconds), writing the header when
// the file is created. Rows are appended, one per repetition; the sweep scripts
// start every campaign with a fresh file, so a file never mixes campaigns.
inline void AppendSummaryRow(
    const std::string& filename,
    uint64_t dimensions,
    uint64_t num_points,
    int processes,
    double execution_time,
    uint64_t maxima)
{
    const bool file_exists = std::ifstream(filename).good();

    std::ofstream out(filename, std::ios::app);

    if (!out)
    {
        std::cerr << "Could not open benchmark file: " << filename << std::endl;

        return;
    }

    if (!file_exists)
    {
        out << "dimensions,num_points,num_processes,"
            << "execution_time,num_non_dominated_points\n";
    }

    out.precision(9);

    out << dimensions << ','
        << num_points << ','
        << processes << ','
        << execution_time << ','
        << maxima << '\n';
}
