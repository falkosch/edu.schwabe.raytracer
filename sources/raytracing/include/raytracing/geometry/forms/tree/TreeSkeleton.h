#pragma once

#include "LaneVectors.h"
#include "TreeBracket.h"
#include "TreeCarriers.h"
#include "TreeStems.h"

#include <vectorization.h>

#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A grown tree before its facets: its trunks and the levels of its branches, and where its leaves are. A fallen
    // one (damageTree) has its roots too
    struct TreeSkeleton
    {
        // The trunks first
        std::vector<TreeStems> levels;
        // What each level's stems grow on, and the leaves
        std::vector<TreeCarriers> carriers;
        TreeCarriers leafCarriers;

        // What was torn out of the ground: the roots, and the earth between them as one thick, short stem
        std::optional<TreeStems> roots;
        std::optional<TreeStems> earth;

        // The fungi on its dead trunks
        std::vector<TreeBracket> brackets;

        // How many leaves it has, and how many of them have withered: the last ones
        ASizeT leafCount{};
        ASizeT deadLeafCount{};
        // Per leaf: where it begins, the way it goes, what its upper side faces, and its length
        LaneVectors leafPoints;
        LaneVectors leafDirections;
        LaneVectors leafNormals;
        LaneVectors::Values leafSizes;

        // How much of the wood's colour is gone where it broke, 0 (fresh) to 1 (grey)
        Float weathered{};

        // Whether TreeParameters::MaxFacets kept branches or leaves from growing
        bool limited{};
    };
}
