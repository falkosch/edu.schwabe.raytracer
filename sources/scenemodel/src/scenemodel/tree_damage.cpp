#include "scenemodel/tree_damage.h"
#include "../stdafx.h"

#include "scenemodel/random_share.h"

#include <raytracing/geometry/forms/tree/root_plate.h>

#include <algorithm>
#include <cmath>

namespace scenemodel
{
    using raytracer::TreeDamage;
    using raytracer::TreeFall;

    namespace
    {
        // Green wood's weight by its dry one's, a stem's volume by that of the cylinder around it, and the dry
        // weight of conifer wood in kg per cubic metre
        constexpr auto GreenWeight = static_cast<Float>(1.85);
        constexpr auto StemShare = static_cast<Float>(0.45);
        constexpr auto WoodDensity = static_cast<Float>(400);

        // The turning moment of the wind per d^2 h v^2
        constexpr auto Turning = static_cast<Float>(111.7);
        // A chest's height, and how much of the wind a tree without leaves takes
        constexpr auto ChestHeight = static_cast<Float>(1.3);
        constexpr auto BareSail = static_cast<Float>(0.4);
        constexpr auto Bare = static_cast<Float>(0.1);

        // Branches begin to break at 65 km/h (Beaufort 8 to 9), and at a hurricane's wind this share of them has
        constexpr auto TearsFrom = static_cast<Float>(18);
        constexpr auto TearsMost = static_cast<Float>(40);
        constexpr auto MostTorn = static_cast<Float>(0.6);

        // Where a trunk breaks, as a share of its height. An assumption: no measurements found
        constexpr auto LowestBreak = static_cast<Float>(0.1);
        constexpr auto HighestBreak = static_cast<Float>(0.5);

        // The plate of roots and earth by the trunk's radius: a spruce's of 30 cm is 1.4 m wide and 0.3 m deep
        // (Krisans et al. 2022)
        constexpr auto PlateRadius = static_cast<Float>(4.7);
        constexpr auto PlateDepth = static_cast<Float>(2.2);

        // What a tree loses at least that others held as it fell
        constexpr auto LeastTorn = static_cast<Float>(0.15);

        // How many years litter and plants take to cover the earth of a pit. An assumption: the sources tell of
        // mounds and pits that last for centuries, not of how long they stay bare
        constexpr auto LitterYears = static_cast<Float>(6);

        enum Use : UInt_32
        {
            BreakUse = 0x10u,
            TornUse = 0x11u,
        };

