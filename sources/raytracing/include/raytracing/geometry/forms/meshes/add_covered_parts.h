#pragma once

#include "CutoutMask.h"

#include <primitives.h>
#include <vectorization.h>

#include <vector>

namespace raytracer
{
    // Adds the parts of a facet that its cutouts leave: the facet itself where the mask covers all of it, nothing where
    // it covers none of it, else those of its quarters, again and again (a leaf's outline by smaller parts, its inside
    // by larger ones). A part at the outline counts whole where the mask covers its middle, once it is smaller than
    // leastArea (after a few steps at least, so that small cards keep their outlines) or the steps are used up.
    void addCoveredParts(
        const primitives::Facet& facet, const primitives::FacetTexCoords4& texCoords, const CutoutMask& mask,
        vectorization::Float leastArea, std::vector<primitives::Facet>& parts
    );
}
