#include "scenemodel/falling_trees.h"
#include "../stdafx.h"

#include "scenemodel/tree_damage.h"

#include <raytracing/geometry/forms/landscape/find_fall.h>
#include <raytracing/geometry/forms/landscape/ground_at.h>
#include <raytracing/geometry/forms/landscape/outline_distances.h>

#include <algorithm>

namespace scenemodel
{
    using raytracer::TreeDamage;
    using raytracer::TreeFall;

    namespace
    {
        constexpr auto Degrees = static_cast<Float>(180);

        // The way of the angle in degrees from +x towards +z, and the angle of a way
        [[nodiscard]] Float4 wayOf(const Float direction) noexcept
        {
            const auto angle = direction * Pi<Float>() / Degrees;
            return Float4(vectorization::cos(angle), Zero<Float>(), vectorization::sin(angle), Zero<Float>());
        }

        [[nodiscard]] Float directionOf(const Float4& way) noexcept
        {
            return vectorization::atan2(x(way), z(way)) * Degrees / Pi<Float>();
        }
    }

    std::optional<FallingTree>
    fallingTree(const ObjectModel& object, const ASizeT index, const MFloat4x4& toLandscape)
    {
        const auto& tree = object.form.tree;
        const auto damage = treeDamage(tree, TreeChances{.seed = static_cast<UInt_32>(tree.seed)});
        if (damage.fall == TreeFall::Standing)
        {
            return std::nullopt;
        }
        const auto way = toLandscape * wayOf(damage.direction);
        // (a landscape or a tree scaled to nothing)
        const auto size = length3(way);
        if (!(size > Zero<Float>()) || !(size <= std::numeric_limits<Float>::max()))
        {
            return std::nullopt;
        }
        FallingTree falling;
        falling.object = index;
        falling.length = tree.height * size;
        falling.crownRadius = crownReach(tree) * size;
        falling.distance = TrunkDistance * tree.trunkRadius * size;
        falling.direction = directionOf(way);
        const auto foot = toLandscape * OneW<Float4>();
        falling.pit.foot = Float2(x(foot), z(foot));
        if (damage.fall == TreeFall::Uprooted)
        {
            falling.pit = groundPit(damage, tree.condition, falling.pit.foot, size, falling.direction);
        }
        return falling;
    }

    std::vector<FelledTree> fellTrees(
        const std::span<const FallingTree> trees, const raytracer::Mesh& ground,
        const raytracer::LandscapeParameters& landscape, raytracer::PlantGrid& standing
    )
    {
        std::vector<FelledTree> felled;
        for (const auto& tree : trees)
        {
            const auto atX = x(tree.pit.foot);
            const auto atZ = y(tree.pit.foot);
            const auto under = raytracer::groundAt(ground, atX, atZ);
            if (!under)
            {
                continue;
            }
            auto& each = felled.emplace_back();
            each.tree = tree;
            each.foot = Float4(atX, under->first, atZ, One<Float>());
            auto clearings = landscape.clearings;
            std::erase_if(clearings, [&](const raytracer::LevelClearing& clearing)
            {
                return !clearing.outline.empty()
                    && x1(raytracer::outlineDistances(clearing.outline, Float8(atX), Float8(atZ))) <= clearing.margin;
            });
            each.place = raytracer::findFall(
                ground, landscape.size, clearings, standing, each.foot, tree.length, tree.crownRadius, tree.distance,
                tree.direction, FallSpread, true
            );
            if (each.place)
            {
                each.tree.pit.direction = each.place->direction;
                standing.addLine(each.foot, each.place->direction, tree.length, tree.distance);
            }
        }
        return felled;
    }

    TreeDamage onGround(
        const TreeDamage& level, const FelledTree& felled, const TreeConditionModel& condition,
        const MFloat4x4& toTree
    ) noexcept
    {
        if (!felled.place)
        {
            return heldUp(level, condition);
        }
        const auto slope = felled.place->slope * Pi<Float>() / Degrees;
        const auto rise = vectorization::sin(slope) / vectorization::cos(slope);
        const auto way = toTree * (wayOf(felled.place->direction) + OneY<Float4>() * Float4(rise));
        auto damage = level;
        damage.direction = directionOf(way);
        damage.groundSlope = vectorization::atan2(length(Float2(x(way), z(way))), y(way)) * Degrees / Pi<Float>();
        return damage;
    }
}
