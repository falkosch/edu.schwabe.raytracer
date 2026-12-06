#pragma once

#include "CSGLayer.h"
#include "CSGNode.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The facets that stand for a CSG node's surface, in its space, counterclockwise as seen from outside: the parts
    // of its operands' facets (formFacets, of that detail) that lie on it. Those of the first operand outside the
    // second (a union, a difference) or inside it (an intersection), those of the second likewise, a subtracted one's
    // turned around; a plane's are those of a square across the node. A facet that the other operand's surface crosses
    // (told by its corners and a grid of points on it) is cut along the line between its edges' crossings where that
    // surface crosses it straight, else halved at its longest edge and tried again, down to a quarter of a step (pi /
    // detail of the node's largest extent): the edges between the operands keep their place (a lens's rim, a hole's).
    // None for a node that isn't finite.
    [[nodiscard]] std::vector<Facet> csgFacets(const CSGNode& node, ASizeT detail);

    // The same of a CSG layer: the parts of its positives' facets outside its other operands, and of its cutouts'
    // inside a positive and outside the other cutouts, turned around. None for a layer of more than MostFacetedOperands
    // operands: each facet is tested against them all.
    [[nodiscard]] std::vector<Facet> csgFacets(const CSGLayer& layer, ASizeT detail);

    // The most operands of a CSG layer that csgFacets takes
    inline constexpr ASizeT MostFacetedOperands = 64;
}
