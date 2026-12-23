#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A portal of an environment light: a rectangle in an opening (a window, a door) through which the environment's
    // light comes into a room. It shows nothing and blocks nothing: the light's shadow rays from the points in front
    // of it go through it more often (EnvironmentPortals, PortalView), which changes their noise, not what they
    // gather. One-sided: it counts for the points on the side its normal points to, the room's.
    struct EnvironmentPortal
    {
        // The rectangle's middle (a point), the unit directions of its edges and its unit normal, axisU x axisV
        Float4 center;
        Float4 axisU;
        Float4 axisV;
        Float4 normal;
        // Half its sizes along axisU and axisV
        Float halfWidth;
        Float halfHeight;

        // axisU, axisV: unit directions at a right angle
        EnvironmentPortal(
            const Float4& center, const Float4& axisU, const Float4& axisV, Float halfWidth, Float halfHeight
        ) noexcept;
    };
}
