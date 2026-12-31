#pragma once

#include "CrownShape.h"

#include <vectorization.h>

namespace raytracer
{
    // The share of their full length that branches have in a crown of the shape, 0 at its top to 1 at its bottom, 8 at a
    // time
    [[nodiscard]] vectorization::Float8 crownLength(CrownShape shape, const vectorization::Float8& fromTop) noexcept;
}
