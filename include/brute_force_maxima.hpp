#pragma once

#include <cstddef>
#include <vector>

#include "item.hpp"
#include "point_set.hpp"

// Brute-force maxima, O(N^2 d). Throws std::invalid_argument if the set is
// inconsistent (zero dimension or a point with the wrong coordinate count).
std::vector<Item> BruteForceMaxima(const PointSet& set);

// Same computation for data that has already been validated. Used by the MPI
// programs on their local share of the data.
std::vector<Item> BruteForceMaxima(const std::vector<Item>& points, size_t d);
