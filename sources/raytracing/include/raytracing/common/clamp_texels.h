#pragma once

#include "HDRImage.h"

namespace raytracer
{
    // Makes an image read from a scene-linear file safe to sample and to sum (an environment's sampler adds its
    // texels up): NaN and negative channels become 0, infinite ones the image's largest finite value (0 where it has
    // none, as an image of overflowed half floats)
    void clampTexels(HDRImage& image) noexcept;
}
