#include "raytracing/geometry/forms/tree/grow_brackets.h"
#include "../../../../stdafx.h"

#include "raytracing/common/lane_random.h"
#include "raytracing/geometry/forms/tree/RingSpan.h"

#include <shading/sampling.h>

namespace raytracer
{
    namespace
    {
        // The seeds and uses of their random numbers
        constexpr UInt_32 BracketsUse = 0x30u;
        constexpr UInt_32 CountUse = 0x1u;
        constexpr UInt_32 GroupUse = 0x2u;
        constexpr UInt_32 PlaceUse = 0x3u;
        constexpr UInt_32 TurnUse = 0x4u;
        constexpr UInt_32 SizeUse = 0x5u;
        constexpr UInt_32 StepUse = 0x6u;
        constexpr UInt_32 AsideUse = 0x7u;
        constexpr UInt_32 ThicknessUse = 0x8u;

        // The share of the wood's density that is lost when the first ones show, when all have come and when they are
        // as large as they get
        constexpr auto FirstDecay = static_cast<Float>(0.05);
        constexpr auto AllDecay = static_cast<Float>(0.3);
        constexpr auto LargestDecay = static_cast<Float>(0.5);

        // Their radii in m, small ones more frequent; none is wider than its trunk carries, by the trunk's radius
        constexpr auto SmallestRadius = static_cast<Float>(0.03);
        constexpr auto LargestRadius = static_cast<Float>(0.14);
        constexpr auto WidestShare = static_cast<Float>(0.6);
        constexpr auto LeastRadius = static_cast<Float>(0.01);

        constexpr UInt_32 MostInGroup = 6;

        // The most on a tree: more would be more facets than its leaves have
        constexpr auto MostBrackets = static_cast<Float>(20000);

        // Up to which height of its direction a trunk lies
        constexpr auto Lying = static_cast<Float>(0.7);

        [[nodiscard]] Float randomOf(const UInt_32 seed, const UInt_32 use) noexcept
        {
            return x1(laneRandom(UInt8_32(seed), use));
        }

        [[nodiscard]] Float lengthOf(const TreeStems& stems, const ASizeT stem) noexcept
        {
            auto length = Zero<Float>();
            for (auto ring = Zero<ASizeT>(); ring < stems.getSegments(); ++ring)
            {
                const auto at = stem + ring * stems.getStride();
                length += distance3(stems.getPoints().one(at), stems.getPoints().one(at + stems.getStride()));
            }
            return length;
        }

        // The bracket at a place along the trunk, on the side of its outline that is next to an angle from its upper
        // side: its group's turn, or the flank there of one that lies, and as far aside as it is from its group. The
        // outline is a polygon: the round begins behind the side's middle, deep enough for a wide one's ends to reach
        // the sides next to it
        [[nodiscard]] TreeBracket bracketAt(
            const TreeStems& trunks, const ASizeT stem, const Float place, const Float turn, const Float aside,
            const Float largest, const Float thickness
        ) noexcept
        {
            const auto [low, high, within, lowNumber] = RingSpan(trunks, Int8(static_cast<Int>(stem)), Float8(place));
            const auto from = static_cast<ASizeT>(low[Zero<ASizeT>()]);
            const auto to = static_cast<ASizeT>(high[Zero<ASizeT>()]);
            const auto share = Float4(x1(within));
            const auto middle = mix(trunks.getPoints().one(from), trunks.getPoints().one(to), share);
            const auto direction = normalize3(
                mix(trunks.getDirections().one(from), trunks.getDirections().one(to), share)
            );
            const auto upper = normalize3(mix(trunks.getUppers().one(from), trunks.getUppers().one(to), share));
            const auto across = cross3(direction, upper);
            const auto trunkRadius = mix(trunks.getRingRadii()[from], trunks.getRingRadii()[to], x1(share));

            const auto perSide = Two<Float>() * Pi<Float>() / static_cast<Float>(trunks.getSides());
            auto angle = turn + aside;
            const auto up = OneY<Float4>();
            if (std::abs(y(direction)) < Lying)
            {
                // one of its two flanks, by the half of the round that the angle is in
                const auto flank = normalize3(cross3(direction, up));
                angle = vectorization::atan2(dot3(flank, upper), dot3(flank, across));
                angle += aside + (turn < Pi<Float>() ? Zero<Float>() : Pi<Float>());
            }
            angle = (std::floor(angle / perSide) + Half<Float>()) * perSide;
            const auto out = upper * Float4(vectorization::cos(angle)) + across * Float4(vectorization::sin(angle));

            TreeBracket bracket;
            bracket.radius = min(largest, WidestShare * trunkRadius);
            bracket.thickness = thickness * bracket.radius;
            bracket.outwards = normalize3(out - up * Float4(dot3(out, up)));
            const auto halfSide = trunkRadius * vectorization::sin(Half<Float>() * perSide);
            const auto beyond = bracket.radius - halfSide;
            const auto depth = static_cast<Float>(0.05) * bracket.radius
                + (beyond > Zero<Float>() ? beyond * std::tan(perSide) : Zero<Float>());
            bracket.middle = middle + out * Float4(trunkRadius * vectorization::cos(Half<Float>() * perSide))
                - bracket.outwards * Float4(depth);
            bracket.middle = blend<false, false, false, true>(bracket.middle, OneW<Float4>());
            return bracket;
        }
    }

