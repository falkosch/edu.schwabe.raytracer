#pragma once

#include <vectorization.h>

namespace primitives
{
    using namespace vectorization;

    // Where a line crosses the torus around the y axis whose tube's center runs at majorRadius around the origin, the
    // tube of tubeRadius (both positive, the tube at most as thick as its way around): the distances of up to two spans
    // inside the tube, as (entry, exit, entry, exit), each without order between the spans and positive infinity where
    // there is none. The line by its point nearest to the origin and its unit direction, the distances from that point.
    Float4 torusCrossings(
        const Float4& nearestPoint, const Float4& direction, const Float4& majorRadius, const Float4& tubeRadius
    ) noexcept;
}
