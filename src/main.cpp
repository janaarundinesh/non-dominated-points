#include <iostream>
#include <string>

#include "benchmark_runner.hpp"

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: " << argv[0] << " <dimension_folder>\n";

        return 1;
    }

    // Same argument as the brute-force driver: the path to the dimension
    // folder, e.g. ../DataSets/5D_Data, so both suites run on one path.
    return RunBenchmarkSuite(
        argv[1],
        "../results/maxima_benchmark.csv",
        Algorithm::Maxima2
    );
}
