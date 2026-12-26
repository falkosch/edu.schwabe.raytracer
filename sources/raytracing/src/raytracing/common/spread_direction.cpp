#include "raytracing/common/spread_direction.h"
#include "../../stdafx.h"

#include <cmath>

namespace raytracer
{
    Float4 spreadDirection(const ASizeT index, const ASizeT count) noexcept
    {
        const auto height =
            One<Float>() - (Two<Float>() * static_cast<Float>(index) + One<Float>()) / static_cast<Float>(count);
        const auto radius = std::sqrt(One<Float>() - sqr(height));
        const auto turn =
            fract(static_cast<Float>(index) * static_cast<Float>(0.61803399)) * Two<Float>() * Pi<Float>();
        return Float4(radius * std::cos(turn), height, radius * std::sin(turn), Zero<Float>());
    }
}
