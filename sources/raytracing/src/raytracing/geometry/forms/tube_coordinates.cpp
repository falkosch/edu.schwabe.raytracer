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

    SurfaceDifferentials tubeDifferentials(
        const Float4& normal, const Float4& outwards, const Float tubeRadius, const Float majorRadius,
        const Float alongPerUnit, const bool atEnd
    ) noexcept
    {
        const auto perRadius = One<Float>() / tubeRadius;
        // v by the angle atan2(up, away) of the normal, up and away from the axis, which turns by the way per the
        // tube's radius
        const auto away = dot3v(normal, outwards);
        const auto up = yyyy(normal);
        const auto turned = Float4(Half<Float>() * ReciprocalPi<Float>() * perRadius)
            * (away * OneY<Float4>() - up * outwards) / max(away * away + up * up, Epsilon<Float4>());

        // along the center line, from -z towards +x
        const auto along = swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X, VectorIndices::W>(outwards)
            * Float4(NegativeOne<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        if (atEnd)
        {
            // on a sphere: u by the way from the tube to the end's pole
            const auto towardsPole = along - dot3v(along, normal) * normal;
            const auto length = max(length3v(towardsPole), Epsilon<Float4>());
            return {Float4(alongPerUnit) * towardsPole / length, zeroW(turned), perRadius};
        }
        // the surface's circles along the center line are wider outside it and narrower inside: the curvature along
        // them is away / (majorRadius + tubeRadius away), below 0 on the inside
        const auto perMajor = One<Float>() / majorRadius;
        const auto widening = max(One<Float>() + tubeRadius * x(away) * perMajor, Epsilon<Float>());
        const auto curvatureAlong = x(away) * perMajor / widening;
        return {
            along * Float4(alongPerUnit / widening), zeroW(turned), Half<Float>() * (perRadius + curvatureAlong)
        };
    }
}
