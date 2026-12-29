#include "tests/CityPlan.h"
#include "../stdafx.h"

#include <raytracing/common/SeededRandom.h>
#include <raytracing/common/float_array.h>

#include <algorithm>
#include <array>

namespace raytracerui
{
    namespace
    {
        // An area longer than a block is cut by a street, some longer than a short block aren't: large blocks among
        // small ones; the streets' widths by their level
        constexpr auto LongestBlock = static_cast<Float>(5.5);
        constexpr auto LongestShortBlock = static_cast<Float>(3);
        constexpr auto LargeBlocksShare = static_cast<Float>(0.3);
        const std::array StreetWidths = floatArray({1.3, 0.85, 0.7, 0.55});

        // Between the buildings of a block
        constexpr auto AlleyWidth = static_cast<Float>(0.06);
        // Large blocks are parks more often
        constexpr auto ParksShare = static_cast<Float>(0.06);
        constexpr auto LargeParksShare = static_cast<Float>(0.3);

        constexpr auto LampDistance = static_cast<Float>(2.2);
        // From the street's edge onto the sidewalk
        constexpr auto LampOffset = static_cast<Float>(0.05);

        constexpr auto TreesPerArea = 14;

        enum Parts : UInt_32
        {
            StreetsPart,
            BlocksPart,
            TreesPart
        };

        // The area's two parts beside a gap of the width across its longer side (or the asked one)
        struct Cut
        {
            CityPlan::Area before;
            CityPlan::Area gap;
            CityPlan::Area after;
        };

        [[nodiscard]] Cut cut(const CityPlan::Area& area, const bool acrossX, const Float share, const Float width)
        {
            const auto axis = acrossX ? 0 : 1;
            const auto from = area.least[axis] + (area.size()[axis] - width) * share;
            const auto to = from + width;
            const auto at = [&](const Float2& point, const Float value)
            { return acrossX ? Float2(value, y(point)) : Float2(x(point), value); };
            return {
                {area.least, at(area.most, from)},
                {at(area.least, from), at(area.most, to)},
                {at(area.least, to), area.most}
            };
        }

        void cutStreets(CityPlan& plan, const CityPlan::Area& area, const int level, SeededRandom& random)
        {
            const auto size = area.size();
            const auto length = max(size);
            if (length <= LongestShortBlock || (length <= LongestBlock && random.chance(LargeBlocksShare)))
            {
                plan.blocks.push_back(area);
                return;
            }
            const auto acrossX = x(size) >= y(size);
            // the main avenue through the middle
            const auto share = level == 0 ? Half<Float>() : random.between(0.32, 0.68);
            const auto width = StreetWidths[static_cast<ASizeT>(min(level, static_cast<int>(StreetWidths.size()) - 1))];
            const auto parts = cut(area, acrossX, share, width);
            plan.streets.push_back({parts.gap, !acrossX, level});
            cutStreets(plan, parts.before, level + 1, random);
            cutStreets(plan, parts.after, level + 1, random);
        }

        void cutLots(CityPlan& plan, const CityPlan::Area& area, const Float longest, SeededRandom& random)
        {
            const auto size = area.size();
            if (max(size) <= longest)
            {
                plan.lots.push_back(area);
                return;
            }
            const auto parts = cut(area, x(size) >= y(size), random.between(0.38, 0.62), AlleyWidth);
            cutLots(plan, parts.before, longest, random);
            cutLots(plan, parts.after, longest, random);
        }

        void placeLamps(CityPlan& plan)
        {
            for (const auto& [area, alongX, level] : plan.streets)
            {
                const auto along = alongX ? 0 : 1;
                const auto length = area.size()[along];
                const auto count = max(1, static_cast<int>(length / LampDistance));
                for (auto index = 0; index < 2 * count; ++index)
                {
                    // on both sides in turn
                    const auto side = (index & 1) != 0;
                    const auto distance =
                        length * (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(2 * count);
                    const auto edge = side ? area.most[1 - along] + LampOffset : area.least[1 - along] - LampOffset;
                    const auto inwards = side ? NegativeOne<Float>() : One<Float>();
                    const auto place = area.least[along] + distance;
                    const auto position = alongX ? Float2(place, edge) : Float2(edge, place);
                    // none in the mouth of another street
                    if (std::ranges::none_of(
                            plan.streets, [&](const auto& street) { return street.area.contains(position); }
                        ))
                    {
                        plan.lamps.push_back(
                            {position, alongX ? Float2(Zero<Float>(), inwards) : Float2(inwards, Zero<Float>()), level}
                        );
                    }
                }
            }
        }

        // Trees at random places of the park, each kept if it is far enough from those before
        void plantTrees(CityPlan& plan, const CityPlan::Area& park, SeededRandom random)
        {
            const auto first = static_cast<std::ptrdiff_t>(plan.trees.size());
            const auto size = park.size();
            const auto attempts = static_cast<int>(x(size) * y(size) * static_cast<Float>(TreesPerArea));
            for (auto attempt = 0; attempt < attempts; ++attempt)
            {
                const auto radius = random.between(0.07, 0.16);
                const auto ground = park.inset(radius);
                const auto u = random.next();
                const auto position = ground.least + ground.size() * Float2(u, random.next());
                if (std::ranges::all_of(
                        plan.trees.begin() + first, plan.trees.end(),
                        [&](const auto& tree) { return length(tree.position - position) >= tree.radius + radius; }
                    ))
                {
                    plan.trees.push_back({position, radius});
                }
            }
        }
    }

    Float2 CityPlan::Area::size() const noexcept
    {
        return most - least;
    }

    Float2 CityPlan::Area::middle() const noexcept
    {
        return Half<Float2>() * (least + most);
    }

    bool CityPlan::Area::contains(const Float2& point) const noexcept
    {
        return allTrue(point >= least & point <= most);
    }

    CityPlan::Area CityPlan::Area::inset(const Float margin) const noexcept
    {
        return {least + Float2(margin), most - Float2(margin)};
    }

    CityPlan CityPlan::of(const UInt_32 seed)
    {
        CityPlan plan;
        const SeededRandom random{seed};
        auto streets = random.part(StreetsPart);
        cutStreets(plan, {Float2(-HalfSize), Float2(HalfSize)}, 0, streets);

        const auto blocks = random.part(BlocksPart);
        for (auto index = Zero<ASizeT>(); index < plan.blocks.size(); ++index)
        {
            auto block = blocks.part(static_cast<UInt_32>(index));
            const auto ground = plan.blocks[index].inset(SidewalkWidth);
            if (block.chance(max(ground.size()) > LongestShortBlock ? LargeParksShare : ParksShare))
            {
                plan.parks.push_back(ground);
                plantTrees(plan, ground, block.part(TreesPart));
                continue;
            }
            cutLots(plan, ground, block.between(0.8, 1.5), block);
        }
        placeLamps(plan);
        return plan;
    }
}
