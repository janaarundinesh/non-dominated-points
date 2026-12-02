// Writes one of the tie-heavy inputs of tie_inputs.hpp as a dataset file, so
// the MPI programs can be run on the inputs tie_benchmark measures.
//
// Usage: tie_dataset <output.txt> <block|grid> <parameter> <dimensions>
//                    <num_points>
//
// Coordinates are written with 17 significant digits, which reproduces every
// double exactly, so equal values stay equal and distinct ones stay distinct.

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

#include "point_set.hpp"
#include "tie_inputs.hpp"

int main(int argc, char* argv[])
{
    if (argc != 6)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <output.txt> <block|grid> <parameter> <dimensions>"
                     " <num_points>\n";

        return 1;
    }

    const std::string family = argv[2];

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

    if (!IsTieFamily(family) ||
        (family == "block" && parameter > 100) ||
        (family == "grid" && parameter < 1) ||
        dimensions < 1 || num_points < 1)
    {
        std::cerr << "Unknown family, or parameter, dimensions or point count "
                     "out of range.\n";

        return 1;
    }

    const PointSet set = BuildTieSet(family, parameter, dimensions, num_points);

    std::ofstream output(argv[1]);

    if (!output)
    {
        std::cerr << "Could not open output file: " << argv[1] << '\n';

        return 1;
    }

    output << dimensions << ' ' << num_points << '\n'
           << std::setprecision(17);

    for (const auto& point : set.points)
    {
        for (size_t d = 0; d < point.coords.size(); ++d)
        {
            if (d != 0)
            {
                output << ' ';
            }

            output << point.coords[d];
        }

        output << '\n';
    }

    std::cout << "wrote " << num_points << " points in " << dimensions
              << "D to " << argv[1] << '\n';

    return 0;
}
