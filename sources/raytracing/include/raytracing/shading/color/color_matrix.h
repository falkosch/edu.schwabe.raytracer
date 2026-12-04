#pragma once

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // A matrix from one colour space to another by its 3 x 3 coefficients, row by row (the fourth component is kept)
    MFloat4x4 colorMatrix(const Float_64 (&coefficients)[9]) noexcept;
}
