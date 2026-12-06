#pragma once

#include "Lathe.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Facets whose corners lie on the lathe's surface, counterclockwise as seen from outside of the solid: each segment
    // of its profile turned in so many steps around the axis, two facets per step (one where an end lies on the axis)
    [[nodiscard]] std::vector<Facet> latheFacets(const Lathe& lathe, ASizeT around);
}
