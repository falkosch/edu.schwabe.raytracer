#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // Henyey and Greenstein's phase function for 8 cosines between the direction the light travels in and the one it
    // goes on in: (1 - g^2) / (4 pi (1 + g^2 - 2 g cos)^(3/2)), its integral over all directions 1. The anisotropy g,
    // in (-1, 1), is its mean cosine: 0 scatters evenly, above it forwards.
    Float8 henyeyGreenstein(const Float8& cosines, const Float8& g) noexcept;
}
