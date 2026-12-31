#pragma once

#include <vectorization.h>

namespace raytracer
{
    // The part of 8 vectors across the directions, scaled to the length 1; the others where a lane has none
    vectorization::Float3x8 across(
        const vectorization::Float3x8& vectors, const vectorization::Float3x8& directions,
        const vectorization::Float3x8& others
    ) noexcept;

    // 8 directions turned up (a bend above 0) or down by that share of their angle to it; one of those that point there
    // or the other way stays
    vectorization::Float3x8
    bent(const vectorization::Float3x8& directions, vectorization::Float bend) noexcept;
}
