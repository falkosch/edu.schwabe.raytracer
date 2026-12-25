#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The mean curvature at a point of the surface where x^4 + y^4 + z^4 - 2 h (x^2 + y^2 + z^2) is constant, h the
    // hollowness (Goursat's surface; the quartic sphere for 0)
    [[nodiscard]] Float quarticCurvature(const Float4& point, Float hollowness) noexcept;
}
