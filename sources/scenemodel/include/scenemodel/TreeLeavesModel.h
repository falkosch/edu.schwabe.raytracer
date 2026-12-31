#pragma once

#include <raytracing/geometry/forms/tree/BranchArrangement.h>
#include <raytracing/geometry/forms/tree/LeafShape.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The leaves on a tree's last level of branches (raytracer::TreeLeaves), on the trunk where it has none. Their
    // colour is their material's, TreeModel::LeavesMaterial among the object's meshMaterials
    struct TreeLeavesModel
    {
        raytracer::LeafShape shape{raytracer::LeafShape::Oval};
        // How many grow on one branch at most; 0: bare
        int count{34};
        // The share of them that is there: the others have fallen, 0 (winter) to 1
        Float share{One<Float>()};
        raytracer::BranchArrangement arrangement{raytracer::BranchArrangement::Around};
        // The share of the branch without leaves, from its base, 0 to 1
        Float bare{static_cast<Float>(0.1)};
        // Their length, and their width as a share of it
        Float size{static_cast<Float>(0.18)};
        Float sizeVariation{static_cast<Float>(0.2)};
        Float width{static_cast<Float>(0.7)};
        // The angle between them and their branch, in degrees
        Float angle{static_cast<Float>(50)};
        Float angleVariation{static_cast<Float>(15)};
        // As the branches': -1 hangs straight down
        Float bend{static_cast<Float>(-0.2)};
        // How far they turn their upper sides to the sky: 0 as they grow around the branch, 1 all of them
        Float facing{static_cast<Float>(0.6)};

        [[nodiscard]] bool operator==(const TreeLeavesModel&) const = default;
    };
}
