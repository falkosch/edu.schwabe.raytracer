#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The share of a disc that another one before it leaves uncovered: their radii, and how far their middles lie apart
    // (in one unit: lengths, or small angles)
    [[nodiscard]] Float uncoveredShare(Float radius, Float coverRadius, Float apart) noexcept;
}
