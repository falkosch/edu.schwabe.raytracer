#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The share of a star's light that reaches the ground through clear air of the turbidity at the wavelengths (nm),
    // from the height above the horizon (the direction's sine, 0 or more): what the air's molecules and its haze
    // scatter away (Preetham et al. 1999), along the air mass of Kasten and Young 1989. A star at the horizon is dim
    // and red
    [[nodiscard]] Float8 airTransmittance(Float height, Float turbidity, const Float8& wavelengths) noexcept;
}
