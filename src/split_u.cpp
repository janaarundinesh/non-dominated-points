#include "split_u.hpp"

#include <utility>
#include <vector>

size_t SplitU(
    Item* points,
    size_t count,
    double threshold,
    size_t d,
    Item* scratch)
{
    size_t lower = 0;
    size_t upper = 0;

    for (size_t i = 0; i < count; ++i)
    {
        if (points[i].coords[d - 1] <= threshold)
        {
            if (lower != i)
            {
                points[lower] = std::move(points[i]);
            }

            ++lower;
        }
        else
        {
            scratch[upper++] = std::move(points[i]);
        }
    }

    for (size_t i = 0; i < upper; ++i)
    {
        points[lower + i] = std::move(scratch[i]);
    }

    return lower;
}

size_t SplitU(Item* points, size_t count, double threshold, size_t d)
{
    std::vector<Item> scratch(count);

    return SplitU(points, count, threshold, d, scratch.data());
}