        // From 0 to 1 over as many years, slowly at first and at last
        [[nodiscard]] Float growth(const Float years, const Float whole) noexcept
        {
            if (!(years > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto share = years < whole ? years / whole : One<Float>();
            return share * share * (static_cast<Float>(3) - Two<Float>() * share);
        }
    }

    Float decayAfter(const TreeConditionModel& condition, const Float years) noexcept
    {
        return growth(years, condition.yearsToRot);
    }

    CriticalWinds criticalWinds(const TreeModel& tree, const Float decay) noexcept
    {
        const auto height = max(tree.height, static_cast<Float>(1e-3));
        // (a tree of less than some metres has its chest nearer to the ground)
        const auto diameter = Two<Float>() * tree.trunkRadius
            * (One<Float>() - min(ChestHeight / height, static_cast<Float>(0.2)));
        const auto left = One<Float>() - decay;
        const auto sail = decay > Bare ? BareSail : One<Float>();
        const auto turning = Turning * sail * diameter * diameter * height;
        const auto weight = WoodDensity * left * (decay > Zero<Float>() ? One<Float>() : GreenWeight)
            * static_cast<Float>(0.25) * Pi<Float>() * diameter * diameter * height * StemShare;
        const auto strength = tree.condition.strength * static_cast<Float>(1e6) * left;
        return {
            std::sqrt(max(tree.condition.anchorage, Zero<Float>()) * weight / turning),
            std::sqrt(max(strength, Zero<Float>()) * diameter * diameter * diameter * Pi<Float>()
                / (static_cast<Float>(32) * turning))
        };
    }

    Float breakHeight(const UInt_32 seed) noexcept
    {
        return mix(LowestBreak, HighestBreak, randomShare(seed, BreakUse));
    }

    TreeDamage treeDamage(const TreeModel& tree, const TreeChances& chances) noexcept
    {
        const auto& condition = tree.condition;
        const auto& storm = condition.storm;
        TreeDamage damage;
        damage.seed = chances.seed;
        damage.shaded = clamp(condition.shade, Zero<Float>(), One<Float>());
        damage.dried = tree.branches.empty() ? Zero<Float>() : clamp(condition.drought, Zero<Float>(), One<Float>());
        damage.decay = decayAfter(condition, condition.yearsDead);
        damage.fungi = max(condition.fungi, Zero<Float>());
        if (!(storm.speed > Zero<Float>()))
        {
            return damage;
        }
        // how far it had rotted when the storm came
        const auto before = decayAfter(condition, condition.yearsDead - storm.yearsAgo);
        if (before > static_cast<Float>(0.5))
        {
            // hardly more than a pole: the wind passes it by
            return damage;
        }
        const auto winds = criticalWinds(tree, before);
        const auto wind = storm.speed * chances.wind;
        const auto uproots = winds.uproots * std::sqrt(chances.hold);
        const auto snaps = winds.snaps * std::sqrt(chances.strength);
        if (wind >= min(uproots, snaps))
        {
            damage.fall = uproots <= snaps ? TreeFall::Uprooted : TreeFall::Snapped;
            // it died then, if it lived
            damage.decay = decayAfter(condition, max(condition.yearsDead, storm.yearsAgo));
            // from +x: the wind from the west blows that way
            damage.direction = storm.direction - static_cast<Float>(270);
            damage.breakHeight = breakHeight(chances.seed);
            damage.rootRadius = PlateRadius * tree.trunkRadius;
            damage.rootDepth = PlateDepth * tree.trunkRadius;
        }
        damage.tornBranches = clamp(
            MostTorn * (wind - TearsFrom) / (TearsMost - TearsFrom)
            * (Half<Float>() + randomShare(chances.seed, TornUse)), Zero<Float>(), One<Float>()
        );
        return damage;
    }

    TreeDamage heldUp(TreeDamage damage, const TreeConditionModel& condition) noexcept
    {
        damage.fall = TreeFall::Standing;
        damage.decay = decayAfter(condition, condition.yearsDead);
        damage.tornBranches = max(damage.tornBranches, LeastTorn);
        return damage;
    }

    Float crownReach(const TreeModel& tree) noexcept
    {
        return tree.branches.empty() ? Zero<Float>() : max(tree.branches.front().length, Zero<Float>()) * tree.height;
    }

    Float yearsDead(const TreeConditionModel& condition, const TreeDamage& damage) noexcept
    {
        return damage.fall == TreeFall::Standing ? condition.yearsDead
                                                 : max(condition.yearsDead, condition.storm.yearsAgo);
    }

    Float mossAfter(const TreeConditionModel& condition, const Float years) noexcept
    {
        return condition.mossYears > Zero<Float>() ? growth(years, condition.mossYears) : Zero<Float>();
    }

    raytracer::GroundPit groundPit(
        const TreeDamage& damage, const TreeConditionModel& condition, const Float2& foot, const Float size,
        const Float direction
    ) noexcept
    {
        raytracer::GroundPit pit;
        pit.foot = foot;
        pit.radius = damage.rootRadius * size;
        pit.depth = damage.rootDepth * size;
        pit.direction = direction;
        pit.crumbled = One<Float>() - raytracer::earthHeld(damage.decay);
        pit.bare = clamp(One<Float>() - condition.storm.yearsAgo / LitterYears, Zero<Float>(), One<Float>());
        return pit;
    }
}
