#pragma once

#include <cstddef>

#include "item.hpp"

// Equipartitions V on coordinate d-1 in linear time and returns the size of the
// lower half V1, which is count / 2; the upper half V2 occupies the remaining
// points. Every point of V1 is at or below every point of V2 on coordinate d-1,
// which is the threshold argument FILTER relies on.
//
// The partition is stable: each half keeps the relative order the points had
// on entry. FILTER keeps its ranges ordered by coordinate 1, and stability is
// what lets it do so without sorting again.
//
// The median is found by selection, not by sorting. `scratch` must hold at
// least `count - count / 2` items and `keys` at least `2 * count` values.
//
// Precondition: count >= 2 and every point has d coordinates.
size_t PartitionV(
    Item* points,
    size_t count,
    size_t d,
    Item* scratch,
    double* keys);

// Same partition with its own temporary storage, for callers outside the
// recursion.
size_t PartitionV(Item* points, size_t count, size_t d);
