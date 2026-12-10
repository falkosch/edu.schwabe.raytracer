#include "raytracing/pixel_context.h"
#include "../stdafx.h"

namespace raytracer
{
    ASizeT pixelContext(const Size2& pixel, const ASizeT contexts) noexcept
    {
        constexpr auto R2X = static_cast<Float>(0.7548776662);
        constexpr auto R2Y = static_cast<Float>(0.5698402910);
        const auto position = fract(R2X * static_cast<Float>(x(pixel)) + R2Y * static_cast<Float>(y(pixel)));
        return min(static_cast<ASizeT>(position * static_cast<Float>(contexts)), contexts - One<ASizeT>());
    }
}
