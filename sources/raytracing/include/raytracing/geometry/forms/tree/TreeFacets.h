#pragma once

#include <primitives.h>
#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The surface of a tree: the facets of its bark first, then the wood where it broke, the earth that its roots took
    // out of the ground, the fungi on its trunk, and its leaves, the withered ones last
    struct TreeFacets
    {
        std::vector<Float4> vertices;
        std::vector<UInt3> indices;
        // Along a stem v and around it u, once around (v in the same lengths at its base); over a leaf once, v from its
        // base to its tip; over a break once across; over a fungus u along its rim, v from the bark to the rim
        std::vector<primitives::FacetTexCoords4> texCoords;
        ASizeT barkFacets{};
        ASizeT woodFacets{};
        ASizeT earthFacets{};
        ASizeT fungusFacets{};
        ASizeT deadLeafFacets{};
        // TreeSkeleton's
        Float weathered{};
    };
}
