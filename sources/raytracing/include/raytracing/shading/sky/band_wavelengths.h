#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The wavelengths (nm) of the sky model's bands (HosekWilkieSky) in two blocks of 8: 320 nm on, 40 nm apart (the
    // lanes beyond the last band unused)
    [[nodiscard]] Float8 bandWavelengths(ASizeT block) noexcept;
}
