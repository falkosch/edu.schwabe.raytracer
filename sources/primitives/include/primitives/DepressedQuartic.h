#pragma once

#include <vectorization.h>

namespace primitives
{
    using namespace vectorization;

    // A quartic t^4 + p t^2 + q t + c over the distance along a line that is negative where the line is inside a solid:
    // in up to two spans. Any quartic of a positive t^4 is one of these from the distance on where it has no t^3. Its
    // crossings aren't solved in closed form, which is ill-conditioned in single precision: its extrema tell how many
    // there are and between which distances each lies. The coefficients are the same in all lanes.
    struct DepressedQuartic
    {
        // Its lowest point, the highest one after it and the lowest one after that (lanes x, y, z), or the only
        // extremum, its lowest point, in all lanes
        struct Extrema
        {
            Float4 distances;
            bool single{};
        };

        // The two spans as (entry, exit, entry, exit): the distances of the spans' lowest points and the ways from
        // there to the crossings, one after the other without order between the spans
        struct Crossings
        {
            Float4 lowest;
            Float4 ways;
            Float4::VectorBoolType missed;

            // whether there is none
            [[nodiscard]] bool empty() const noexcept;

            // Their distances along the line (of those missed, any)
            [[nodiscard]] Float4 distances() const noexcept;

            // Their distances after a last step on the solid's own surface, by a function of the place there (zero on
            // the surface) and its slope along the line: it keeps the digits that the quartic's coefficients lose.
            // Positive infinity for those missed.
            [[nodiscard]] Float4 refined(const Float4& values, const Float4& slopes) const noexcept;
        };

        Float4 p;
        Float4 q;
        Float4 c;

        [[nodiscard]] Extrema extrema() const noexcept;

        // The crossings, by its values at the extrema (which the solid's own function gives with more digits than the
        // coefficients) and a distance to either side of 0 that none lies beyond
        [[nodiscard]] Crossings
        crossings(const Extrema& extrema, const Float4& values, const Float4& reach) const noexcept;
    };
}
