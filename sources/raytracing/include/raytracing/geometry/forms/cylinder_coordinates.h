#pragma once

#include "../SurfaceDifferentials.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The texture coordinates on the side of a form around the y axis from y = -1 to y = 1: cylindrical, u around the
    // axis from +z over +x to -z (0.5) and on over -x, v up the axis, both in [0, 1]
    Float4 cylinderSideCoordinates(const Float4& point) noexcept;

    // The texture coordinates on such a form's cap of the radius, as on the box's top face (-z up) and bottom face (+z
    // up), by the cap's normal (+y or -y): the cap fills the texture
    Float4 cylinderCapCoordinates(const Float4& point, const Float4& normal, const Float4& radius) noexcept;

    // The gradient of cylinderSideCoordinates' u at a point off the axis (at the axis, where it has none, as at
    // Epsilon from it)
    Float4 aroundAxisGradient(const Float4& point) noexcept;

    // The gradients of cylinderSideCoordinates and cylinderCapCoordinates, the side's with the surface's curvature
    [[nodiscard]] SurfaceDifferentials cylinderSideDifferentials(const Float4& point, Float curvature) noexcept;
    [[nodiscard]] SurfaceDifferentials cylinderCapDifferentials(const Float4& normal, Float radius) noexcept;

    // The curvature around the y axis of a surface of revolution at a point with the unit normal: the turn of the
    // normal per unit along the circle through the point
    [[nodiscard]] Float curvatureAroundAxis(const Float4& point, const Float4& normal) noexcept;
}
