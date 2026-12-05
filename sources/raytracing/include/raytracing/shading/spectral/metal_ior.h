#pragma once

#include "complex_ior.h"
#include "metal.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    [[nodiscard]] ComplexIOR metalIOR(Metal metal, const Float8& wavelengths) noexcept;
}
