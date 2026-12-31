#pragma once

#include "FallingTree.h"
#include "FelledTree.h"
#include "ObjectModel.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <raytracing/geometry/forms/landscape/PlantGrid.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/forms/tree/TreeDamage.h>

#include <optional>
#include <span>
#include <vector>

namespace scenemodel
{
    // How far off the wind's way a tree falls at most, in degrees, and how far its trunk stays from others, in its own
    // radii
    inline constexpr auto FallSpread = static_cast<Float>(35);
    inline constexpr auto TrunkDistance = static_cast<Float>(3);

    // The tree of the model's object of that index if its storm fells it; toLandscape: from the tree's own space into
    // that of the landscape on whose ground it stands
    [[nodiscard]] std::optional<FallingTree>
    fallingTree(const ObjectModel& object, ASizeT index, const MFloat4x4& toLandscape);

    // Fells the trees one after the other on the landscape's ground, beside what stands there and outside its
    // clearings (but those that they stand in themselves), over its edge if need be, and adds their trunks to what
    // others stay away from
    [[nodiscard]] std::vector<FelledTree> fellTrees(
        std::span<const FallingTree> trees, const raytracer::Mesh& ground,
        const raytracer::LandscapeParameters& landscape, raytracer::PlantGrid& standing
    );

    // The damage of a tree that would fall over level ground (treeDamage) as it fell on the landscape's; toTree: from
    // the landscape's space into the tree's
    [[nodiscard]] raytracer::TreeDamage onGround(
        const raytracer::TreeDamage& level, const FelledTree& felled, const TreeConditionModel& condition,
        const MFloat4x4& toTree
    ) noexcept;
}
