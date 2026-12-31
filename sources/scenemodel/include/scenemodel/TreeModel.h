#pragma once

#include "TreeBranchesModel.h"
#include "TreeConditionModel.h"
#include "TreeLeavesModel.h"

#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/forms/tree/CrownShape.h>
#include <raytracing/geometry/forms/tree/TreeParameters.h>
#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // A tree, a bush, a fern or a tuft of grass that a seed generates (raytracer::growTree): it stands on y = 0 around
    // the y axis, its roots a little below. The object's material is its bark, one of the name LeavesMaterial among
    // its meshMaterials its leaves' (green and thin without it); those of a dead one, the wood where a tree broke and
    // the earth on the roots of one that fell have names of their own. The defaults are a broadleaf; tree_presets.h
    // has more kinds to start from, with their materials
    struct TreeModel
    {
        static constexpr auto* LeavesMaterial = raytracer::Mesh::TreeLeavesMaterial;
        static constexpr auto* DeadLeavesMaterial = raytracer::Mesh::TreeDeadLeavesMaterial;
        static constexpr auto* WoodMaterial = raytracer::Mesh::TreeWoodMaterial;
        static constexpr auto* EarthMaterial = raytracer::Mesh::TreeEarthMaterial;
        static constexpr auto* FungiMaterial = raytracer::Mesh::TreeFungiMaterial;

        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        // The most of its counts, more than any tree gets (raytracer::TreeParameters::MaxFacets), and of its forks,
        // each of which doubles the trunks
        static constexpr int MaxCount = 1 << 30;
        static constexpr int MaxForks = 24;

        // The most facets around and along a trunk
        static constexpr int MaxDetail = static_cast<int>(raytracer::TreeParameters::MaxDetail);

        // Another tree of the kind
        int seed{1};
        // The trunk's length and its radius at the ground (above 0), and how much wider it gets there, as a share of it
        Float height{static_cast<Float>(9)};
        Float trunkRadius{static_cast<Float>(0.2)};
        Float flare{static_cast<Float>(0.5)};
        // How many trunks rise from the ground (1 or more), how much shorter than the first the others may be, and how
        // far they lean from upright, in degrees
        int stems{1};
        Float stemVariation{static_cast<Float>(0.3)};
        Float lean{};
        Float leanVariation{};
        // How often each trunk divides in two, and the angle between the two
        int forks{1};
        Float forkAngle{static_cast<Float>(35)};
        // As the branches'
        Float bend{static_cast<Float>(0.3)};
        Float wobble{static_cast<Float>(25)};
        raytracer::CrownShape crown{raytracer::CrownShape::Sphere};
        // How much thinner a shorter branch is: the exponent of its length's share of the length of what carries it
        Float thinning{static_cast<Float>(1.2)};
        // From the trunk's branches to the twigs
        std::vector<TreeBranchesModel> branches{limbsAndTwigs()};
        TreeLeavesModel leaves;
        // The facets around and along a trunk (1 to MaxDetail), half as many on each level of branches after it
        int detail{16};
        // What it went through since it grew
        TreeConditionModel condition;

        [[nodiscard]] bool operator==(const TreeModel&) const = default;

    private:
        // The two levels of a broadleaf's branches
        [[nodiscard]] static std::vector<TreeBranchesModel> limbsAndTwigs();
    };
}
