#pragma once

#include "Form.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Facets that stand for the surface of a finite solid, in its space, counterclockwise as seen from outside: a
    // flat-sided form's own faces and a mesh's facets (without what its cutouts take away), a curved form's between
    // points of its surface, detail steps around a full turn, its edges kept (a cylinder's rims, a rounded box's flat
    // faces). A CSG node's and a CSG layer's are the parts of their operands' facets on their surface (csgFacets). None
    // for the forms that aren't finite solids (a plane, a disc).
    [[nodiscard]] std::vector<Facet> formFacets(const Form& form, ASizeT detail);
}
