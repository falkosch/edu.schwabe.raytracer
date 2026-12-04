#pragma once

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Which crossing of a ray with a closed tube it hits, where it may enter and leave the tube several times. Its
    // crossings stand in pairs of lanes, the entries (front faces) in the even ones and the exits (back faces) in the
    // odd ones, in any order, some of them possibly twice, positive infinity where there is none.

    // Where a ray begins that starts on the tube itself: at the crossing there, whose facing follows from how the ray
    // runs (leaving the tube or not), the farthest one of that facing within a small part of the tube's radius (per the
    // ray's unit of distance) around its start, the way that the rounding of the start moves it at most. The start, 0,
    // where there is none ahead.
    [[nodiscard]] Float ownTubeCrossing(const Float8& crossings, bool leaving, Float tubeRadius) noexcept;

    // The nearest crossing beyond the start whose face isn't culled, positive infinity where there is none
    [[nodiscard]] Float nearestTubeCrossing(const RayCast& rayCast, const Float8& crossings, Float start) noexcept;

    // Such a crossing as the distance of a form's test: the ray's maxDistance where there is none within it
    [[nodiscard]] Float tubeDistance(const RayCast& rayCast, Float crossing) noexcept;
}
