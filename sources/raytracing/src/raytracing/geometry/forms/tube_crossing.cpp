#include "raytracing/geometry/forms/tube_crossing.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // Around a ray's start, per tube radius: there lies its own crossing, the next one of that facing farther away.
        // A start that is off by e moves the crossing of a grazing ray by up to sqrt(2 e r), for e = 2e-7 and the
        // radius r = 0.005 by a 0.01th of it.
        constexpr auto OwnReach = static_cast<Float>(0.02);
    }

    Float ownTubeCrossing(const Float8& crossings, const bool leaving, const Float tubeRadius) noexcept
    {
        const auto near = abs(crossings) <= Float8(OwnReach * tubeRadius);
        const auto none = Zero<Float8::VectorBoolType>();
        const auto own = leaving ? blend<false, true, false, true, false, true, false, true>(none, near)
                                 : blend<true, false, true, false, true, false, true, false>(none, near);
        return max(blendMasked(Zero<Float8>(), crossings, own));
    }

    Float nearestTubeCrossing(const RayCast& rayCast, const Float8& crossings, const Float start) noexcept
    {
        const auto hidden = blend<false, true, false, true, false, true, false, true>(
            Float8::VectorBoolType(x(frontfaceCulledv(rayCast))), Float8::VectorBoolType(x(backfaceCulledv(rayCast)))
        );
        const auto ahead = crossings > Float8(start);
        return min(blendMasked(Infinity<Float8>(), crossings, andnot(hidden, ahead)));
    }

    Float tubeDistance(const RayCast& rayCast, const Float crossing) noexcept
    {
        const auto crossings = Float4(crossing);
        const auto missed = outOfReach(rayCast, crossings) | (crossings == Infinity<Float4>());
        return x(blendMasked(crossings, Float4(rayCast.maxDistance), missed));
    }
}
