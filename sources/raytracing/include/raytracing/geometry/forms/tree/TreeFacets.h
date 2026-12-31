#pragma once

#include <primitives.h>
#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The surface of a tree: the facets of its bark first, then those of its leaves
    struct TreeFacets
    {
        std::vector<Float4> vertices;
        std::vector<UInt3> indices;
        // Along a stem v and around it u, once around (v in the same lengths at its base); over a leaf once, v from its
        // base to its tip
        std::vector<primitives::FacetTexCoords4> texCoords;
        ASizeT barkFacets{};
    };
}
