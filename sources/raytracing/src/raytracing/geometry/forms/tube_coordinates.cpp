#include "raytracing/geometry/forms/tube_coordinates.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float4 tubeAngles(const Float4& normal, const Float4& outwards) noexcept
    {
        const auto sine = multiplySub(xxxx(outwards), zzzz(normal), zzzz(outwards) * xxxx(normal));
        const auto cosine = sqrt(max(negativeMultiplyAdd(sine, sine, One<Float4>()), Zero<Float4>()));
        return atan2(
            blend<false, false, true, true>(
                blend<false, true, false, false>(-zzzz(outwards), dot3v(normal, outwards)), cosine
            ),
            blend<false, false, true, true>(blend<false, true, false, false>(xxxx(outwards), yyyy(normal)), sine)
        );
    }

    Float4 tubeCoordinates(const Float4& u, const Float4& angles) noexcept
    {
        const auto v = multiplyAdd(angles, Half<Float4>() * Float4(ReciprocalPi<Float>()), Half<Float4>());
        return blend<false, false, true, true>(blend<false, true, false, false>(u, v), OneW<Float4>());
    }
}
