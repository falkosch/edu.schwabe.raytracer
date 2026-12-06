#pragma once

#include "SpanList.h"

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Adds a convex solid's span (the distances where the ray's line enters it, x, and leaves it, y; x > y where it
    // misses) with the surfaces there, as Form::findSpans has it: a ray that starts on the solid itself (originId)
    // starts at its exit where the middle of the span isn't ahead (seenCrossing's way), and has no span then, else at
    // its entry, which then lies behind it. A span behind the ray's start or beyond its reach is left out.
    void addConvexSpan(
        const RayCast& rayCast, const Float4& span, Size2::ValueType originId, UInt_32 entrySurface,
        UInt_32 exitSurface, SpanList& spansOut
    ) noexcept;
}
