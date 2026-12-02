// Inputs dominated by ties on the split coordinate.
//
// MAXIMA2 splits at the median of the last coordinate and must keep a tie
// group on one side. When the group is large, the split moves to its edge, and
// a range that ties completely is solved on the remaining coordinates. Two
// things can go wrong there: the answer (points dropped or kept wrongly at the
// group boundary) and the running time (a fallback to comparing every pair,
// which turns a large tie group into quadratic work).
//
// The first is checked against the brute-force reference on inputs up to a few
// thousand points. The second is checked by size alone: the last case has
// 200 000 points, 60 % of them in one tie group, which a quadratic fallback
// needs over a minute for and the divide-and-conquer recursion well under a
// second; the CTest time bound turns a regression into a failure.

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "brute_force_maxima.hpp"
#include "item.hpp"
#include "maxima2.hpp"
#include "point_set.hpp"

namespace {

int failures = 0;

void Check(bool condition, const std::string& what)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << what << '\n';

        ++failures;
    }
}

std::vector<Item> Sorted(std::vector<Item> points)
{
    std::sort(points.begin(), points.end(),
        [](const Item& a, const Item& b)
        {
            return a.coords < b.coords;
        }
    );

    return points;
}

bool SameMaxima(const std::vector<Item>& a, const std::vector<Item>& b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    const std::vector<Item> x = Sorted(a);
    const std::vector<Item> y = Sorted(b);

    for (size_t i = 0; i < x.size(); ++i)
    {
        if (x[i].coords != y[i].coords)
        {
            return false;
        }
    }

    return true;
}

std::mt19937_64 rng(4711u);

// Uniform coordinates, except that a share `tied` of the points is moved onto
// the same value of the last coordinate. With `tied_levels` > 1 the tied points
// also share the second-to-last coordinate, so the recursion has to drop more
// than one coordinate.
PointSet TieHeavy(size_t n, size_t d, double tied, size_t tied_levels)
{
    std::uniform_real_distribution<double> value(0.0, 1.0);

    PointSet set;
    set.dimensions = d;
    set.points.resize(n);

    for (auto& point : set.points)
    {
        point.coords.resize(d);

        for (auto& coordinate : point.coords)
        {
            coordinate = value(rng);
        }

        if (value(rng) < tied)
        {
            for (size_t level = 0; level < tied_levels && level < d; ++level)
            {
                point.coords[d - 1 - level] = 0.5;
            }
        }
    }

    return set;
}

// Small integer ranges: many tie groups of every size at once.
PointSet FewValues(size_t n, size_t d, int values)
{
    std::uniform_int_distribution<int> value(0, values - 1);

    PointSet set;
    set.dimensions = d;
    set.points.resize(n);

    for (auto& point : set.points)
    {
        point.coords.resize(d);

        for (auto& coordinate : point.coords)
        {
            coordinate = static_cast<double>(value(rng));
        }
    }

    return set;
}

void CompareWithReference(const PointSet& set, const std::string& label)
{
    Check(SameMaxima(MAXIMA2(set), BruteForceMaxima(set)),
          label + ": MAXIMA2 differs from the brute-force reference");
}

} // namespace

int main()
{
    int cases = 0;

    for (size_t d = 2; d <= 6; ++d)
    {
        for (const double tied : {0.3, 0.55, 0.9, 1.0})
        {
            for (size_t levels = 1; levels <= 3; ++levels)
            {
                for (const size_t n : {size_t{50}, size_t{400}, size_t{3000}})
                {
                    CompareWithReference(
                        TieHeavy(n, d, tied, levels),
                        "d=" + std::to_string(d) + " tied=" +
                            std::to_string(tied) + " levels=" +
                            std::to_string(levels) + " N=" + std::to_string(n));
                    ++cases;
                }
            }
        }

        for (const int values : {2, 3, 5})
        {
            CompareWithReference(
                FewValues(2000, d, values),
                "d=" + std::to_string(d) + " values=" + std::to_string(values));
            ++cases;
        }
    }

    // Size check. Only the time bound and the absence of a crash are tested
    // here; the answers were compared with the reference above.
    const PointSet large = TieHeavy(200000, 5, 0.6, 1);

    const auto start = std::chrono::steady_clock::now();
    const size_t maxima = MAXIMA2(large).size();
    const auto stop = std::chrono::steady_clock::now();

    Check(maxima > 0, "200 000 points, 60 % tied: no maxima returned");

    std::cout << "200 000 points, 60 % tied: " << maxima << " maxima in "
              << std::chrono::duration<double, std::milli>(stop - start).count()
              << " ms\n";

    if (failures != 0)
    {
        std::cerr << failures << " of " << cases << " tie case(s) failed\n";

        return 1;
    }

    std::cout << "tie-heavy inputs: all " << cases
              << " cases match the reference\n";

    return 0;
}
