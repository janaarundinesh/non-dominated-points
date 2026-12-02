#include "partition.hpp"

#include <algorithm>
#include <utility>
#include <vector>

size_t PartitionV(
    Item* points,
    size_t count,
    size_t d,
    Item* scratch,
    double* keys)
{
    const size_t k = d - 1;
    const size_t half = count / 2;

    // keys[0, count) keeps the keys in arrival order for the partition pass;
    // keys[count, 2 count) is the copy the selection is allowed to reorder.
    double* const selection = keys + count;

    for (size_t i = 0; i < count; ++i)
    {
        keys[i] = points[i].coords[k];
        selection[i] = keys[i];
    }

    // The largest key V1 may hold: the value of rank half - 1. After the
    // selection, every key before that position is at or below it, so the keys
    // strictly below it are all among the first half - 1.
    std::nth_element(selection, selection + (half - 1), selection + count);
    const double boundary = selection[half - 1];

    size_t below = 0;

    for (size_t i = 0; i + 1 < half; ++i)
    {
        if (selection[i] < boundary)
        {
            ++below;
        }
    }

    // V1 takes every key below the boundary and as many keys equal to it as
    // are needed to make up half; the rank of the boundary guarantees that at
    // least one is needed.
    size_t equal_needed = half - below;

    size_t lower = 0;
    size_t upper = 0;

    for (size_t i = 0; i < count; ++i)
    {
        const double key = keys[i];

        bool to_lower = key < boundary;

        if (!to_lower && key == boundary && equal_needed > 0)
        {
            to_lower = true;
            --equal_needed;
        }

        if (to_lower)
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

size_t PartitionV(Item* points, size_t count, size_t d)
{
    std::vector<Item> scratch(count);
    std::vector<double> keys(2 * count);

    return PartitionV(points, count, d, scratch.data(), keys.data());
}
