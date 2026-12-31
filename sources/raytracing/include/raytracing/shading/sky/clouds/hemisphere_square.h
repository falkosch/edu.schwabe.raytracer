#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The upper half of all directions as a square (hemi-octahedral), whose sides go from -1 to 1: the way to one of
    // its places, a direction times its length
    [[nodiscard]] Float4 hemisphereWay(Float u, Float v) noexcept;

    // The place (x, y) of a unit direction, of one below the horizon as at it
    [[nodiscard]] Float4 hemispherePlace(const Float4& direction) noexcept;
}
