#pragma once

#include <cstddef>
#include <string>

#include "point_set.hpp"

// Inputs with many equal coordinate values, built from uniform random points:
//
//   * "block": a share `parameter` (in percent) of the points is moved onto the
//     value 0.5 of the last coordinate, so one tie group straddles the median
//     split of MAXIMA2. At 100 % the whole input ties on that coordinate.
//   * "grid":  every coordinate is drawn from `parameter` equally spaced
//     values, so ties and duplicates appear on all coordinates at once.
//
// The generator is seeded from the configuration, so every caller that asks
// for the same input gets the same points.
bool IsTieFamily(const std::string& family);

PointSet BuildTieSet(
    const std::string& family,
    unsigned parameter,
    size_t dimensions,
    size_t num_points);
