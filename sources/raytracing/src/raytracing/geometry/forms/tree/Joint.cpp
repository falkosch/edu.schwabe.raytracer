#include "raytracing/geometry/forms/tree/Joint.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/tree/RingSpan.h"
#include "raytracing/geometry/forms/tree/lane_directions.h"
#include "raytracing/common/lane_random.h"

namespace raytracer
{
    namespace
    {
        constexpr UInt_32 PlaceUse = 0x21u;

        // How far off its even place each goes at random, in the distance between two; those of a whorl stay together
        constexpr auto Scatter = static_cast<Float>(0.3);
        constexpr auto WhorlScatter = static_cast<Float>(0.05);
    }

    Joint::Joint(
        const TreeStems& stems, const Sprouts& sprouts, const ASizeT first, const UInt_32 perWhorlIn, const Float bare
    ) noexcept
    {
        const auto perWhorl = Float8(static_cast<Float>(max(perWhorlIn, One<UInt_32>())));
        const auto stem = sprouts.stemsAt(first);
        const auto number = sprouts.numbersAt(first);
        node = floor(number / perWhorl);
        inWhorl = number - node * perWhorl;
        const auto nodes = floor((sprouts.countsAt(first) + perWhorl - One<Float8>()) / perWhorl);
        const auto scatter = Float8(perWhorlIn > One<UInt_32>() ? WhorlScatter : Scatter);
        const auto share = clamp(
            (node + Half<Float8>() + scatter * laneVariation(sprouts.seedsAt(first), PlaceUse)) / nodes, Zero<Float8>(),
            One<Float8>()
        );
        const auto start = gather(stems.getStarts().data(), stem);
        const auto from = max(start, Float8(bare));
        place = from + (One<Float8>() - from) * share;
        fromTip = clamp((One<Float8>() - place) / Float8(One<Float>() - bare), Zero<Float8>(), One<Float8>());

        // the segment that it lies in
        const auto [low, high, within, lowNumber] = RingSpan(
            stems, stem, clamp((place - start) / (One<Float8>() - start), Zero<Float8>(), One<Float8>())
        );
        const auto lowPoint = stems.getPoints().gathered(low);
        const auto highPoint = stems.getPoints().gathered(high);
        point = mix(lowPoint, highPoint, within);
        along = normalize(highPoint - lowPoint);
        const auto beside = stems.getUppers().gathered(low);
        upper = across(beside, along, beside);
        radius = mix(gather(stems.getRingRadii().data(), low), gather(stems.getRingRadii().data(), high), within);
        stemRadius = gather(stems.getRadii().data(), stem);
        stemLength = gather(stems.getLengths().data(), stem);
    }
}
