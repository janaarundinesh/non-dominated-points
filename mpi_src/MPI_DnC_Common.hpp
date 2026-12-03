#pragma once

// The parts the three distributed versions of MAXIMA2 share.
//
// All three start like the sequential algorithm: rank 0 sorts the input by the last
// coordinate and cuts it into slabs of consecutive points. A point in a higher
// slab is then strictly larger on the last coordinate than every point of a
// lower slab, as long as no group of tied values is cut in two, so the merge of
// two slabs is exactly the merge step of MAXIMA2: the lower slab's maxima are
// filtered against the higher slab's on the other d-1 coordinates.
//
// Each rank computes the maxima of its slabs with the sequential MAXIMA2 of
// the library. The programs differ only in how the slab results are combined:
// a pairwise merge tree (MPI_DnC_Tree.cpp), one all-gather followed by one
// filter per slab (MPI_DnC_AllGather.cpp), or slabs rotated between ranks
// until every pair has met (MPI_DnC_Rotation.cpp).

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include <mpi.h>

#include "brute_force_maxima.hpp"
#include "dataset.hpp"
#include "filter.hpp"
#include "maxima2.hpp"
#include "mpi_benchmark.hpp"
#include "mpi_items.hpp"
#include "point_set.hpp"

struct RunOptions {
    std::string dataset;
    bool verify = false;
};

// Usage: <program> <dataset_file> [--verify]
inline std::optional<RunOptions> ParseRunOptions(int argc, char** argv)
{
    RunOptions options;

    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];

        if (argument == "--verify")
        {
            options.verify = true;
        }
        else if (options.dataset.empty())
        {
            options.dataset = argument;
        }
        else
        {
            return std::nullopt;
        }
    }

    if (options.dataset.empty())
    {
        return std::nullopt;
    }

    return options;
}

// Slab boundaries over points sorted by the last coordinate: slab k is
// [bounds[k], bounds[k + 1]). The cuts aim at equal sizes, but a cut that would
// separate points with the same last coordinate moves to the nearer edge of
// their group. Slabs can therefore be empty when a tie group is large.
inline std::vector<size_t> SlabBoundaries(
    const std::vector<Item>& sorted,
    size_t slabs,
    size_t dimensions)
{
    const size_t n = sorted.size();
    const size_t k = dimensions - 1;

    std::vector<size_t> bounds(slabs + 1, 0);
    bounds[slabs] = n;

    for (size_t s = 1; s < slabs; ++s)
    {
        size_t cut = n * s / slabs;

        if (cut > 0 && cut < n &&
            sorted[cut - 1].coords[k] == sorted[cut].coords[k])
        {
            const double tied = sorted[cut].coords[k];

            size_t low = cut - 1;

            while (low > 0 && sorted[low - 1].coords[k] == tied)
            {
                --low;
            }

            size_t high = cut + 1;

            while (high < n && sorted[high].coords[k] == tied)
            {
                ++high;
            }

            cut = (cut - low <= high - cut) ? low : high;
        }

        bounds[s] = std::max(cut, bounds[s - 1]);
    }

    return bounds;
}

// Maxima of one slab with the sequential algorithm.
inline std::vector<Item> SlabMaxima(std::vector<Item> points, size_t dimensions)
{
    PointSet set;
    set.dimensions = dimensions;
    set.points = std::move(points);

    return MAXIMA2(set);
}

// Removes from `lower` the points that a point of `higher` weakly dominates on
// the first d-1 coordinates, where every point of `higher` lies in a higher
// slab. This is the merge step of MAXIMA2. `higher` is reordered, not changed.
inline void FilterAgainstHigher(
    std::vector<Item>& lower,
    std::vector<Item>& higher,
    size_t dimensions)
{
    if (higher.empty() || lower.empty())
    {
        return;
    }

    // One coordinate: the higher slab is strictly larger on it, so it
    // dominates every point below.
    if (dimensions == 1)
    {
        lower.clear();

        return;
    }

    const size_t survivors = FILTER(
        lower.data(), lower.size(), higher.data(), higher.size(),
        dimensions - 1);

    lower.resize(survivors);
}