    std::vector<TreeBracket> growBrackets(const TreeStems& trunks, const TreeDamage& damage)
    {
        std::vector<TreeBracket> brackets;
        const auto grown = clamp((damage.decay - FirstDecay) / (AllDecay - FirstDecay), Zero<Float>(), One<Float>());
        const auto perLength = damage.fungi * grown;
        if (!(perLength > Zero<Float>()))
        {
            return brackets;
        }
        const auto age = clamp(damage.decay / LargestDecay, Zero<Float>(), One<Float>());
        const auto seed = shading::deriveSeed(damage.seed, BracketsUse);
        for (auto stem = Zero<ASizeT>(); stem < trunks.getCount(); ++stem)
        {
            const auto stemSeed = shading::deriveSeed(seed, static_cast<UInt_32>(stem));
            const auto length = lengthOf(trunks, stem);
            if (!(length > Zero<Float>()))
            {
                continue;
            }
            const auto count = static_cast<UInt_32>(
                min(perLength * length, MostBrackets / static_cast<Float>(trunks.getCount()))
                + randomOf(stemSeed, CountUse)
            );
            auto group = Zero<UInt_32>();
            for (auto placed = Zero<UInt_32>(); placed < count; ++group)
            {
                const auto groupSeed = shading::deriveSeed(stemSeed, group + One<UInt_32>());
                const auto wanted = static_cast<Float>(MostInGroup) * randomOf(groupSeed, GroupUse);
                const auto members = min(One<UInt_32>() + static_cast<UInt_32>(wanted), count - placed);
                placed += members;
                // (more of them low, where the wood is damp)
                auto along = length * mix(
                    static_cast<Float>(0.02), static_cast<Float>(0.92),
                    sqr(randomOf(groupSeed, PlaceUse))
                ) + LargestRadius;
                const auto turn = Two<Float>() * Pi<Float>() * randomOf(groupSeed, TurnUse);
                for (auto member = Zero<UInt_32>(); member < members; ++member)
                {
                    const auto own = shading::deriveSeed(groupSeed, member);
                    const auto size = vectorization::pow(randomOf(own, SizeUse), OneHalf<Float>());
                    const auto radius =
                        mix(static_cast<Float>(0.4), One<Float>(), age) * mix(SmallestRadius, LargestRadius, size);
                    if (along >= static_cast<Float>(0.97) * length)
                    {
                        break;
                    }
                    // (each a little to the side of the one below it, but on the same flank)
                    const auto aside = randomOf(own, AsideUse) - Half<Float>();
                    const auto bracket = bracketAt(
                        trunks, stem, along / length, turn, aside, radius,
                        mix(static_cast<Float>(0.35), static_cast<Float>(0.7), randomOf(own, ThicknessUse))
                    );
                    if (bracket.radius >= LeastRadius)
                    {
                        brackets.push_back(bracket);
                    }
                    along += radius * mix(One<Float>(), static_cast<Float>(2.2), randomOf(own, StepUse));
                }
            }
        }
        return brackets;
    }
}
