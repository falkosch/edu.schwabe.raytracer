#pragma once

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The crossing of a convex solid's surface that a ray sees: where it enters the solid (a front face) or where it
    // leaves it (a back face)
    struct ConvexCrossing
    {
        static constexpr ASizeT Entry = 0;
        static constexpr ASizeT Exit = 1;

        // The ray's maxDistance where it sees neither, as the forms' tests have it
        Float distance;
        ASizeT side;
    };

    // The crossing the ray sees of its span in a convex solid (the distances along it where it enters, x, and where it
    // leaves the solid, y; x > y where it misses): the entry unless it lies behind the ray's start, front faces are
    // culled or the ray starts there, else the exit unless it lies behind, back faces are culled or the ray starts
    // there. A ray that starts on the solid itself (originId) starts at one of the two, at the exit where the middle of
    // the span isn't ahead: that tells it by the solid's shape, not by an epsilon.
    [[nodiscard]] ConvexCrossing
    seenCrossing(const RayCast& rayCast, const Float4& span, Size2::ValueType originId) noexcept;
}
