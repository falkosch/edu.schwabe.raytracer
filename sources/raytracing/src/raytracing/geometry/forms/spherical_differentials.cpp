#include "raytracing/geometry/forms/spherical_differentials.h"
#include "../../../stdafx.h"

namespace raytracer
{
    SurfaceDifferentials sphericalDifferentials(const Float4& fromCenter, const Float curvature) noexcept
    {
        // u is the azimuth atan2(x, z) over a full turn: its gradient (z, 0, -x) per the squared distance from the
        // axis. v is the angle from -y over half a turn, whose gradient is the upwards tangent of the sphere through
        // the point per its radius: (y direction less its part along the way from the center) per its length, the sine.
        const auto way = zeroW(fromCenter);
        const auto squaredRadius = max(dot3v(way, way), Epsilon<Float4>() * Epsilon<Float4>());
        const auto height = yyyy(way);
        const auto squaredFromAxis =
            max(squaredRadius - height * height, Epsilon<Float4>() * Epsilon<Float4>() * squaredRadius);
        const auto turned = swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X, VectorIndices::W>(way)
            * Float4(One<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>());
        const auto upwards = OneY<Float4>() - way * height / squaredRadius;
        const auto perHalfTurn = Float4(ReciprocalPi<Float>());
        return {
            Half<Float4>() * perHalfTurn * turned / squaredFromAxis, perHalfTurn * upwards / sqrt(squaredFromAxis),
            curvature
        };
    }
}
