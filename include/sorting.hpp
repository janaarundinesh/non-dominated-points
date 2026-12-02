#pragma once

#include <cstddef>
#include <vector>

#include "item.hpp"

void SortByLastCoordinate(std::vector<Item>& items);

void SortByCoordinate(std::vector<Item>& items, size_t k);

// Range versions. The algorithms work on one buffer, so they sort in place
// instead of building sorted copies.
void SortByLastCoordinate(Item* first, size_t count);

void SortByCoordinate(Item* first, size_t count, size_t k);

// Merges the two adjacent runs [first, first + left) and
// [first + left, first + count), each sorted by coordinate k, into one run
// sorted by coordinate k. Linear time. The left run is parked in `scratch`,
// which must hold at least `left` items. Stable: on equal keys the left run
// comes first.
void MergeByCoordinate(
    Item* first,
    size_t left,
    size_t count,
    size_t k,
    Item* scratch);
