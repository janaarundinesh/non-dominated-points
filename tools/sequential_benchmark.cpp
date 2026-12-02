// Times one sequential algorithm on one dataset file, for the comparison of
// all methods on identical inputs (scripts/comparison_sweep.sh).
//
// Usage: sequential_benchmark <output.csv> <dataset.txt> <algorithm> <repetitions>
//        algorithm is "maxima2" or "brute_force".
//
// The time covers the computation only, not reading the file, the same span
// the MPI programs report. Rows are appended; the header is written when the
// file does not exist yet:
//   dimensions,num_points,algorithm,median_ms,min_ms,max_ms,maxima,repetitions

#include <algorithm>
#include <chrono>
#include <exception>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "brute_force_maxima.hpp"
#include "dataset.hpp"
#include "maxima2.hpp"
#include "point_set.hpp"

namespace {

double Median(std::vector<double> samples)
{
    std::sort(samples.begin(), samples.end());

    const size_t middle = samples.size() / 2;

    if (samples.size() % 2 == 0)
    {
        return (samples[middle - 1] + samples[middle]) / 2.0;
    }

    return samples[middle];
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc != 5)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <output.csv> <dataset.txt> <maxima2|brute_force> <repetitions>\n";

        return 1;
    }

    const std::string algorithm = argv[3];

    if (algorithm != "maxima2" && algorithm != "brute_force")
    {
        std::cerr << "algorithm must be maxima2 or brute_force, not " << algorithm << '\n';

        return 1;
    }

    int repetitions = 0;

    try
    {
        repetitions = std::stoi(argv[4]);
    }
    catch (const std::exception&)
    {
        repetitions = 0;
    }

    if (repetitions < 1)
    {
        std::cerr << "repetitions must be a positive integer\n";

        return 1;
    }

    const std::optional<PointSet> set = LoadPointSet(argv[2]);

    if (!set)
    {
        return 1;
    }

    std::vector<double> milliseconds;
    milliseconds.reserve(static_cast<size_t>(repetitions));

    size_t maxima = 0;

    for (int repetition = 0; repetition < repetitions; ++repetition)
    {
        const auto start = std::chrono::steady_clock::now();

        maxima = algorithm == "maxima2" ? MAXIMA2(*set).size()
                                        : BruteForceMaxima(*set).size();

        const auto stop = std::chrono::steady_clock::now();

        milliseconds.push_back(
            std::chrono::duration<double, std::milli>(stop - start).count()
        );
    }

    const bool file_exists = std::ifstream(argv[1]).good();

    std::ofstream output(argv[1], std::ios::app);

    if (!output)
    {
        std::cerr << "Could not open output file: " << argv[1] << '\n';

        return 1;
    }

    if (!file_exists)
    {
        output << "dimensions,num_points,algorithm,median_ms,min_ms,max_ms,"
                  "maxima,repetitions\n";
    }

    output << set->dimensions << ','
           << set->points.size() << ','
           << algorithm << ','
           << Median(milliseconds) << ','
           << *std::min_element(milliseconds.begin(), milliseconds.end()) << ','
           << *std::max_element(milliseconds.begin(), milliseconds.end()) << ','
           << maxima << ','
           << repetitions << '\n';

    std::cout << argv[2] << ": " << algorithm << ", " << set->points.size()
              << " points, " << set->dimensions << "D, " << Median(milliseconds)
              << " ms, " << maxima << " maxima\n";

    return 0;
}
