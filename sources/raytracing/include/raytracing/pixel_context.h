#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The pixel's one of a sub-sample's contexts, by Roberts' R2 sequence over the pixels (a dither: every 5 x 5
    // pixels, the denoiser's first pass, take all 8, every 3 x 3 at least 6). A lattice such as (x + 3 y) mod 8
    // takes all 8 in every 3 x 3 pixels, but shows as diagonal stripes before denoising.
    [[nodiscard]] ASizeT pixelContext(const Size2& pixel, ASizeT contexts) noexcept;
}
