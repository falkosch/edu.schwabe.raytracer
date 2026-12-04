#include "raytracing/geometry/forms/torus_crossings.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/DepressedQuartic.h"

namespace raytracer
{
    namespace
    {
        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        const Float4 Two{vectorization::Two<Float4>()};
        const Float4 Four{static_cast<Float>(4)};

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Float4 torusCrossings(
        const Float4& nearestPoint, const Float4& direction, const Float4& majorRadius, const Float4& tubeRadius
    ) noexcept
    {
        // outside of the sphere around it
        const auto squaredDistance = dot3v(nearestPoint, nearestPoint);
        const auto outerRadius = majorRadius + tubeRadius;
        if (x(squaredDistance) >= x(outerRadius * outerRadius))
        {
            return Infinity<Float4>();
        }

        // how deep in the tube it is at a distance, negative inside: (rho - R)^2 + y^2 - r^2 for the distance rho from
        // the axis
        const auto directionX = xxxx(direction);
        const auto directionY = yyyy(direction);
        const auto directionZ = zzzz(direction);
        const auto originX = xxxx(nearestPoint);
        const auto originY = yyyy(nearestPoint);
        const auto originZ = zzzz(nearestPoint);
        const auto squaredTubeRadius = tubeRadius * tubeRadius;
        const auto depthAt = [&](const Float4& distances, Float4& fromAxisOut)
        {
            const auto pointX = multiplyAdd(directionX, distances, originX);
            const auto pointY = multiplyAdd(directionY, distances, originY);
            const auto pointZ = multiplyAdd(directionZ, distances, originZ);
            fromAxisOut = sqrt(multiplyAdd(pointX, pointX, pointZ * pointZ));
            const auto across = fromAxisOut - majorRadius;
            return multiplyAdd(across, across, multiplySub(pointY, pointY, squaredTubeRadius));
        };

        // The torus' quartic along the line (no t^3 from its nearest point on), the product of that depth and the one
        // of its mirror image beyond the axis, (rho + R)^2 + y^2 - r^2, which is positive
        const auto nearestFromAxis = length3v(nearestPoint * Across);
        const auto inner = nearestFromAxis - majorRadius;
        const auto outer = nearestFromAxis + majorRadius;
        const auto height = multiplySub(originY, originY, squaredTubeRadius);
        const auto squaredDiameter = Four * majorRadius * majorRadius;
        const auto across = negativeMultiplyAdd(directionY, directionY, One<Float4>());
        const DepressedQuartic quartic{
            multiplySub(
                Two, multiplyAdd(majorRadius, majorRadius, squaredDistance - squaredTubeRadius),
                squaredDiameter * across
            ),
            Two * squaredDiameter * originY * directionY,
            multiplyAdd(inner, inner, height) * multiplyAdd(outer, outer, height)
        };
        const auto extrema = quartic.extrema();
        Float4 fromAxis;
        const auto depths = depthAt(extrema.distances, fromAxis);
        const auto values = depths * multiplyAdd(Four * majorRadius, fromAxis, depths);
        const auto crossings =
            quartic.crossings(extrema, values, sqrt(outerRadius * outerRadius - squaredDistance));
        if (crossings.empty())
        {
            return Infinity<Float4>();
        }

        // a last step on the torus itself
        const auto distances = crossings.distances();
        const auto pointX = multiplyAdd(directionX, distances, originX);
        const auto pointY = multiplyAdd(directionY, distances, originY);
        const auto pointZ = multiplyAdd(directionZ, distances, originZ);
        const auto depth = depthAt(distances, fromAxis);
        const auto away = multiplyAdd(pointX, directionX, pointZ * directionZ) / (fromAxis + Nudge);
        return crossings.refined(
            depth, Two * multiplyAdd(fromAxis - majorRadius, away, pointY * directionY)
        );
    }
}
