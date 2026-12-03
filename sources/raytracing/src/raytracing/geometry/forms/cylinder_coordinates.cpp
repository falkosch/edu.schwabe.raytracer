#include "raytracing/geometry/forms/cylinder_coordinates.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float4 cylinderSideCoordinates(const Float4& point) noexcept
    {
        // the azimuth from -z towards +x: the angle of the point (-z, x)
        const auto azimuths = atan2(-zzzz(point), xxxx(point));
        const auto coordinates = blend<false, true, false, false>(
            (azimuths + Float4(Pi<Float>())) * Float4(ReciprocalPi<Float>()), One<Float4>() + yyyy(point)
        );
        return blend<false, false, true, true>(Half<Float4>() * coordinates, OneW<Float4>());
    }

    Float4 cylinderCapCoordinates(const Float4& point, const Float4& normal, const Float4& radius) noexcept
    {
        const auto upwards = select(yyyy(normal) < Zero<Float4>(), NegativeOne<Float4>(), One<Float4>());
        const auto coordinates = One<Float4>()
            + blend<false, true, false, false>(xxxx(point), -upwards * zzzz(point)) / max(radius, Epsilon<Float4>());
        return blend<false, false, true, true>(Half<Float4>() * coordinates, OneW<Float4>());
    }
}
