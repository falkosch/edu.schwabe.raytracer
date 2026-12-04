#pragma once

#include "Goursat.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Facets whose corners lie on the surface, counterclockwise as seen from outside of the solid: in each octant of
    // the box so many around the diagonal and so many rings from there to the octant's sides or the edge of a hole,
    // around * (2 * rings - 1) of them, once more for the inner side where the solid is open. The walls of a closed
    // cavity are left out.
    [[nodiscard]] std::vector<Facet> goursatFacets(const Goursat& goursat, ASizeT around, ASizeT rings);
}
