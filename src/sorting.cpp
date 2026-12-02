#include "sorting.hpp"

#include <algorithm>
#include <utility>

void SortByLastCoordinate(Item* first, size_t count)
{
    std::sort(first, first + count, [](const Item& a, const Item& b)
        {
            return a.coords.back() < b.coords.back();
        }
    );
}

void SortByCoordinate(Item* first, size_t count, size_t k)
{
    std::sort(first, first + count, [k](const Item& a, const Item& b)
        {
            return a.coords[k] < b.coords[k];
        }
    );
}

void SortByLastCoordinate(std::vector<Item>& items)
{
    SortByLastCoordinate(items.data(), items.size());
}

void SortByCoordinate(std::vector<Item>& items, size_t k)
{
    SortByCoordinate(items.data(), items.size(), k);
}

void MergeByCoordinate(
    Item* first,
    size_t left,
    size_t count,
    size_t k,
    Item* scratch)
{
    if (left == 0 || left == count)
    {
        return;
    }

    // Already in order: nothing to move.
    if (first[left - 1].coords[k] <= first[left].coords[k])
    {
        return;
    }

    for (size_t i = 0; i < left; ++i)
    {
        scratch[i] = std::move(first[i]);
    }

    // The write position never overtakes the read position of the right run,
    // so the right run can be consumed in place.
    size_t from_left = 0;
    size_t from_right = left;
    size_t out = 0;

    while (from_left < left && from_right < count)
    {
        if (first[from_right].coords[k] < scratch[from_left].coords[k])
        {
            first[out++] = std::move(first[from_right++]);
        }
        else
        {
            first[out++] = std::move(scratch[from_left++]);
        }
    }

    while (from_left < left)
    {
        first[out++] = std::move(scratch[from_left++]);
    }

    // Whatever is left of the right run is already in place.
}
