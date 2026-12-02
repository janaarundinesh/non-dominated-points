#include "tie_inputs.hpp"

#include <algorithm>
#include <random>
#include <vector>

bool IsTieFamily(const std::string& family)
{
    return family == "block" || family == "grid";
}

PointSet BuildTieSet(
    const std::string& family,
    unsigned parameter,
    size_t dimensions,
    size_t num_points)
{
    std::mt19937_64 rng(
        1000003u * parameter + 1009u * dimensions + num_points +
        (family == "grid" ? 7u : 0u));
    std::uniform_real_distribution<double> uniform(0.0, 1.0);

    PointSet set;
    set.dimensions = dimensions;
    set.points.resize(num_points);

    if (family == "block")
    {
        const size_t tied = num_points * parameter / 100;

        for (size_t i = 0; i < num_points; ++i)
        {
            std::vector<double>& coords = set.points[i].coords;
            coords.resize(dimensions);

            for (double& value : coords)
            {
                value = uniform(rng);
            }

            if (i < tied)
            {
                coords[dimensions - 1] = 0.5;
            }
        }

        std::shuffle(set.points.begin(), set.points.end(), rng);
    }
    else
    {
        std::uniform_int_distribution<unsigned> level(0, parameter - 1);

        for (Item& point : set.points)
        {
            point.coords.resize(dimensions);

            for (double& value : point.coords)
            {
                value = static_cast<double>(level(rng)) / parameter;
            }
        }
    }

    return set;
}
