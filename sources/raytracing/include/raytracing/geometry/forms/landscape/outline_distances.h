#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    // The distances of 8 points of a landscape, by x and z, from an outline of 3 corners or more, 0 inside
    [[nodiscard]] vectorization::Float8 outlineDistances(
        const std::vector<vectorization::Float2>& outline, const vectorization::Float8& xs,
        const vectorization::Float8& zs
    ) noexcept;
}
