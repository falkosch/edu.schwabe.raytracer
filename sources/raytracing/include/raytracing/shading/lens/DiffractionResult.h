#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What diffractImage did: how many pixels' light it spread, and how many pixels far
    struct [[nodiscard]] DiffractionResult
    {
        ASizeT sources{};
        ASizeT reach{};
    };
}
