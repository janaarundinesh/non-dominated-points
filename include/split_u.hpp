#pragma once

#include <cstddef>

#include "item.hpp"

// Partitions U around `threshold`: the first `returned` points have coordinate
// d-1 at or below the threshold (U1), the remaining points are above it (U2).
//
// Linear and stable: each part keeps the relative order the points had on
// entry, which is what keeps FILTER's ranges ordered by coordinate 1. `scratch`
// must hold at least `count` items.
//
// Precondition: every point has d coordinates.
size_t SplitU(
    Item* points,
    size_t count,
    double threshold,
    size_t d,
    Item* scratch);

// Same split with its own temporary storage, for callers outside the recursion.
size_t SplitU(Item* points, size_t count, double threshold, size_t d);
