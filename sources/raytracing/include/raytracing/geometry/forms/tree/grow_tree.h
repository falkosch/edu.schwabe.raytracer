#pragma once

#include "TreeParameters.h"
#include "TreeSkeleton.h"

namespace raytracer
{
    // Grows a tree by the model of Weber and Penn 1995: trunks, branches on them, branches on those, and leaves on the
    // last ones. Every part draws from a seed of its own, which comes from the part that carries it and its number
    // there, so that an edit changes what it says and draws the rest no other numbers. No more of them than so many
    // facets take: where there would be more, each level grows fewer
    [[nodiscard]] TreeSkeleton
    growTree(const TreeParameters& parameters, ASizeT mostFacets = TreeParameters::MaxFacets);
}
