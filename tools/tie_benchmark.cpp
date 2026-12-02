// Running time on inputs with many equal coordinate values, for the two input
// families of tie_inputs.hpp: one tie group on the split coordinate ("block",
// parameter in percent) or few distinct values on every coordinate ("grid",
// parameter = number of values).
//
// Usage: tie_benchmark <output.csv> <block|grid> <parameter> <dimensions>
//                      <num_points> <maxima2|brute_force>
//
// Rows are appended, with a header when the file is new:
//   family,parameter,dimensions,num_points,algorithm,median_ms,min_ms,max_ms,maxima
//
// The generator is seeded from the configuration, so both algorithms see the
// same input and their maxima counts can be compared row by row.

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "brute_force_maxima.hpp"
#include "maxima2.hpp"
#include "point_set.hpp"
#include "tie_inputs.hpp"

namespace {

constexpr int kRepetitions = 5;
constexpr int kFewerRepetitionsForLargeInputs = 3;
constexpr size_t kLargeInput = 100000;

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
    if (argc != 7)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <output.csv> <block|grid> <parameter> <dimensions>"
                     " <num_points> <maxima2|brute_force>\n";

        return 1;
    }

    const std::string family = argv[2];
    const std::string algorithm = argv[6];

    unsigned parameter = 0;
    size_t dimensions = 0;
    size_t num_points = 0;

    try
    {
        parameter = static_cast<unsigned>(std::stoul(argv[3]));
        dimensions = std::stoul(argv[4]);
        num_points = std::stoul(argv[5]);
    }
    catch (const std::exception&)
    {
        std::cerr << "Parameter, dimensions and point count must be numbers.\n";

        return 1;
    }

    if (!IsTieFamily(family))
    {
        std::cerr << "Unknown input family: " << family << '\n';

        return 1;
    }

    if ((family == "block" && parameter > 100) ||
        (family == "grid" && parameter < 1))
    {
        std::cerr << "block takes a percentage, grid at least one value.\n";

        return 1;
    }

    if (algorithm != "maxima2" && algorithm != "brute_force")
    {
        std::cerr << "Unknown algorithm: " << algorithm << '\n';

        return 1;
    }

    if (dimensions < 2 || num_points < 2)
    {
        std::cerr << "Need at least two dimensions and two points.\n";

        return 1;
    }

    const PointSet set = BuildTieSet(family, parameter, dimensions, num_points);

    const int repetitions =
        num_points >= kLargeInput ? kFewerRepetitionsForLargeInputs
                                  : kRepetitions;

    std::vector<double> milliseconds;
    milliseconds.reserve(static_cast<size_t>(repetitions));

    size_t maxima = 0;

    for (int repetition = 0; repetition < repetitions; ++repetition)
    {
        const auto start = std::chrono::steady_clock::now();

        maxima = algorithm == "maxima2" ? MAXIMA2(set).size()
                                        : BruteForceMaxima(set).size();

        const auto stop = std::chrono::steady_clock::now();

        milliseconds.push_back(
            std::chrono::duration<double, std::milli>(stop - start).count());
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
        output << "family,parameter,dimensions,num_points,algorithm,"
                  "median_ms,min_ms,max_ms,maxima\n";
    }

    output << family << ',' << parameter << ',' << dimensions << ','
           << num_points << ',' << algorithm << ','
           << Median(milliseconds) << ','
           << *std::min_element(milliseconds.begin(), milliseconds.end()) << ','
           << *std::max_element(milliseconds.begin(), milliseconds.end()) << ','
           << maxima << '\n';

    std::cout << family << '=' << parameter << ' ' << dimensions << "D N="
              << num_points << ' ' << algorithm << ": "
              << Median(milliseconds) << " ms, " << maxima << " maxima\n";

    return 0;
}