// Every rank other than 0 enters the scatter right after the start barrier and
// waits there while rank 0 sorts and packs the send buffer. Without this
// correction that wait is booked as scatter, and when such a rank turns out to
// be the critical one its split shows rank 0's sort as communication. The wait
// is moved to sort, up to the length of rank 0's sort, and the rest of it to
// buffer copies; the total is unchanged. `prepare` is the time from the start
// barrier to the start of the scatter, meaningful on rank 0. Collective: every
// rank must call it, outside the measured region.
inline void ChargeRootPreparation(PhaseTimes& times, double prepare, int rank)
{
    double root[2] = {times.sort, prepare};

    MPI_Bcast(root, 2, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    if (rank == 0)
    {
        return;
    }

    const double wait = std::min(times.scatter, root[1]);

    times.scatter -= wait;
    times.sort = std::min(root[0], wait);
}

// Counts that describe the work and the traffic of one run, summed over ranks.
struct RunVolume {
    uint64_t local_maxima = 0;     // maxima of all slabs before the merge
    uint64_t exchanged_points = 0; // points received during the merge
};

inline RunVolume SumOverRanks(const RunVolume& mine)
{
    uint64_t values[2] = {mine.local_maxima, mine.exchanged_points};
    uint64_t sums[2] = {0, 0};

    MPI_Reduce(values, sums, 2, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);

    return RunVolume{sums[0], sums[1]};
}

// One row per run with the phases of the critical rank, in seconds.
inline void AppendTimingRow(
    const std::string& filename,
    uint64_t dimensions,
    uint64_t num_points,
    int processes,
    const PhaseTimes& times,
    double imbalance,
    double filter_imbalance,
    const RunVolume& volume,
    uint64_t maxima)
{
    const bool file_exists = std::ifstream(filename).good();

    std::ofstream out(filename, std::ios::app);

    if (!out)
    {
        std::cerr << "Could not open timing file: " << filename << std::endl;

        return;
    }

    if (!file_exists)
    {
        out << "dimensions,num_points,num_processes,total_s,sort_s,scatter_s,"
               "local_s,filter_s,communication_s,barrier_s,gather_s,other_s,"
               "local_imbalance,local_maxima,exchanged_points,maxima,"
               "filter_imbalance\n";
    }

    out.precision(9);

    out << dimensions << ',' << num_points << ',' << processes << ','
        << times.total << ',' << times.sort << ',' << times.scatter << ','
        << times.local << ',' << times.cross << ','
        << times.communication << ',' << times.barrier << ','
        << times.gather << ',' << times.Other() << ',' << imbalance << ','
        << volume.local_maxima << ',' << volume.exchanged_points << ','
        << maxima << ',' << filter_imbalance << '\n';
}

// Compares the distributed result with an independent sequential computation,
// as sets of points with multiplicity. Brute force is the reference where it
// is affordable; above that, the sequential MAXIMA2, which the test suite
// checks against brute force on its own.
inline bool SameAsSequential(const PointSet& input, std::vector<Item> result)
{
    constexpr size_t kBruteForceLimit = 20000;

    std::vector<Item> expected = input.points.size() <= kBruteForceLimit
                                     ? BruteForceMaxima(input)
                                     : MAXIMA2(input);

    if (expected.size() != result.size())
    {
        return false;
    }

    const auto by_coordinates = [](const Item& a, const Item& b)
    {
        return a.coords < b.coords;
    };

    std::sort(expected.begin(), expected.end(), by_coordinates);
    std::sort(result.begin(), result.end(), by_coordinates);

    for (size_t i = 0; i < expected.size(); ++i)
    {
        if (expected[i].coords != result[i].coords)
        {
            return false;
        }
    }

    return true;
}

// Reads the dataset on rank 0 and tells every rank its shape. Aborts the run
// with a message when the arguments or the file are unusable.
inline std::optional<PointSet> LoadOnRoot(
    int rank,
    int argc,
    char** argv,
    RunOptions& options,
    uint64_t& dimensions,
    uint64_t& num_points)
{
    std::optional<PointSet> set;
    uint64_t shape[2] = {0, 0};

    if (rank == 0)
    {
        const std::optional<RunOptions> parsed = ParseRunOptions(argc, argv);

        if (!parsed)
        {
            std::cerr << "Usage: " << argv[0] << " <dataset_file> [--verify]"
                      << std::endl;

            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        options = *parsed;

        set = LoadPointSet(options.dataset);

        if (!set)
        {
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        shape[0] = set->dimensions;
        shape[1] = set->points.size();
    }

    MPI_Bcast(shape, 2, MPI_UINT64_T, 0, MPI_COMM_WORLD);

    RequireIntCounts(shape[0], shape[1], rank);

    dimensions = shape[0];
    num_points = shape[1];

    return set;
}

// Prints the result in the format of the other MPI programs, appends it to the
// program's CSVs and, when asked, checks it. Returns the process exit code.
inline int ReportRun(
    const std::string& name,
    const RunOptions& options,
    const std::optional<PointSet>& input,
    const std::vector<Item>& maxima,
    uint64_t dimensions,
    uint64_t num_points,
    int processes,
    const PhaseTimes& critical,
    double imbalance,
    double filter_imbalance,
    const RunVolume& volume)
{
    std::cout << "\nNumber of processes: " << processes << std::endl;
    std::cout << "\nInitial number of points: " << num_points << std::endl;
    std::cout << "\nFinal maxima: " << maxima.size() << std::endl;

    PrintRunSummary(
        dimensions, num_points, processes, critical, imbalance, maxima.size());

    AppendSummaryRow(
        "../results/" + name + "_benchmark.csv", dimensions, num_points,
        processes, critical.total, maxima.size());

    AppendTimingRow(
        "../results/" + name + "_timing.csv", dimensions, num_points,
        processes, critical, imbalance, filter_imbalance, volume,
        maxima.size());

    std::cout << "filter_imbalance=" << filter_imbalance << std::endl;

    if (!options.verify)
    {
        return 0;
    }

    const bool same = SameAsSequential(*input, maxima);

    std::cout << "verified=" << (same ? "yes" : "no") << std::endl;

    return same ? 0 : 1;
}
