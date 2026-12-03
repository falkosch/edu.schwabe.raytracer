#pragma once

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
}
