#include "raytracing/geometry/forms/convex_span.h"
#include "../../../stdafx.h"

namespace raytracer
{
    void addConvexSpan(
        const RayCast& rayCast, const Float4& span, const Size2::ValueType originId, const UInt_32 entrySurface,
        const UInt_32 exitSurface, SpanList& spansOut
    ) noexcept
    {
        auto entry = x(span);
        const auto exit = y(span);
        if (!(entry <= exit))
        {
            return;
        }
        if (selfOcclusion(rayCast, originId))
        {
            if (entry + exit <= Zero<Float>())
            {
                return;
            }
            entry = NegativeInfinity<Float>();
        }
        if (exit <= Zero<Float>() || entry >= rayCast.maxDistance)
        {
            return;
        }
        spansOut.add(entry, entrySurface, exit, exitSurface);
    }
}
