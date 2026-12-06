#pragma once

#include "SpanList.h"

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Adds the spans of a solid that a ray's line may enter and leave several times, by its crossings as
    // tube_crossing.h has them: the entries in the even lanes and the exits in the odd ones, in any order, some of them
    // possibly twice, positive infinity where there is none; all of the line's, behind its start too. Those up to the
    // start (ownTubeCrossing: the ray's own crossing where it starts on the solid, else 0) lie behind it: a span that
    // ends there is left out, one that begins there begins behind the ray. Spans beyond its reach are left out too.
    void addTubeSpans(const RayCast& rayCast, const Float8& crossings, Float start, SpanList& spansOut) noexcept;

    // The same for a solid whose crossings take two sets of lanes
    void addTubeSpans(
        const RayCast& rayCast, const Float8& crossings, const Float8& moreCrossings, Float start, SpanList& spansOut
    ) noexcept;
}
