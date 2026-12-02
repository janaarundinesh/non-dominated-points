#include "maxima2.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

#include "dominance.hpp"
#include "filter.hpp"
#include "point_set.hpp"
#include "sorting.hpp"

namespace {

// The coordinate FILTER keeps its ranges ordered by; see filter.hpp.
constexpr size_t kSweepCoordinate = 1;

// Ranges up to this size are solved by comparing every pair directly, which is
// cheaper than splitting them further. A constant cut-off changes the running
// time by a constant factor only, not the bound.
#ifndef NDP_MAXIMA_SMALL_RANGE
#define NDP_MAXIMA_SMALL_RANGE 32
#endif
constexpr size_t kSmallRange = NDP_MAXIMA_SMALL_RANGE;

// Maxima of a small range on the first d coordinates, compacted to the front.
// For d >= 2 the result is ordered by the sweep coordinate, as the recursion
// promises its callers.
size_t MaximaOfSmallRange(Item* first, size_t count, size_t d)
{
    bool dominated[kSmallRange] = {};

    for (size_t i = 0; i < count; ++i)
    {
        for (size_t j = 0; j < count && !dominated[i]; ++j)
        {
            dominated[i] = (i != j) && Dominates(first[j], first[i], d);
        }
    }

    size_t write = 0;

    for (size_t i = 0; i < count; ++i)
    {
        if (dominated[i])
        {
            continue;
        }

        if (write != i)
        {
            first[write] = std::move(first[i]);
        }

        ++write;
    }

    if (d >= 2)
    {
        SortByCoordinate(first, write, kSweepCoordinate);
    }

    return write;
}

// Recursive divide-and-conquer step on the first d coordinates. The maxima of
// the range are compacted to its front and their number is returned, so no
// level of the recursion has to allocate a subset.
//
// Precondition: the range is sorted by coordinate d-1, and every point has at
// least d coordinates (and at least two whenever d >= 2).
// Postcondition: for d >= 2 the maxima are ordered by coordinate 1, which is
// the order FilterPresorted needs from its callers.
size_t MaximaOfSorted(
    Item* first,
    size_t count,
    size_t d,
    FilterWorkspace& workspace)
{
    if (count <= 1)
    {
        return count;
    }

    const size_t k = d - 1; // the split coordinate

    if (d == 1)
    {
        // One coordinate: the maxima are the points that share the largest
        // value, which the sort put at the end of the range.
        const double largest = first[count - 1].coords[0];

        size_t start = count - 1;

        while (start > 0 && first[start - 1].coords[0] == largest)
        {
            --start;
        }

        const size_t maxima = count - start;

        for (size_t i = 0; i < maxima; ++i)
        {
            if (i != start + i)
            {
                first[i] = std::move(first[start + i]);
            }
        }

        return maxima;
    }

    if (count <= kSmallRange)
    {
        return MaximaOfSmallRange(first, count, d);
    }

    size_t mid = count / 2;

    // Points tied on the split coordinate must land on the same side, or the
    // merge could drop a point nothing dominates. If the median falls inside a
    // tie group, split at whichever edge of the group is closer to it.
    if (first[mid - 1].coords[k] == first[mid].coords[k])
    {
        const double tied = first[mid].coords[k];

        size_t low = mid - 1;

        while (low > 0 && first[low - 1].coords[k] == tied)
        {
            --low;
        }

        size_t high = mid + 1;

        while (high < count && first[high].coords[k] == tied)
        {
            ++high;
        }

        if (low == 0 && high == count)
        {
            // The whole range ties on the split coordinate, so it cannot decide
            // dominance between these points: the problem is the same one on
            // the remaining d-1 coordinates. Solving it there keeps the
            // divide-and-conquer bound instead of falling back to comparing
            // every pair.
            SortByCoordinate(first, count, k - 1);

            return MaximaOfSorted(first, count, d - 1, workspace);
        }

        if (low == 0)
        {
            mid = high;
        }
        else if (high == count)
        {
            mid = low;
        }
        else
        {
            mid = (mid - low <= high - mid) ? low : high;
        }
    }

    const size_t m1 = MaximaOfSorted(first, mid, d, workspace);
    const size_t m2 = MaximaOfSorted(first + mid, count - mid, d, workspace);

    // Every last coordinate of the lower part is strictly below every one of
    // the upper part, so all of M2 survives and M1 only has to be checked
    // against M2 on the other d-1 coordinates.
    // M1 is at [first, first + m1), M2 at [first + mid, first + mid + m2).
    const size_t survivors =
        FilterPresorted(first, m1, first + mid, m2, d - 1, workspace);

    // Append M2 after the survivors of M1; M2 is still complete because FILTER
    // only reorders it.
    for (size_t i = 0; i < m2; ++i)
    {
        if (survivors + i != mid + i)
        {
            first[survivors + i] = std::move(first[mid + i]);
        }
    }

    // Both runs are ordered by the sweep coordinate; one linear merge keeps
    // the postcondition for the caller.
    MergeByCoordinate(
        first, survivors, survivors + m2, kSweepCoordinate,
        workspace.items.data());

    return survivors + m2;
}

} // namespace

std::vector<Item> MAXIMA2(const PointSet& set)
{
    if (!IsValid(set))
    {
        throw std::invalid_argument(
            "MAXIMA2: point set has zero dimension or a point with the wrong coordinate count");
    }

    std::vector<Item> points = set.points;

    SortByLastCoordinate(points);

    FilterWorkspace workspace(points.size());

    const size_t count = MaximaOfSorted(
        points.data(), points.size(), set.dimensions, workspace);

    // The maxima are compacted at the front; dropping the rest avoids copying
    // them into a second result vector.
    points.resize(count);

    return points;
}
