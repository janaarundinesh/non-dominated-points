#include "dataset.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <limits>
#include <utility>

namespace {

// Header counts are parsed from the token text, because reading a negative
// number into a size_t through operator>> wraps it to a huge value instead of
// failing.
bool ParseCount(const std::string& token, size_t& value)
{
    if (token.empty())
    {
        return false;
    }

    size_t result = 0;

    for (const char c : token)
    {
        if (!std::isdigit(static_cast<unsigned char>(c)))
        {
            return false;
        }

        const size_t digit = static_cast<size_t>(c - '0');

        if (result > (std::numeric_limits<size_t>::max() - digit) / 10)
        {
            return false;
        }

        result = result * 10 + digit;
    }

    value = result;

    return true;
}

// Upper bound on the space reserved from the header alone. The vector still
// grows past it as points are read, but a header that claims far more points
// than the file holds no longer allocates for all of them up front.
constexpr size_t kMaxReservedPoints = size_t{1} << 20;

} // namespace

std::optional<PointSet> LoadPointSet(const std::string& filename)
{
    std::ifstream file(filename);

    if (!file)
    {
        std::cerr << "Could not open dataset: " << filename << '\n';

        return std::nullopt;
    }

    PointSet set;

    std::string dimensions_token;
    std::string points_token;
    size_t num_points = 0;

    if (!(file >> dimensions_token >> points_token) ||
        !ParseCount(dimensions_token, set.dimensions) ||
        !ParseCount(points_token, num_points))
    {
        std::cerr << "Could not read dataset header: " << filename << '\n';

        return std::nullopt;
    }

    if (set.dimensions == 0)
    {
        std::cerr << "Dataset has no dimensions: " << filename << '\n';

        return std::nullopt;
    }

    set.points.reserve(std::min(num_points, kMaxReservedPoints));

    for (size_t i = 0; i < num_points; ++i)
    {
        Item point;

        for (size_t j = 0; j < set.dimensions; ++j)
        {
            double coordinate = 0.0;

            if (!(file >> coordinate))
            {
                std::cerr << "Dataset ended early: " << filename << '\n';

                return std::nullopt;
            }

            point.coords.push_back(coordinate);
        }

        set.points.push_back(std::move(point));
    }

    std::string extra;

    if (file >> extra)
    {
        std::cerr << "Dataset has more values than its header declares: "
                  << filename << '\n';

        return std::nullopt;
    }

    if (!IsValid(set))
    {
        std::cerr << "Dataset is inconsistent: " << filename << '\n';

        return std::nullopt;
    }

    return set;
}
