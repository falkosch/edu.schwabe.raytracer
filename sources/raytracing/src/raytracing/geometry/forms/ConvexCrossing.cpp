#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "../../../stdafx.h"

#include <limits>

namespace raytracer
{
    namespace
    {
        // Per lane of a span (the entry, the exit): the least distance ahead of the ray's start. An entry may lie at
        // the start (the solid touches the surface the ray leaves), an exit there is behind.
        const Float4 Ahead{Zero<Float>(), std::numeric_limits<Float>::min(), Zero<Float>(), Zero<Float>()};

        const Float4::VectorBoolType EntryLane{
            MaskAll<Float4::BoolType>(), Zero<Float4::BoolType>(), Zero<Float4::BoolType>(), Zero<Float4::BoolType>()
        };
    }

    ConvexCrossing
    seenCrossing(const RayCast& rayCast, const Float4& span, const Size2::ValueType originId) noexcept
    {
        const auto leaving = span + yxwz(span) <= Zero<Float4>();
        const auto startsThere =
            convert<Float4::VectorBoolType>(selfOcclusion(rayCast, originId)) & (EntryLane | leaving);
        // (no reach: NaN, which nothing is beyond)
        const auto hidden = yxwz(rayCast.cullingMask) | startsThere | (span >= Float4(rayCast.maxDistance));
        const auto crossesAhead = (xxxx(span) <= yyyy(span)) & (span >= Ahead);

        // the entry comes first where both are seen
        const auto seenSides = isNegative(andnot(hidden, crossesAhead)) & 3;
        if (seenSides == 0)
        {
            return {rayCast.maxDistance, ConvexCrossing::Entry};
        }
        const auto seesEntry = (seenSides & 1) != 0;
        return {
            x(select(seesEntry, span, yyyy(span))), seesEntry ? ConvexCrossing::Entry : ConvexCrossing::Exit
        };
    }
}
