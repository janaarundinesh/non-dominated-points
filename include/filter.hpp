#pragma once

#include <cstddef>
#include <vector>

#include "item.hpp"

// Temporary storage for the merge step. One workspace sized for the largest
// range is enough for a whole recursion, because every helper is done with it
// before the next recursive call starts.
struct FilterWorkspace {
    std::vector<Item> items;
    std::vector<double> keys;

    explicit FilterWorkspace(size_t capacity = 0)
        : items(capacity), keys(2 * capacity)
    {
    }
};

// Removes from U the points that V weakly dominates on the first d coordinates.
//
// U and V are disjoint contiguous ranges. Survivors are compacted to the front
// of U and their number is returned. V is reordered but never loses elements,
// because MAXIMA2 still needs M2 after the merge.
//
// Weak dominance is what the merge requires: the coordinate that is no longer
// compared already accounts for the strict improvement, so a point that merely
// ties on the compared coordinates is dominated.
//
// For d >= 2 both ranges are left ordered by coordinate 1 on return, the
// survivors included. The ranges may arrive in any order; this entry point
// sorts them once and then runs FilterPresorted.
//
// Precondition: every point in both ranges has at least d coordinates.
size_t FILTER(Item* u, size_t u_count, Item* v, size_t v_count, size_t d);

// The recursion itself, for callers that already keep the order FILTER needs.
//
// Precondition: for d >= 2, both ranges are sorted by coordinate 1, and the
// workspace was built with a capacity of at least max(u_count, v_count).
// Postcondition: as for FILTER, with both ranges still sorted by coordinate 1.
//
// Keeping that order through the recursion is what makes the two-coordinate
// base case a single linear sweep and every partition and merge linear, so a
// call costs O(n log^(d-2) n) for d >= 2, n = u_count + v_count.
size_t FilterPresorted(
    Item* u,
    size_t u_count,
    Item* v,
    size_t v_count,
    size_t d,
    FilterWorkspace& workspace);
