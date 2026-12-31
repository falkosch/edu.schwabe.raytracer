#pragma once

#include "LaneVectors.h"
#include "TreeStems.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A grown tree before its facets: its trunks and the levels of its branches, and where its leaves are
    struct TreeSkeleton
    {
        // The trunks first
        std::vector<TreeStems> levels;

        ASizeT leafCount{};
        // Per leaf: where it begins, the way it goes, what its upper side faces, and its length
        LaneVectors leafPoints;
        LaneVectors leafDirections;
        LaneVectors leafNormals;
        LaneVectors::Values leafSizes;

        // Whether TreeParameters::MaxFacets kept branches or leaves from growing
        bool limited{};
    };
}
