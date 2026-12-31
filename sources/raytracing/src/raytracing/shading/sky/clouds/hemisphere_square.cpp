#include "raytracing/shading/sky/clouds/hemisphere_square.h"
#include "../../../../stdafx.h"

namespace raytracer::sky
{
    Float4 hemisphereWay(const Float u, const Float v) noexcept
    {
        const auto alongX = Half<Float>() * (u + v);
        const auto alongZ = Half<Float>() * (u - v);
        return Float4(
            alongX, One<Float>() - vectorization::abs(alongX) - vectorization::abs(alongZ), alongZ, Zero<Float>()
        );
    }

    Float4 hemispherePlace(const Float4& direction) noexcept
    {
        const auto sizes = abs(direction);
        const auto way = direction
            * Float4(One<Float>() / (x(sizes) + max(y(direction), Zero<Float>()) + z(sizes)));
        return blend<false, true, false, false>(Float4(x(way) + z(way)), Float4(x(way) - z(way)));
    }
}
