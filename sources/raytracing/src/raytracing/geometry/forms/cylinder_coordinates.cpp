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

    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Float4 aroundAxisGradient(const Float4& point) noexcept
    {
        // the azimuth's, atan2(x, -z) over a full turn: (-z, 0, x) per the squared distance from the axis
        const auto across = point * Across;
        const auto squaredDistance = max(dot3v(across, across), Epsilon<Float4>() * Epsilon<Float4>());
        const auto turned = swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X, VectorIndices::W>(across)
            * Float4(NegativeOne<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        return turned * Half<Float4>() * Float4(ReciprocalPi<Float>()) / squaredDistance;
    }

    SurfaceDifferentials cylinderSideDifferentials(const Float4& point, const Float curvature) noexcept
    {
        return {aroundAxisGradient(point), Half<Float4>() * OneY<Float4>(), curvature};
    }

    SurfaceDifferentials cylinderCapDifferentials(const Float4& normal, const Float radius) noexcept
    {
        const auto perRadius = Half<Float>() / max(radius, Epsilon<Float>());
        const auto downwards = yyyy(normal) < Zero<Float4>();
        const auto alongZ = OneZ<Float4>() * Float4(perRadius);
        return {OneX<Float4>() * Float4(perRadius), select(downwards, alongZ, -alongZ)};
    }

    Float curvatureAroundAxis(const Float4& point, const Float4& normal) noexcept
    {
        // the normal's part away from the axis per the distance from it
        const auto across = point * Across;
        const auto squaredDistance = max(dot3v(across, across), Epsilon<Float4>() * Epsilon<Float4>());
        return x(dot3v(across, normal) / squaredDistance);
    }
}
