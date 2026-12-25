#pragma once

#include "../SurfaceDifferentials.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The gradients of the spherical texture coordinates (mapSpherical of the unit direction from a center to the
    // point) at the point by its way from the center, with the surface's curvature. At the poles, where u has none, as
    // at Epsilon from them
    [[nodiscard]] SurfaceDifferentials
    sphericalDifferentials(const Float4& fromCenter, Float curvature = Zero<Float>()) noexcept;
}
