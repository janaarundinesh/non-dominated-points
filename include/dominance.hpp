#pragma once

#include <cstddef>

#include "item.hpp"

// The predicates are defined here rather than in a source file so that the
// compiler can inline them into the comparison loops of every algorithm; they
// are the innermost operation of all of them.

// Dominance: a is greater than or equal to b in every one of the first d
// coordinates and strictly greater in at least one.
inline bool Dominates(const Item& a, const Item& b, size_t d)
{
    bool strict = false;

    for (size_t i = 0; i < d; i++)
    {
        if (a.coords[i] < b.coords[i])
        {
            return false;
        }

        if (a.coords[i] > b.coords[i])
        {
            strict = true;
        }
    }

    return strict;
}

// Weak dominance: a is greater than or equal to b in every one of the first d
// coordinates. Used by FILTER, where the coordinate that was dropped from the
// comparison already supplies the strictness of the dominance relation.
inline bool WeaklyDominates(const Item& a, const Item& b, size_t d)
{
    for (size_t i = 0; i < d; i++)
    {
        if (a.coords[i] < b.coords[i])
        {
            return false;
        }
    }

    return true;
}
