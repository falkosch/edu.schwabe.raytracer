#include "raytracing/shading/sky/sky_direction.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer::sky
{
    Float4 skyDirection(const Float elevation, const Float azimuth) noexcept
    {
        const auto level = std::cos(elevation);
        return Float4(level * std::sin(azimuth), std::sin(elevation), -level * std::cos(azimuth), Zero<Float>());
    }
}
