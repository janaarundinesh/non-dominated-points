#include "brute_force_maxima.hpp"
#include "dominance.hpp"
#include "point_set.hpp"

#include <stdexcept>
#include <vector>

std::vector<Item> BruteForceMaxima(const std::vector<Item>& points, size_t d)
{
    std::vector<Item> result;

    for (size_t i = 0; i < points.size(); ++i)
    {
        bool dominated = false;

        for (size_t j = 0; j < points.size(); ++j)
        {
            if (i == j) continue;

            if (Dominates(points[j], points[i], d))
            {
                dominated = true;
                break;
            }
        }

        if (!dominated)
        {
            result.push_back(points[i]);
        }
    }

    return result;
}

std::vector<Item> BruteForceMaxima(const PointSet& set)
{
    if (!IsValid(set))
    {
        throw std::invalid_argument(
            "BruteForceMaxima: point set has zero dimension or a point with the wrong coordinate count");
    }

    return BruteForceMaxima(set.points, set.dimensions);
}
